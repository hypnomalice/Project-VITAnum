#!/usr/bin/env python3
"""Differential test: the Vita straight-line G2 compositor against the
adapted original compositor, on Mesa's software renderer.

Each draw uses random register-derived uniforms and random per-texel layer
content (BG coverage, OBJ metadata alpha 0/1..16/254/255, 3D alpha, window
masks and 3D scroll offsets), so every pixel is an independent case. This
establishes equivalence of the two GLSL programs only; Vita execution is
validated separately with the matched-frame trace.
"""

import argparse
import ctypes as c
import ctypes.util
import os
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_vita_shaders import ROOT, adapt, vita_compositor  # noqa: E402

SIZE = 32  # viewport and texture width; textures are SIZE x 2*SIZE


def bind(lib, name, result, *args):
    function = getattr(lib, name)
    function.restype = result
    function.argtypes = list(args)
    return function


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--draws", type=int, default=600)
    parser.add_argument("--seed", type=int, default=20261205)
    args = parser.parse_args()
    rng = random.Random(args.seed)
    os.environ.update(LIBGL_ALWAYS_SOFTWARE="true", EGL_PLATFORM="surfaceless",
                      GALLIUM_DRIVER="llvmpipe", LP_NUM_THREADS="2")
    egl = c.CDLL(ctypes.util.find_library("EGL") or "libEGL.so.1")
    gl = c.CDLL(ctypes.util.find_library("GL") or "libGL.so.1")
    p, i32, u32 = c.c_void_p, c.c_int, c.c_uint
    display = bind(egl, "eglGetDisplay", p, p)(None)
    bind(egl, "eglInitialize", u32, p, c.POINTER(i32), c.POINTER(i32))(display, None, None)
    bind(egl, "eglBindAPI", u32, u32)(0x30A2)
    config, count = p(), i32()
    bind(egl, "eglChooseConfig", u32, p, c.POINTER(i32), c.POINTER(p), i32, c.POINTER(i32))(
        display, (i32 * 11)(0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3038), c.byref(config), 1, c.byref(count))
    surface = bind(egl, "eglCreatePbufferSurface", p, p, p, c.POINTER(i32))(display, config, (i32 * 5)(0x3057, SIZE, 0x3056, SIZE, 0x3038))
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
    program_iv = bind(gl, "glGetProgramiv", None, u32, u32, c.POINTER(i32))
    shader_root = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders"
    vertex_text = adapt((shader_root / "g2_vertex.glsl").read_text(), "g2_vertex")
    fragments = {
        "original": adapt((shader_root / "g2_fragment.glsl").read_text(), "g2_fragment"),
        "vita": vita_compositor(),
    }
    programs = {}
    for name, fragment_text in fragments.items():
        program = bind(gl, "glCreateProgram", u32)()
        for kind, text in ((0x8B31, vertex_text), (0x8B30, fragment_text)):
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
        for index, attribute in enumerate((b"position", b"texCoord")):
            bind(gl, "glBindAttribLocation", None, u32, u32, c.c_char_p)(program, index, attribute)
        bind(gl, "glLinkProgram", None, u32)(program)
        status = i32()
        program_iv(program, 0x8B82, c.byref(status))
        if not status.value:
            raise SystemExit(f"{name}: link failed")
        programs[name] = program

    use = bind(gl, "glUseProgram", None, u32)
    location = bind(gl, "glGetUniformLocation", i32, u32, c.c_char_p)
    set_i = bind(gl, "glUniform1i", None, i32, i32)
    set_f = bind(gl, "glUniform1f", None, i32, c.c_float)
    set_4f = bind(gl, "glUniform4f", None, i32, c.c_float, c.c_float, c.c_float, c.c_float)
    active = bind(gl, "glActiveTexture", None, u32)
    bind_tex = bind(gl, "glBindTexture", None, u32, u32)
    param = bind(gl, "glTexParameteri", None, u32, u32, i32)
    image = bind(gl, "glTexImage2D", None, u32, i32, i32, i32, i32, i32, u32, u32, p)
    textures = (u32 * 10)()
    bind(gl, "glGenTextures", None, i32, c.POINTER(u32))(10, textures)
    for unit in range(10):
        active(0x84C0 + unit)
        bind_tex(0x0DE1, textures[unit])
        for setting, value in ((0x2801, 0x2600), (0x2800, 0x2600), (0x2802, 0x2901), (0x2803, 0x2901)):
            param(0x0DE1, setting, value)
    vao, vbo = u32(), u32()
    bind(gl, "glGenVertexArrays", None, i32, c.POINTER(u32))(1, c.byref(vao))
    bind(gl, "glBindVertexArray", None, u32)(vao)
    bind(gl, "glGenBuffers", None, i32, c.POINTER(u32))(1, c.byref(vbo))
    bind(gl, "glBindBuffer", None, u32, u32)(0x8892, vbo)
    buffer_data = bind(gl, "glBufferData", None, u32, c.c_ssize_t, p, u32)
    attrib = bind(gl, "glVertexAttribPointer", None, u32, i32, u32, c.c_ubyte, i32, p)
    for index, size, offset in ((0, 3, 0), (1, 2, 12)):
        bind(gl, "glEnableVertexAttribArray", None, u32)(index)
        attrib(index, size, 0x1406, 0, 20, p(offset))
    bind(gl, "glViewport", None, i32, i32, i32, i32)(0, 0, SIZE, SIZE)
    clear_color = bind(gl, "glClearColor", None, c.c_float, c.c_float, c.c_float, c.c_float)
    clear = bind(gl, "glClear", None, u32)
    draw = bind(gl, "glDrawArrays", None, u32, i32, i32)
    read = bind(gl, "glReadPixels", None, i32, i32, i32, i32, u32, u32, p)
    error = bind(gl, "glGetError", u32)
    texels = SIZE * SIZE * 2

    def layer(kind, bg0as3d):
        out = bytearray()
        for _ in range(texels):
            rgb = [rng.randrange(256) for _ in range(3)]
            if kind == "bg":
                a = rng.choice((0, 255))
            elif kind == "bg3d":
                a = rng.choice((0, 255, rng.randrange(1, 256)))
                rgb = [min(255, v * a // 255) for v in rgb]  # premultiplied 3D output
            elif kind == "obj":
                a = rng.choice((0, 0, 255, 254, rng.randrange(1, 17), rng.randrange(256)))
            else:  # window/raster
                mode = rng.random()
                rgb = [rng.randrange(64), rng.randrange(256), rng.randrange(2)]
                a = 255 if mode < 0.7 else rng.choice((0, 255))
            out += bytes(rgb + [a])
        return bytes(out)

    mismatches = 0
    worst = 0
    for draw_index in range(args.draws):
        bg0as3d = rng.random() < 0.4
        contents = [layer("bg3d" if (i == 0 and bg0as3d) else "bg", bg0as3d) for i in range(4)]
        contents += [layer("obj", bg0as3d) for _ in range(4)]
        contents += [bytes(texels * 4), layer("window", bg0as3d)]
        for unit in range(10):
            active(0x84C0 + unit)
            bind_tex(0x0DE1, textures[unit])
            image(0x0DE1, 0, 0x8058, SIZE, SIZE * 2, 0, 0x1908, 0x1401, c.c_char_p(contents[unit]))
        priorities = [rng.randrange(4) for _ in range(4)]
        work, order = list(priorities), []
        for _ in range(4):  # the frontend's original selection sort
            best, best_priority = 0, 0
            for j in range(4):
                if work[j] == 0xFF:
                    continue
                if work[j] >= best_priority:
                    best, best_priority = j, work[j]
            order.append(best)
            work[best] = 0xFF
        top = rng.random() < 0.5
        values = {
            "bldcnt": rng.randrange(1 << 14), "bldalpha": rng.randrange(32) | (rng.randrange(32) << 8),
            "bldy": rng.randrange(32), "topScreen": int(top), "dispcnt": rng.randrange(1 << 16),
            "winout": rng.randrange(1 << 14), "rasterWindows": int(rng.random() < 0.8),
            "bg0as3d": int(bg0as3d), "inMasterBrightMode": rng.randrange(4),
        }
        if rng.random() < 0.5:
            values["bldcnt"] = (values["bldcnt"] & ~0xC0) | (rng.choice((1, 2, 3)) << 6)
        factor = float(rng.randrange(17))
        backdrop = [rng.randrange(256) / 255.0 for _ in range(3)] + [1.0]
        low = 0.5 if top else 0.0
        high = low + 0.5
        quad = (c.c_float * 30)(-1, -1, 1, 0, low, -1, 1, 1, 0, high, 1, -1, 1, 1, low,
                                1, -1, 1, 1, low, 1, 1, 1, 1, high, -1, 1, 1, 0, high)
        buffer_data(0x8892, c.sizeof(quad), quad, 0x88E4)
        results = {}
        for name, program in programs.items():
            use(program)
            setter = set_i if name == "original" else (lambda loc, v: set_f(loc, float(v)))
            for n in range(4):
                set_i(location(program, f"bgTexture{n}".encode()), n)
                set_i(location(program, f"objTexture{n}".encode()), 4 + n)
                setter(location(program, f"bgOrder{n}".encode()), order[n])
                setter(location(program, f"bgPriorities{n}".encode()), priorities[n])
            set_i(location(program, b"objWindowTexture"), 9)
            for key, value in values.items():
                setter(location(program, key.encode()), value)
            set_f(location(program, b"inMasterBrightFactor"), factor)
            set_4f(location(program, b"backdropColor"), *backdrop)
            clear_color(0, 0, 0, 0)
            clear(0x4000)
            draw(4, 0, 6)
            pixels = (c.c_ubyte * (SIZE * SIZE * 4))()
            read(0, 0, SIZE, SIZE, 0x1908, 0x1401, pixels)
            results[name] = bytes(pixels)
        if error():
            raise SystemExit(f"OpenGL error in draw {draw_index}")
        a, b = results["original"], results["vita"]
        for o in range(0, len(a), 4):
            d = max(abs(a[o + k] - b[o + k]) for k in range(3))
            worst = max(worst, d)
            if d > 1:
                mismatches += 1
                if mismatches <= 5:
                    print(f"mismatch draw {draw_index} pixel {o // 4}: original {a[o:o + 4].hex()} vita {b[o:o + 4].hex()} {values}")
    cases = args.draws * SIZE * SIZE
    print(f"{renderer}: {cases} pixel cases over {args.draws} draws; mismatches {mismatches}; worst channel difference {worst}")
    if mismatches:
        raise SystemExit(1)
    print("The Vita compositor matches the adapted original compositor on all randomized cases.")


if __name__ == "__main__":
    main()
