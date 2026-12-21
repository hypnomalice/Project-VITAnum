#!/usr/bin/env python3
"""Replay one actual native G3 frame on software OpenGL for rendering diagnosis."""
import argparse
import ctypes as c
import ctypes.util
import json
import os
import re
from pathlib import Path
from generate_vita_shaders import ROOT, adapt, fixed_z_fragment, ds_sampling_fragment, ds_metadata_fragment, opaque_layer_fragment, opaque_layer_vertex
from replay_g2_capture import bind, write_png


def main(argv=None, vertex_transform=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("--prefix", default="", help="Select one prefixed frame from a native sequence")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--adapted", action="store_true")
    parser.add_argument("--metadata", action="store_true", help="Replay the captured parallel visibility stream, not game color")
    parser.add_argument('--opaque-layer',choices=('front','lower'),help='Auxiliary opaque layer; not final AA/game color')
    parser.add_argument('--front-depth',type=Path,help='Full 256x384 float32 front depth for lower-layer replay')
    parser.add_argument("--fixed-z", action="store_true", help="Replay Z-only captures without redundant fragment depth output")
    parser.add_argument("--no-depth", action="store_true", help="Diagnostic comparison only")
    parser.add_argument("--no-cull", action="store_true", help="Diagnostic comparison only")
    parser.add_argument("--repeat", type=int, choices=range(1, 5), default=1,
                        help="Diagnostic: replay batches again without clearing the target")
    args = parser.parse_args(argv)
    if args.opaque_layer and args.metadata:raise ValueError('Select either opaque color or metadata')
    if bool(args.front_depth)!=(args.opaque_layer=='lower'):raise ValueError('Only a lower-layer replay requires front depth')
    if not re.fullmatch(r'[A-Za-z0-9_-]*',args.prefix):raise ValueError('Invalid capture prefix')
    def input_path(name):return args.data/(args.prefix+name)
    draws = [json.loads(line) for line in input_path("g3-trace.jsonl").read_text().splitlines()]
    if not draws: raise ValueError("No captured draw calls")
    if args.fixed_z and any(draw["useWBuffer"] for draw in draws):
        raise ValueError("--fixed-z requires a Z-only captured frame")
    vertices = input_path("g3-metadata-vertices.bin" if args.metadata else "g3-vertices.bin").read_bytes()
    os.environ.update(LIBGL_ALWAYS_SOFTWARE="1", EGL_PLATFORM="surfaceless", GALLIUM_DRIVER="llvmpipe", LP_NUM_THREADS="2")
    egl = c.CDLL(ctypes.util.find_library("EGL"))
    gl = c.CDLL(ctypes.util.find_library("GL"))
    p, i, u, f = c.c_void_p, c.c_int, c.c_uint, c.c_float
    display = bind(egl, "eglGetDisplay", p, p)(None)
    if not bind(egl, "eglInitialize", u, p, c.POINTER(i), c.POINTER(i))(display, None, None): raise ValueError("EGL init failed")
    bind(egl, "eglBindAPI", u, u)(0x30A2)
    config, count = p(), i()
    attribs = (i * 15)(0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3025, 24, 0x3038)
    bind(egl, "eglChooseConfig", u, p, c.POINTER(i), c.POINTER(p), i, c.POINTER(i))(display, attribs, c.byref(config), 1, c.byref(count))
    surface = bind(egl, "eglCreatePbufferSurface", p, p, p, c.POINTER(i))(display, config, (i * 5)(0x3057, 256, 0x3056, 384, 0x3038))
    context = bind(egl, "eglCreateContext", p, p, p, p, c.POINTER(i))(display, config, None, (i * 7)(0x3098, 3, 0x30FB, 3, 0x30FD, 2, 0x3038))
    if not surface or not context or not bind(egl, "eglMakeCurrent", u, p, p, p, p)(display, surface, surface, context): raise ValueError("No GL context")
    renderer = bind(gl, "glGetString", c.c_char_p, u)(0x1F01).decode()
    if "llvmpipe" not in renderer.lower() and "softpipe" not in renderer.lower(): raise ValueError("Expected software GL")
    create = bind(gl, "glCreateShader", u, u)
    source = bind(gl, "glShaderSource", None, u, i, c.POINTER(c.c_char_p), c.POINTER(i))
    compile_ = bind(gl, "glCompileShader", None, u)
    shader_iv = bind(gl, "glGetShaderiv", None, u, u, c.POINTER(i))
    program = bind(gl, "glCreateProgram", u)()
    attach = bind(gl, "glAttachShader", None, u, u)
    for stage, kind in (("vertex", 0x8B31), ("fragment", 0x8B30)):
        original = (ROOT / f"engine/subprojects/libntr/libraries/sim/src/shaders/g3_{stage}.glsl").read_text()
        text = adapt(original, f"g3_{stage}") if args.adapted else original.strip()[4:-3].replace("#version 410 core", "#version 330 core")
        if stage == "fragment":text=ds_sampling_fragment(text)
        if stage == "fragment" and args.metadata:text=ds_metadata_fragment(text)
        if stage == "fragment" and args.fixed_z:
            text = fixed_z_fragment(text)
        if stage == 'fragment' and args.opaque_layer:text=opaque_layer_fragment(text)
        if stage == 'vertex' and args.opaque_layer:text=opaque_layer_vertex(text)
        shader = create(kind)
        encoded = c.c_char_p(text.encode())
        source(shader, 1, c.byref(encoded), None); compile_(shader)
        ok = i(); shader_iv(shader, 0x8B81, c.byref(ok))
        if not ok.value:
            log = c.create_string_buffer(16384)
            bind(gl, "glGetShaderInfoLog", None, u, i, c.POINTER(i), c.c_char_p)(shader, len(log), None, log)
            raise ValueError(log.value.decode())
        attach(program, shader)
    for index, name in enumerate((b"position", b"texCoord", b"inColor")):
        bind(gl, "glBindAttribLocation", None, u, u, c.c_char_p)(program, index, name)
    bind(gl, "glLinkProgram", None, u)(program)
    ok = i(); bind(gl, "glGetProgramiv", None, u, u, c.POINTER(i))(program, 0x8B82, c.byref(ok))
    if not ok.value: raise ValueError("G3 program link failed")
    bind(gl, "glUseProgram", None, u)(program)
    vao, vbo = u(), u()
    bind(gl, "glGenVertexArrays", None, i, c.POINTER(u))(1, c.byref(vao)); bind(gl, "glBindVertexArray", None, u)(vao)
    bind(gl, "glGenBuffers", None, i, c.POINTER(u))(1, c.byref(vbo)); bind(gl, "glBindBuffer", None, u, u)(0x8892, vbo)
    attrib = bind(gl, "glVertexAttribPointer", None, u, i, u, c.c_ubyte, i, p)
    for index, size, offset in ((0, 4, 0), (1, 2, 16), (2, 4, 24)):
        bind(gl, "glEnableVertexAttribArray", None, u)(index); attrib(index, size, 0x1406, 0, 40, p(offset))
    enable = bind(gl, "glEnable", None, u); disable = bind(gl, "glDisable", None, u)
    if args.opaque_layer:
        # Native auxiliary targets use float depth. A default EGL depth24
        # surface introduces a different quantization before the second pass.
        framebuffer=u();bind(gl,'glGenFramebuffers',None,i,c.POINTER(u))(1,c.byref(framebuffer))
        bind(gl,'glBindFramebuffer',None,u,u)(0x8D40,framebuffer)
        for attachment,internal,format_,type_ in ((0x8CE0,0x8058,0x1908,0x1401),(0x8D00,0x8CAC,0x1902,0x1406)):
            texture=u();bind(gl,'glGenTextures',None,i,c.POINTER(u))(1,c.byref(texture))
            bind(gl,'glBindTexture',None,u,u)(0x0DE1,texture)
            bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0DE1,0,internal,256,384,0,format_,type_,None)
            for parameter in (0x2800,0x2801):bind(gl,'glTexParameteri',None,u,u,i)(0x0DE1,parameter,0x2600)
            bind(gl,'glFramebufferTexture2D',None,u,u,u,u,i)(0x8D40,attachment,0x0DE1,texture,0)
        if bind(gl,'glCheckFramebufferStatus',u,u)(0x8D40)!=0x8CD5:raise ValueError('Opaque float-depth target incomplete')
    bind(gl, "glClearColor", None, f, f, f, f)(0, 0, 0, 0)
    bind(gl, "glClearDepth", None, c.c_double)(1)
    if args.metadata:
        state=json.loads(input_path('g3-metadata.json').read_text())
        clear=state['clearColor'];z=((state['clearDepth']&0x7fff)<<9)|0x1ff
        bind(gl,'glClearColor',None,f,f,f,f)(((clear>>24)&63)/255,0,int(bool(clear&0x8000)),0)
        bind(gl,'glClearDepth',None,c.c_double)(z/16777215)
    bind(gl, "glClear", None, u)(0x4000 | 0x0100)
    enable(0x0BE2)
    if args.metadata:disable(0x0BE2)
    bind(gl, "glBlendEquationSeparate", None, u, u)(0x8006, 0x8006)
    bind(gl, "glBlendFuncSeparate", None, u, u, u, u)(0x0302, 0x0303, 1, 0x0303)
    loc = bind(gl, "glGetUniformLocation", i, u, c.c_char_p)
    set_i = bind(gl, "glUniform1i", None, i, i)
    set_array = bind(gl, "glUniform1fv", None, i, i, c.POINTER(f))
    if args.opaque_layer:
        disable(0x0BE2)
        set_i(loc(program,b'peelBehind'),int(args.opaque_layer=='lower'))
        set_i(loc(program,b'frontOpaqueDepth'),1)
        if args.front_depth:
            raw=args.front_depth.read_bytes()
            if len(raw)!=256*384*4:raise ValueError('Incomplete front depth')
            depth_texture=u();bind(gl,'glGenTextures',None,i,c.POINTER(u))(1,c.byref(depth_texture))
            bind(gl,'glActiveTexture',None,u)(0x84C1)
            bind(gl,'glBindTexture',None,u,u)(0x0DE1,depth_texture)
            bind(gl,'glTexImage2D',None,u,i,i,i,i,i,u,u,p)(0x0DE1,0,0x8CAC,256,384,0,0x1902,0x1406,c.c_char_p(raw))
            for name,value in ((0x2801,0x2600),(0x2800,0x2600),(0x2802,0x812F),(0x2803,0x812F)):
                bind(gl,'glTexParameteri',None,u,u,i)(0x0DE1,name,value)
            bind(gl,'glActiveTexture',None,u)(0x84C0)
    textures = {}
    args.out.mkdir(parents=True, exist_ok=True)
    for draw in draws * args.repeat:
        if draw["stride"] != 40 or draw["count"] % 3: raise ValueError("Unexpected vertex layout")
        start, size = draw["offset"], draw["count"] * 40
        data = vertices[start:start + size]
        if len(data) != size: raise ValueError("Truncated vertices")
        if vertex_transform is not None:
            data = vertex_transform(data, draw)
        bind(gl, "glBufferData", None, u, c.c_ssize_t, p, u)(0x8892, len(data), c.c_char_p(data), 0x88E0)
        bind(gl, "glViewport", None, i, i, i, i)(*draw["viewport"])
        (disable if args.no_depth else enable)(0x0B71)
        bind(gl, "glDepthFunc", None, u)(draw["depthFunc"])
        bind(gl, "glDepthMask", None, c.c_ubyte)(1 if args.metadata or args.opaque_layer else draw["depthMask"])
        (enable if draw["cullEnabled"] and not args.no_cull else disable)(0x0B44)
        bind(gl, "glCullFace", None, u)(draw["cullFace"])
        bind(gl, "glFrontFace", None, u)(draw["frontFace"])
        for name in ("useTexture", "polygonMode", "useWBuffer", "useFog"):
            set_i(loc(program, name.encode()), 0 if args.metadata and name=='useFog' else draw[name])
        set_i(loc(program,b'dsMetadataPass'),1 if args.metadata else 0)
        set_i(loc(program,b"dsSampleGrid"),draw.get("dsSampleGrid",0))
        bind(gl,"glUniform2f",None,i,f,f)(loc(program,b"dsTextureSize"),*draw.get("dsTextureSize",draw["size"]))
        if draw["useFog"]:
            bind(gl, "glUniform4f", None, i, f, f, f, f)(loc(program, b"fogColor"), *draw["fogColor"])
            for name in ("fogDepthBoundary", "fogDensity"):
                set_array(loc(program, name.encode()), 32, (f * 32)(*draw[name]))
        if draw["useTexture"]:
            key = draw["texture"]
            if key not in textures:
                texture = u(); bind(gl, "glGenTextures", None, i, c.POINTER(u))(1, c.byref(texture)); textures[key] = texture.value
                bind(gl, "glBindTexture", None, u, u)(0x0DE1, texture)
                width, height = draw["size"]
                pixels = input_path(f"g3-texture-{key}.rgba").read_bytes()
                if len(pixels) != width * height * 4: raise ValueError("Texture storage size mismatch")
                bind(gl, "glTexImage2D", None, u, i, i, i, i, i, u, u, p)(0x0DE1, 0, 0x8058, width, height, 0, 0x1908, 0x1401, c.c_char_p(pixels))
                write_png(args.out / f"texture-{key}.png", width, height, pixels, flip=False)
            bind(gl, "glBindTexture", None, u, u)(0x0DE1, textures[key])
            parameter = bind(gl, "glTexParameteri", None, u, u, i)
            parameter(0x0DE1, 0x2801, 0x2600); parameter(0x0DE1, 0x2800, 0x2600)
            for axis, enum in enumerate((0x2802, 0x2803)):
                parameter(0x0DE1, enum, 0x812F if not draw["repeat"][axis] else 0x8370 if draw["flip"][axis] else 0x2901)
            set_i(loc(program, b"myTexture"), 0)
        bind(gl, "glDrawArrays", None, u, i, i)(4, 0, draw["count"])
        if args.metadata and draw.get('translucentDepth',0):
            set_i(loc(program,b'dsMetadataPass'),2)
            bind(gl,'glColorMask',None,c.c_ubyte,c.c_ubyte,c.c_ubyte,c.c_ubyte)(0,0,0,0)
            bind(gl,'glDrawArrays',None,u,i,i)(4,0,draw['count'])
            bind(gl,'glColorMask',None,c.c_ubyte,c.c_ubyte,c.c_ubyte,c.c_ubyte)(1,1,1,1)
    pixels = (c.c_ubyte * (256 * 384 * 4))()
    bind(gl, "glReadPixels", None, i, i, i, i, u, u, p)(0, 0, 256, 384, 0x1908, 0x1401, pixels)
    error = bind(gl, "glGetError", u)()
    if error: raise ValueError(f"OpenGL error {error:x}")
    reference = bytes(pixels)
    if args.opaque_layer:
        depth=(f*(256*384))()
        bind(gl,'glReadPixels',None,i,i,i,i,u,u,p)(0,0,256,384,0x1902,0x1406,depth)
        (args.out/'opaque-depth.f32').write_bytes(bytes(depth))
    (args.out / "reference.rgba").write_bytes(reference)
    write_png(args.out / "reference.png", 256, 384, reference)
    native_name=('g3-front.rgba' if args.opaque_layer=='front' else 'g3-lower.rgba') if args.opaque_layer else ('g3-metadata.rgba' if args.metadata else 'g3-native.rgba')
    native_path = input_path(native_name)
    if native_path.is_file():
        native = native_path.read_bytes()
        write_png(args.out / "native.png", 256, 384, native)
        mismatch = sum(max(abs(reference[o + k] - native[o + k]) for k in range(4)) > 2 for o in range(0, len(native), 4))
        print(f"Native/reference differing pixels (>2): {mismatch} / {256 * 384}")
    print(f"{renderer}: replayed {len(draws)} actual draws and {len(textures)} captured textures to {args.out}")


if __name__ == "__main__": main()
