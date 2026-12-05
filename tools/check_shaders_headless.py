#!/usr/bin/env python3
"""Compile original/adapted shaders with Mesa software EGL; never open a window.

This checks desktop GLSL syntax/linking. It does not execute the VitaGL
translator or Vita GPU compiler, and cannot establish Vita rendering behavior.
"""

import ctypes as c
import ctypes.util
import os
import re
from generate_vita_shaders import ROOT, SHADERS, adapt


def bind(library, name, result, *arguments):
    function = getattr(library, name)
    function.restype = result
    function.argtypes = list(arguments)
    return function


def render_g2(gl, program, variant):
    """Compare real pixels for independently selected layers and blending."""
    uint, integer, pointer = c.c_uint, c.c_int, c.c_void_p
    use = bind(gl, "glUseProgram", None, uint)
    location = bind(gl, "glGetUniformLocation", integer, uint, c.c_char_p)
    set_int = bind(gl, "glUniform1i", None, integer, integer)
    set_ints = bind(gl, "glUniform1iv", None, integer, integer, c.POINTER(integer))
    set_vec4 = bind(gl, "glUniform4f", None, integer, c.c_float, c.c_float, c.c_float, c.c_float)
    gen_vaos = bind(gl, "glGenVertexArrays", None, integer, c.POINTER(uint))
    bind_vao = bind(gl, "glBindVertexArray", None, uint)
    gen_buffers = bind(gl, "glGenBuffers", None, integer, c.POINTER(uint))
    bind_buffer = bind(gl, "glBindBuffer", None, uint, uint)
    buffer_data = bind(gl, "glBufferData", None, uint, c.c_ssize_t, pointer, uint)
    attrib = bind(gl, "glVertexAttribPointer", None, uint, integer, uint, c.c_ubyte, integer, pointer)
    enable_attrib = bind(gl, "glEnableVertexAttribArray", None, uint)
    gen_textures = bind(gl, "glGenTextures", None, integer, c.POINTER(uint))
    active_texture = bind(gl, "glActiveTexture", None, uint)
    bind_texture = bind(gl, "glBindTexture", None, uint, uint)
    tex_parameter = bind(gl, "glTexParameteri", None, uint, uint, integer)
    tex_image = bind(gl, "glTexImage2D", None, uint, integer, integer, integer, integer, integer, uint, uint, pointer)
    draw = bind(gl, "glDrawArrays", None, uint, integer, integer)
    read = bind(gl, "glReadPixels", None, integer, integer, integer, integer, uint, uint, pointer)
    viewport = bind(gl, "glViewport", None, integer, integer, integer, integer)
    clear_color = bind(gl, "glClearColor", None, c.c_float, c.c_float, c.c_float, c.c_float)
    clear = bind(gl, "glClear", None, uint)
    delete_buffers = bind(gl, "glDeleteBuffers", None, integer, c.POINTER(uint))
    delete_vaos = bind(gl, "glDeleteVertexArrays", None, integer, c.POINTER(uint))
    delete_textures = bind(gl, "glDeleteTextures", None, integer, c.POINTER(uint))
    error = bind(gl, "glGetError", uint)
    vao, vbo, textures = uint(), uint(), (uint * 10)()
    gen_vaos(1, c.byref(vao))
    gen_buffers(1, c.byref(vbo))
    gen_textures(10, textures)
    try:
        use(program)
        bind_vao(vao)
        bind_buffer(0x8892, vbo)
        vertices = (c.c_float * 30)(
            -1, -1, 0, 0, .5, 1, -1, 0, 1, .5, -1, 1, 0, 0, 1,
            -1, 1, 0, 0, 1, 1, -1, 0, 1, .5, 1, 1, 0, 1, 1)
        buffer_data(0x8892, c.sizeof(vertices), vertices, 0x88E4)
        for index, size, offset in ((0, 3, 0), (1, 2, 12)):
            enable_attrib(index)
            attrib(index, size, 0x1406, 0, 20, pointer(offset))
        # Eight visibly distinct layers catch aliased sampler assignments.
        colors = [(240, 32, 16, 255), (16, 220, 48, 255), (32, 64, 232, 255), (216, 192, 24, 255),
                  (200, 32, 200, 255), (32, 208, 208, 255), (232, 112, 32, 255), (128, 48, 224, 255)]
        for index in range(10):
            active_texture(0x84C0 + index)
            bind_texture(0x0DE1, textures[index])
            for setting in (0x2800, 0x2801):
                tex_parameter(0x0DE1, setting, 0x2600)
            pixel = (c.c_ubyte * 4)(*(colors[index] if index < 8 else (0, 0, 0, 0)))
            tex_image(0x0DE1, 0, 0x8058, 1, 1, 0, 0x1908, 0x1401, pixel)
        for kind, start, count in (("bg", 0, 4), ("obj", 4, 5)):
            if variant == "original":
                units = (integer * count)(*range(start, start + count))
                set_ints(location(program, f"{kind}Texture".encode()), count, units)
            else:
                for index in range(4):
                    set_int(location(program, f"{kind}Texture{index}".encode()), start + index)
        def setting(name, value):
            set_int(location(program, name.encode()), value)
        setting("objWindowTexture", 9)
        setting("topScreen", 1)
        setting("rasterWindows", 0)
        setting("dispcnt", 1 << 15)
        for name, values in (("bgOrder", (0, 1, 2, 3)), ("bgPriorities", (3, 2, 1, 0))):
            if variant == "original":
                set_ints(location(program, name.encode()), 4, (integer * 4)(*values))
            else:
                for index, value in enumerate(values):
                    setting(f"{name}{index}", value)
        set_vec4(location(program, b"backdropColor"), .1, .2, .3, 1)
        viewport(0, 0, 8, 8)
        cases = [(f"bg{i}", 1 << i, 0, 0) for i in range(4)]
        cases += [(f"obj{i}", 16, 0, 0) for i in range(4)]
        cases += [("blend", 3 | 32, 2 | (1 << 6) | (1 << 8), 8 | (8 << 8)),
                  ("brighten", 1 | 32, 1 | (2 << 6), 0), ("darken", 2 | 32, 2 | (3 << 6), 0)]
        cases += [(f"mask{mask}", mask, 0, 0) for mask in range(64)]
        results = {}
        for name, mask, blend, alpha in cases:
            setting("rasterWindows", int(name.startswith("mask")))
            if name.startswith("mask"):
                active_texture(0x84C0 + 9)
                bind_texture(0x0DE1, textures[9])
                tex_image(0x0DE1, 0, 0x8058, 1, 1, 0, 0x1908, 0x1401, (c.c_ubyte * 4)(mask, 0, 0, 255))
            for index in range(4):
                active_texture(0x84C0 + 4 + index)
                bind_texture(0x0DE1, textures[4 + index])
                color = colors[4 + index] if name == f"obj{index}" else (0, 0, 0, 0)
                tex_image(0x0DE1, 0, 0x8058, 1, 1, 0, 0x1908, 0x1401, (c.c_ubyte * 4)(*color))
            setting("winout", mask)
            setting("bldcnt", blend)
            setting("bldalpha", alpha)
            setting("bldy", 8)
            clear_color(0, 0, 0, 0)
            clear(0x4000)
            draw(4, 0, 6)
            pixels = (c.c_ubyte * (8 * 8 * 4))()
            read(0, 0, 8, 8, 0x1908, 0x1401, pixels)
            results[name] = bytes(pixels)
        if error():
            raise RuntimeError(f"OpenGL error during {variant} G2 pixel checks")
        for index in range(4):
            if results[f"bg{index}"][:3] != bytes(colors[index][:3]):
                raise RuntimeError(f"{variant} BG{index} did not use its own texture")
            if results[f"obj{index}"][:3] != bytes(colors[index + 4][:3]):
                raise RuntimeError(f"{variant} OBJ{index} did not use its own texture")
        expected_blend = [(a + b) / 2 for a, b in zip(colors[0][:3], colors[1][:3])]
        if any(abs(actual - expected) > 1 for actual, expected in zip(results["blend"][:3], expected_blend)):
            raise RuntimeError(f"{variant} color blending did not combine the visible layers")
        return results
    finally:
        delete_textures(10, textures)
        delete_buffers(1, c.byref(vbo))
        delete_vaos(1, c.byref(vao))


