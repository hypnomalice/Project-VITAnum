#!/usr/bin/env python3
"""Replay one matched raster trace through the adapted G2 compositor GLSL on
Mesa's software renderer and compare it with the native Vita3K framebuffer.

Inputs are trace-<frame>-* files written by the opt-in raster trace in
runtime/platform/vita_diagnostics.inc. Nothing is written beside the inputs;
PNG output goes to --out. This is a reference for one captured frame: it uses
the captured GPU texture storage, sampler bindings and register-derived
uniforms, but it does not execute VitaGL, the Sony compiler, or Vita3K.
"""

import argparse
import ctypes as c
import ctypes.util
import json
import os
import struct
import sys
import tempfile
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_vita_shaders import ROOT, adapt, vita_compositor  # noqa: E402

W, H = 960, 544
VIEW = (120, 2, 720, 540)


def bind(lib, name, result, *args):
    function = getattr(lib, name)
    function.restype = result
    function.argtypes = list(args)
    return function


def write_png(path, width, height, rgba, flip=True):
    rows = [rgba[y * width * 4:(y + 1) * width * 4] for y in range(height)]
    if flip:
        rows.reverse()
    raw = b"".join(b"\x00" + row for row in rows)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="guest data directory holding trace files")
    parser.add_argument("frame", type=int)
    parser.add_argument("--engine", default="main")
    parser.add_argument("--shader", choices=("original", "vita"), default="original",
                        help="adapted original compositor, or the Vita straight-line form")
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--native-resolution", action="store_true", help="Compose at 256x192, then nearest-upscale the completed color frame into the fixed viewport")
    parser.add_argument("--presentation", choices=("nearest","area"), default="nearest",
                        help="Final-color scaling reference; area requires --native-resolution")
    args = parser.parse_args()
    if args.presentation=='area' and not args.native_resolution:
        parser.error('--presentation area requires --native-resolution')
    prefix = args.data / f"trace-{args.frame:06d}-"
    meta = json.loads(Path(f"{prefix}{args.engine}.json").read_text())
    native = Path(f"{prefix}display.rgba").read_bytes()
    if len(native) != W * H * 4:
        raise SystemExit("native display capture has the wrong size")
    args.out.mkdir(parents=True, exist_ok=True)

    os.environ.update(LIBGL_ALWAYS_SOFTWARE="true", EGL_PLATFORM="surfaceless",
                      GALLIUM_DRIVER="llvmpipe", LP_NUM_THREADS="2")
    egl = c.CDLL(ctypes.util.find_library("EGL") or "libEGL.so.1")
    gl = c.CDLL(ctypes.util.find_library("GL") or "libGL.so.1")
    p, i32, u32 = c.c_void_p, c.c_int, c.c_uint
    display = bind(egl, "eglGetDisplay", p, p)(None)
    if not display or not bind(egl, "eglInitialize", u32, p, c.POINTER(i32), c.POINTER(i32))(display, None, None):
        raise SystemExit("software EGL initialization failed")
    bind(egl, "eglBindAPI", u32, u32)(0x30A2)
    config, count = p(), i32()
    bind(egl, "eglChooseConfig", u32, p, c.POINTER(i32), c.POINTER(p), i32, c.POINTER(i32))(
        display, (i32 * 11)(0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3038), c.byref(config), 1, c.byref(count))
    surface = bind(egl, "eglCreatePbufferSurface", p, p, p, c.POINTER(i32))(display, config, (i32 * 5)(0x3057, W, 0x3056, H, 0x3038))
    context = bind(egl, "eglCreateContext", p, p, p, p, c.POINTER(i32))(display, config, None, (i32 * 7)(0x3098, 3, 0x30FB, 3, 0x30FD, 2, 0x3038))
    if not surface or not context or not bind(egl, "eglMakeCurrent", u32, p, p, p, p)(display, surface, surface, context):
        raise SystemExit("software OpenGL context creation failed")
    renderer = bind(gl, "glGetString", c.c_char_p, u32)(0x1F01).decode()
    if "llvmpipe" not in renderer.lower() and "softpipe" not in renderer.lower():
        raise SystemExit(f"refusing non-software renderer {renderer}")

    create_shader = bind(gl, "glCreateShader", u32, u32)
    source = bind(gl, "glShaderSource", None, u32, i32, c.POINTER(c.c_char_p), c.POINTER(i32))
    compile_ = bind(gl, "glCompileShader", None, u32)
    shader_iv = bind(gl, "glGetShaderiv", None, u32, u32, c.POINTER(i32))
    shader_log = bind(gl, "glGetShaderInfoLog", None, u32, i32, c.POINTER(i32), c.c_char_p)
    program = bind(gl, "glCreateProgram", u32)()
    shader_root = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders"
    for stage, kind in (("vertex", 0x8B31), ("fragment", 0x8B30)):
        name = f"g2_{stage}"
        text = adapt((shader_root / f"{name}.glsl").read_text(), name)
        if stage == "fragment" and args.shader == "vita":
            text = vita_compositor()
        shader = create_shader(kind)
        encoded = c.c_char_p(text.encode())
        source(shader, 1, c.byref(encoded), None)
        compile_(shader)
        status = i32()
        shader_iv(shader, 0x8B81, c.byref(status))
        if not status.value:
            log = c.create_string_buffer(16384)
            shader_log(shader, len(log), None, log)
            raise SystemExit(f"{name}: {log.value.decode()}")
        bind(gl, "glAttachShader", None, u32, u32)(program, shader)
    for index, name in enumerate((b"position", b"texCoord")):
        bind(gl, "glBindAttribLocation", None, u32, u32, c.c_char_p)(program, index, name)
    bind(gl, "glLinkProgram", None, u32)(program)
    bind(gl, "glUseProgram", None, u32)(program)

    location = bind(gl, "glGetUniformLocation", i32, u32, c.c_char_p)
    set_i = bind(gl, "glUniform1i", None, i32, i32)
    set_f = bind(gl, "glUniform1f", None, i32, c.c_float)
    set_4f = bind(gl, "glUniform4f", None, i32, c.c_float, c.c_float, c.c_float, c.c_float)
    set_v = set_i if args.shader == "original" else (lambda loc, value: set_f(loc, float(value)))
    active = bind(gl, "glActiveTexture", None, u32)
    bind_tex = bind(gl, "glBindTexture", None, u32, u32)
    param = bind(gl, "glTexParameteri", None, u32, u32, i32)
    image = bind(gl, "glTexImage2D", None, u32, i32, i32, i32, i32, i32, u32, u32, p)
    textures = (u32 * 10)()
    bind(gl, "glGenTextures", None, i32, c.POINTER(u32))(10, textures)
    files = {"dummy": "gpu-dummy", "window": "gpu-window", "g3": "gpu-g3"}
    files.update({f"bg{n}": f"gpu-bg{n}" for n in range(4)})
    files.update({f"obj{n}": f"gpu-obj{n}" for n in range(4)})
    for unit, name in enumerate(meta["units"]):
        active(0x84C0 + unit)
        bind_tex(0x0DE1, textures[unit])
        for setting, value in ((0x2801, 0x2600), (0x2800, 0x2600), (0x2802, 0x2901), (0x2803, 0x2901)):
            param(0x0DE1, setting, value)
        path = Path(f"{prefix}{args.engine}-{files[name]}.rgba") if name in files and name != "g3" else Path(f"{prefix}{files.get(name, 'none')}.rgba")
        data = path.read_bytes() if path.is_file() else b""
        if len(data) != 256 * 384 * 4:
            if unit < 8 and unit != 8:
                print(f"unit {unit} ({name}): no usable capture, using transparent")
            data = bytes(256 * 384 * 4)
        image(0x0DE1, 0, 0x8058, 256, 384, 0, 0x1908, 0x1401, c.c_char_p(data))
    for n in range(4):
        set_i(location(program, f"bgTexture{n}".encode()), n)
        set_i(location(program, f"objTexture{n}".encode()), 4 + n)
        set_v(location(program, f"bgOrder{n}".encode()), meta["order"][n])
        set_v(location(program, f"bgPriorities{n}".encode()), meta["priorities"][n])
    set_i(location(program, b"objWindowTexture"), 9)
    for name in ("bldcnt", "bldalpha", "bldy", "topScreen", "winout", "rasterWindows", "bg0as3d"):
        set_v(location(program, name.encode()), meta[name])
    set_v(location(program, b"dispcnt"), meta["dispcnt"] & 0xFFFF)
    set_4f(location(program, b"backdropColor"), *meta["backdrop"])
    set_f(location(program, b"inMasterBrightFactor"), float(meta["masterBrightFactor"]))
    set_v(location(program, b"inMasterBrightMode"), meta["masterBrightMode"])

    low = 0.0 if meta["swapped"] else 0.5
    high = low + 0.5
    quad = (c.c_float * 30)(-1, -1, 1, 0, low, -1, 1, 1, 0, high, 1, -1, 1, 1, low,
                            1, -1, 1, 1, low, 1, 1, 1, 1, high, -1, 1, 1, 0, high)
    vao, vbo = u32(), u32()
    bind(gl, "glGenVertexArrays", None, i32, c.POINTER(u32))(1, c.byref(vao))
    bind(gl, "glBindVertexArray", None, u32)(vao)
    bind(gl, "glGenBuffers", None, i32, c.POINTER(u32))(1, c.byref(vbo))
    bind(gl, "glBindBuffer", None, u32, u32)(0x8892, vbo)
    bind(gl, "glBufferData", None, u32, c.c_ssize_t, p, u32)(0x8892, c.sizeof(quad), quad, 0x88E4)
    attrib = bind(gl, "glVertexAttribPointer", None, u32, i32, u32, c.c_ubyte, i32, p)
    for index, size, offset in ((0, 3, 0), (1, 2, 12)):
        bind(gl, "glEnableVertexAttribArray", None, u32)(index)
        attrib(index, size, 0x1406, 0, 20, p(offset))
    viewport = bind(gl, "glViewport", None, i32, i32, i32, i32)
    viewport(0, 0, W, H)
    bind(gl, "glClearColor", None, c.c_float, c.c_float, c.c_float, c.c_float)(0, 0, 0, 1)
    bind(gl, "glClear", None, u32)(0x4000)
    viewport(*(0,0,256,192) if args.native_resolution else VIEW)
    bind(gl, "glDrawArrays", None, u32, i32, i32)(4, 0, 6)
    pixels = (c.c_ubyte * (W * H * 4))()
    bind(gl, "glReadPixels", None, i32, i32, i32, i32, u32, u32, p)(0, 0, W, H, 0x1908, 0x1401, pixels)
    if bind(gl, "glGetError", u32)():
        raise SystemExit("OpenGL error during replay")
    reference = bytes(pixels)
    if args.native_resolution:
        scene = b''.join(reference[y*W*4:(y*W+256)*4] for y in range(192))
        write_png(args.out/'native-resolution.png',256,192,scene)
        (args.out/'native-resolution.rgba').write_bytes(scene)
        expanded = bytearray(bytes((0,0,0,255))*(W*H))
        if args.presentation=='area':
            from presentation_reference import compile_reference,area_upscale
            with tempfile.TemporaryDirectory(prefix='vitanum-g2-area-') as directory:
                scaled=area_upscale(compile_reference(directory),scene,256,192,720,540)
            for y in range(540):expanded[((y+2)*W+120)*4:((y+2)*W+840)*4]=scaled[y*720*4:(y+1)*720*4]
        else:
            for y in range(540):
                sy=((2*y+1)*192)//1080
                for x in range(720):
                    sx=((2*x+1)*256)//1440
                    dest=((y+2)*W+x+120)*4
                    start=(sy*256+sx)*4
                    expanded[dest:dest+4]=scene[start:start+4]
        reference=bytes(expanded)

    diff = bytearray(W * H * 4)
    bad = 0
    accepted_ties = 0
    box = [W, H, -1, -1]
    for y in range(H):
        for x in range(W):
            o = (y * W + x) * 4
            if max(abs(reference[o + k] - native[o + k]) for k in range(3)) > 2:
                bad += 1
                if args.native_resolution and args.presentation=='nearest' and 120<=x<840 and 2<=y<542:
                    # At exact source-cell boundaries nearest GL sampling may
                    # choose either neighbor. Accept only an actual legal
                    # source color, not every pixel on an ambiguous column.
                    xn=(2*(x-120)+1)*256;yn=(2*(y-2)+1)*192
                    sx=xn//1440;sy=yn//1080
                    xs=(sx-1,sx) if xn%1440==0 else (sx,)
                    ys=(sy-1,sy) if yn%1080==0 else (sy,)
                    accepted_ties+=any(max(abs(scene[(yy*256+xx)*4+k]-native[o+k]) for k in range(3))<=2
                        for yy in ys for xx in xs if 0<=xx<256 and 0<=yy<192)
                diff[o:o + 4] = b"\xff\x00\xff\xff"
                box = [min(box[0], x), min(box[1], H - 1 - y), max(box[2], x), max(box[3], H - 1 - y)]
            else:
                diff[o:o + 4] = bytes((reference[o] // 3, reference[o + 1] // 3, reference[o + 2] // 3, 255))
    write_png(args.out / "reference.png", W, H, reference)
    (args.out/'reference.rgba').write_bytes(reference)
    write_png(args.out / "native.png", W, H, native)
    write_png(args.out / "diff.png", W, H, bytes(diff))
    print(f"renderer: {renderer}; run {meta['run']} frame {meta['frame']}")
    print(f"pixels differing by >2: {bad} of {W * H}; bounding box (top-left origin): {box if bad else 'none'}")
    if accepted_ties:print(f'Accepted exact nearest-source boundary choices: {accepted_ties}; unexplained: {bad-accepted_ties}')
    (args.out/'comparison.json').write_text(json.dumps({'scope':'Matched G2 input replay; not retail rendering or motion approval',
        'run':meta['run'],'frame':meta['frame'],'shader':args.shader,'native_resolution':args.native_resolution,
        'presentation':args.presentation,'pixels_differing_gt2':bad,'accepted_nearest_boundary_choices':accepted_ties,
        'unexplained_pixels_gt2':bad-accepted_ties,'bounds':box if bad else None},indent=2)+'\n')


if __name__ == "__main__":
    main()
