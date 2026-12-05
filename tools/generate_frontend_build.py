#!/usr/bin/env python3
"""Reuse the pinned renderer's game-facing routines with a native Vita frontend."""

import argparse
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def section(source: str, begin: str, end: str) -> str:
    if source.count(begin) != 1 or source.count(end) != 1:
        raise ValueError(f"Review the upstream frontend boundary: {begin}")
    return source[source.index(begin):source.index(end, source.index(begin))]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    source = (ROOT / "engine/subprojects/libntr/libraries/sim/src/sim_main.cpp").read_text()
    content = '''// Generated from the pinned libntr portable renderer; do not edit.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <ctime>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <vitaGL.h>
#include <nitro.h>
#include <nitro/snd/common/work.h>
#include <nitro/snd/common/command.h>
#include <simulator/sim.h>
#include <simulator/sim_audio.h>
#include <simulator/sim_net.h>
#include <simulator/drawmsg.h>
#include <simulator/g3_draw.h>
#include <simulator/g3_handler.h>
#include <simulator/sim_shaders.hpp>
#include "sim_g2.h"
#include "vita_platform.h"
SIM_config_type s_SIM_config = {};
static u8 s_numG3DrawsThisFrame;
void G2SIM_BeginRaster(void);
void G2SIM_ApplyRasterLine(u32 line);
void G2SIM_EndRaster(void);
u8 G2SIM_WindowMask(int x, int y, u8 isSub, bool objWindow);
'''
    content += section(source, "u8 s_SIM_DBG_BGenable[4]", "static u8 isMouseDown")
    content += section(source, "GLuint SIM_GetTextureID() {", "static void DrawScreenQuad() {")
    content += '\nstatic void DrawScreenQuad();\nstatic void CaptureRasterInputs(BOOL, const GLint *, const GLint *, const float *);\n'
    content += section(source, "static u64 map(u64 x, u64 in_min, u64 in_max, u64 out_min, u64 out_max) {", "void *runVblankInterrupt(void *arg) {")
    content += r'''
static bool CompileNativeShader(GLuint shader, const char *source) {
    if (!shader) return false;
    shark_install_log_cb([](const char *message, shark_log_level level, int line) {
        if (level == SHARK_LOG_ERROR) fprintf(stderr, "[shader compiler:%d] %s\n", line, message);
    });
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_TRUE) return true;
    char log[4096] = {};
    GLsizei length = 0;
    glGetShaderInfoLog(shader, sizeof(log), &length, log);
    fprintf(stderr, "[shader] compilation failed: %s\n", log);
    return false;
}
static bool LinkNativeProgram(GLuint program, GLuint vertex, GLuint fragment) {
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "position");
    glBindAttribLocation(program, 1, "texCoord");
    glBindAttribLocation(program, 2, "inColor");
    glLinkProgram(program);
    GLint status = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status == GL_TRUE) return true;
    char log[4096] = {};
    GLsizei length = 0;
    glGetProgramInfoLog(program, sizeof(log), &length, log);
    fprintf(stderr, "[shader] linking failed: %s\n", log);
    return false;
}
'''
    content += '\nstatic bool InitializeGraphics() {\n'
    init = section(source, "  GLenum glErrCode;", "  SDL_GL_SwapWindow(window);\n\n  // Setup ImGui")
    macro_start = init.index("#define CompileShaderCommon(")
    macro_end = init.index("#define CompileVertexShader(")
    init = init[:macro_start] + "#define CompileShaderCommon(_id, _source) if (!CompileNativeShader(_id, _source)) return false;\n\n" + init[macro_end:]
    macro_start = init.index("#define LinkShader(")
    macro_end = init.index("  GenerateTexture(dummyScreenTextureId")
    init = init[:macro_start] + "#define LinkShader(_id, _vertex, _fragment) if (!LinkNativeProgram(_id, _vertex, _fragment)) return false; glUseProgram(_id);\n\n" + init[macro_end:]
    init = init.replace('printf("Framebuffer error: %d\\n", fboStatus);', 'fprintf(stderr, "[graphics] framebuffer error: %d\\n", fboStatus); return false;')
    for shader, stage in (("g2VertexShader", "VERTEX"), ("g2FragmentShader", "FRAGMENT")):
        original = f"Compile{stage.title()}Shader({shader}, SIM::G2{stage.title()}Shader);"
        if init.count(original) != 1:
            raise ValueError(f"Review the G2 {stage} shader creation")
        init = init.replace(original, f"{shader} = glCreateShader(GL_CG_{stage}_SHADER_EXT); if (!CompileNativeShader({shader}, SIM::G2{stage.title()}Shader)) return false;")
    content += init
    content += '''
  for (int i = 0; i < 4; ++i) {
    char name[32];
    snprintf(name, sizeof(name), "bgTexture%d", i);
    glUniform1i(glGetUniformLocation(g2shaderProgramID, name), s_bgTexUnits[i]);
    snprintf(name, sizeof(name), "objTexture%d", i);
    glUniform1i(glGetUniformLocation(g2shaderProgramID, name), s_objTexUnits[i]);
  }
  // Disabled layers sample this texture. Unlike desktop drivers, native GPU
  // allocation with a null image does not supply transparent zero pixels.
  const size_t transparentBytes = 256 * 384 * 4;
  void *transparentPixels = calloc(1, transparentBytes);
  if (!transparentPixels) return false;
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, dummyScreenTextureId);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 384, GL_RGBA, GL_UNSIGNED_BYTE, transparentPixels);
  free(transparentPixels);
  glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
  glClearColor(0, 0, 0, 0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  GLint g2Status, g3Status;
  glGetProgramiv(g2shaderProgramID, GL_LINK_STATUS, &g2Status);
  glGetProgramiv(g3shaderProgramID, GL_LINK_STATUS, &g3Status);
  return g2Status == GL_TRUE && g3Status == GL_TRUE;
}
'''
    draw_engine = section(source, "static void DrawEngine(BOOL isSub) {", "#if defined(SDK_BUILD_OSX) || defined(SDK_BUILD_WIN64)\nstatic void CopyFrontBufferToBackBuffer() {")
    if draw_engine.count("  DrawScreenQuad();") != 1:
        raise ValueError("Review the original composition draw boundary")
    import re
    for uniform in ("bgOrder", "bgPriorities"):
        pattern = rf'glUniform1iv\(glGetUniformLocation\(g2shaderProgramID, "{uniform}"\),\s*4,\s*{uniform}\);'
        replacement = f'''for (int u = 0; u < 4; ++u) {{
    char name[32];
    snprintf(name, sizeof(name), "{uniform}%d", u);
    glUniform1i(glGetUniformLocation(g2shaderProgramID, name), {uniform}[u]);
  }}'''
        draw_engine, count = re.subn(pattern, replacement, draw_engine)
        if count != 1:
            raise ValueError(f"Review the original {uniform} upload")
    # The shader reads only DISPCNT's window-enable field. Keep the input in
    # the exact integer range used by arithmetic bit-field extraction.
    draw_engine, count = re.subn(r'(glGetUniformLocation\(g2shaderProgramID, "dispcnt"\),\s*)dispcnt\);', r'\1(dispcnt & 0xffff));', draw_engine)
    if count != 1:
        raise ValueError("Review the original DISPCNT shader upload")
    content += draw_engine.replace("  DrawScreenQuad();", "  CaptureRasterInputs(isSub, bgOrder, bgPriorities, backdropVec);\n  DrawScreenQuad();")
    content += '\n#include "vita_frontend.inc"\n'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.is_file() or args.output.read_text() != content:
        args.output.write_text(content)
    print("Prepared original geometry dispatch, texture setup, and raster composition for the Vita frontend.")


if __name__ == "__main__":
    main()