def main():
    os.environ.update(LIBGL_ALWAYS_SOFTWARE="true", EGL_PLATFORM="surfaceless",
                      GALLIUM_DRIVER="llvmpipe", LP_NUM_THREADS="2")
    egl = c.CDLL(ctypes.util.find_library("EGL") or "libEGL.so.1")
    gl = c.CDLL(ctypes.util.find_library("GL") or "libGL.so.1")
    ptr, integer, unsigned = c.c_void_p, c.c_int, c.c_uint
    get_display = bind(egl, "eglGetDisplay", ptr, ptr)
    initialize = bind(egl, "eglInitialize", unsigned, ptr, c.POINTER(integer), c.POINTER(integer))
    bind_api = bind(egl, "eglBindAPI", unsigned, unsigned)
    choose_config = bind(egl, "eglChooseConfig", unsigned, ptr, c.POINTER(integer), c.POINTER(ptr), integer, c.POINTER(integer))
    create_surface = bind(egl, "eglCreatePbufferSurface", ptr, ptr, ptr, c.POINTER(integer))
    create_context = bind(egl, "eglCreateContext", ptr, ptr, ptr, ptr, c.POINTER(integer))
    make_current = bind(egl, "eglMakeCurrent", unsigned, ptr, ptr, ptr, ptr)
    destroy_surface = bind(egl, "eglDestroySurface", unsigned, ptr, ptr)
    destroy_context = bind(egl, "eglDestroyContext", unsigned, ptr, ptr)
    terminate = bind(egl, "eglTerminate", unsigned, ptr)
    display, surface, context = get_display(None), None, None
    try:
        major, minor = integer(), integer()
        if not display or not initialize(display, c.byref(major), c.byref(minor)):
            raise RuntimeError("Software surfaceless EGL initialization failed")
        if not bind_api(0x30A2):
            raise RuntimeError("OpenGL EGL API unavailable")
        config, count = ptr(), integer()
        attributes = (integer * 9)(0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3038)
        if not choose_config(display, attributes, c.byref(config), 1, c.byref(count)) or not count.value:
            raise RuntimeError("No software OpenGL pbuffer configuration")
        surface = create_surface(display, config, (integer * 5)(0x3057, 8, 0x3056, 8, 0x3038))
        context = create_context(display, config, None,
                                 (integer * 7)(0x3098, 3, 0x30FB, 3, 0x30FD, 2, 0x3038))
        if not surface or not context or not make_current(display, surface, surface, context):
            raise RuntimeError("Software OpenGL context creation failed")
        renderer = bind(gl, "glGetString", c.c_char_p, unsigned)(0x1F01).decode()
        if "llvmpipe" not in renderer.lower() and "softpipe" not in renderer.lower():
            raise RuntimeError(f"Refusing a non-software renderer: {renderer}")
        print(f"Headless software renderer: {renderer}")
        create_shader = bind(gl, "glCreateShader", unsigned, unsigned)
        shader_source = bind(gl, "glShaderSource", None, unsigned, integer, c.POINTER(c.c_char_p), c.POINTER(integer))
        compile_shader = bind(gl, "glCompileShader", None, unsigned)
        shader_status = bind(gl, "glGetShaderiv", None, unsigned, unsigned, c.POINTER(integer))
        shader_log = bind(gl, "glGetShaderInfoLog", None, unsigned, integer, c.POINTER(integer), c.c_char_p)
        delete_shader = bind(gl, "glDeleteShader", None, unsigned)
        create_program = bind(gl, "glCreateProgram", unsigned)
        attach = bind(gl, "glAttachShader", None, unsigned, unsigned)
        bind_attribute = bind(gl, "glBindAttribLocation", None, unsigned, unsigned, c.c_char_p)
        link = bind(gl, "glLinkProgram", None, unsigned)
        program_status = bind(gl, "glGetProgramiv", None, unsigned, unsigned, c.POINTER(integer))
        program_log = bind(gl, "glGetProgramInfoLog", None, unsigned, integer, c.POINTER(integer), c.c_char_p)
        delete_program = bind(gl, "glDeleteProgram", None, unsigned)
        source_root = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders"
        reference_pixels = None
        for variant in ("original", "adapted"):
            for pipeline in ("g2", "g3"):
                shaders = []
                program = create_program()
                try:
                    for stage, kind in (("vertex", 0x8B31), ("fragment", 0x8B30)):
                        name = f"{pipeline}_{stage}"
                        original = (source_root / f"{name}.glsl").read_text()
                        text = adapt(original, name) if variant == "adapted" else re.fullmatch(r'\s*R""\((.*)\)""\s*', original, re.S)[1]
                        shader = create_shader(kind)
                        shaders.append(shader)
                        encoded = c.c_char_p(text.encode())
                        shader_source(shader, 1, c.byref(encoded), None)
                        compile_shader(shader)
                        status = integer()
                        shader_status(shader, 0x8B81, c.byref(status))
                        if not status.value:
                            log = c.create_string_buffer(16384)
                            shader_log(shader, len(log), None, log)
                            raise RuntimeError(f"{variant} {name}: {log.value.decode()}")
                        attach(program, shader)
                    for index, name in enumerate((b"position", b"texCoord", b"inColor")):
                        bind_attribute(program, index, name)
                    link(program)
                    status = integer()
                    program_status(program, 0x8B82, c.byref(status))
                    if not status.value:
                        log = c.create_string_buffer(16384)
                        program_log(program, len(log), None, log)
                        raise RuntimeError(f"{variant} {pipeline} link: {log.value.decode()}")
                    print(f"{variant} {pipeline}: both shader stages compiled and linked")
                    if pipeline == "g2":
                        pixels = render_g2(gl, program, variant)
                        if reference_pixels is None:
                            reference_pixels = pixels
                        elif pixels != reference_pixels:
                            raise RuntimeError("Adapted G2 pixels differ from the original shader")
                finally:
                    for shader in shaders:
                        delete_shader(shader)
                    delete_program(program)
        print("Original/adapted G2 pixels match across independent layers, OBJ, blending, brightness, and all 64 window masks.")
        print("Software GLSL checks passed. VitaGL translation and device output require separate validation.")
    finally:
        if display:
            make_current(display, None, None, None)
            if context:
                destroy_context(display, context)
            if surface:
                destroy_surface(display, surface)
            terminate(display)


if __name__ == "__main__":
    main()
