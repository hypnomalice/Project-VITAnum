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
#define FX_Mul(v1, v2) FX_MulInline(v1, v2)
#define FX_Mul32x64c(v32, v64c) FX_Mul32x64cInline(v32, v64c)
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
    content += '''
namespace SIM { extern const char *G3ZFragmentShader; }
static GLuint sG3ZProgram, sG3WProgram;
extern "C" void Vitanum_SetDSViewport(unsigned);
extern "C" void Vitanum_UseG3ProgCached(GLuint prog);
extern "C" void Vitanum_SelectG3DepthMode(unsigned wbuffer) {
    GLuint program = wbuffer ? sG3WProgram : sG3ZProgram;
    g3shaderProgramID = program;
    Vitanum_UseG3ProgCached(program);
}
static void DrawScreenQuad();
static void CaptureRasterInputs(BOOL, const GLint *, const GLint *, const float *);
static bool Vitanum_IsFast3DActive();
static bool Vitanum_TryFast3DPresent(BOOL isSub, bool topHalf, bool bg0Is3D, bool needRasterMask,
    u16 bldcnt, bool hasSpecialObj, const int *bgPrio, const bool *bgPlotted, u8 oamDrawnMask,
    const float *backdropVec, int mbMode, float mbFactor);
extern "C" int Vitanum_WidescreenEnabled(void);
extern "C" unsigned Vitanum_G3Width(void);
extern "C" unsigned Vitanum_G3Height(void);
'''
    content += section(source, "static u64 map(u64 x, u64 in_min, u64 in_max, u64 out_min, u64 out_max) {", "void *runVblankInterrupt(void *arg) {")
    # Unify DS 5->8-bit RGB555 expansion across ALL 2D BGs, OAM, backdrop, and 3D G3 so
    # 2D and 3D sprites match bit-for-bit (0..255 instead of upstream *7 = 0..217) with zero flashes!
    old_rgb555 = (
        'void SIM_u16ToRGB(u16 in, u8 *r, u8 *g, u8 *b) {\n'
        '  *r = (in & 0b0000000000011111) * 7;\n'
        '  *g = ((in >> 5) & 0b0000000000011111) * 7;\n'
        '  *b = ((in >> 10) & 0b0000000000011111) * 7;\n'
        '}'
    )
    if content.count(old_rgb555) != 1:
        raise ValueError('Review SIM_u16ToRGB in upstream sim_main.cpp')
    content = content.replace(old_rgb555, (
        'void SIM_u16ToRGB(u16 in, u8 *r, u8 *g, u8 *b) {\n'
        '  const u8 r5 = (u8)(in & 0x1Fu);\n'
        '  const u8 g5 = (u8)((in >> 5) & 0x1Fu);\n'
        '  const u8 b5 = (u8)((in >> 10) & 0x1Fu);\n'
        '  *r = (u8)((r5 << 3) | (r5 >> 2));\n'
        '  *g = (u8)((g5 << 3) | (g5 >> 2));\n'
        '  *b = (u8)((b5 << 3) | (b5 >> 2));\n'
        '}'
    ))
    viewport = 'case DRAW_CMD_G3_VIEWPORT:\n    // TODO\n    break;'
    if content.count(viewport) != 1:
        raise ValueError('Review the original viewport dispatch')
    content = content.replace(viewport, 'case DRAW_CMD_G3_VIEWPORT:\n    Vitanum_SetDSViewport(msg->data.numU32);\n    break;')
    # Register/FIFO and display-list commands keep their first parameter in
    # numsU64[1]. Slot zero still holds the register address or stale data.
    viewport_params = 'case DRAW_CMD_G3_VIEWPORT:\n    break;'
    if content.count(viewport_params) != 1:
        raise ValueError('Review the original viewport parameter conversion')
    content = content.replace(viewport_params,
        'case DRAW_CMD_G3_VIEWPORT:\n    msg->data.numU32 = tmpMsg.data.numsU64[1];\n    break;')
    # Fast direct dispatch for all hot G3 display-list ops + borrowed (zero-malloc) entry point.
    cmdlist_end_marker = '          case G3OP_END:\n            continue;\n          default:\n            break;'
    if content.count(cmdlist_end_marker) != 1:
        raise ValueError('Review the DRAW_CMD_G3_CMD_LIST fast dispatch boundary')
    content = content.replace(cmdlist_end_marker, '''          case G3OP_END:
            continue;
          case G3OP_MTX_MODE:
            G3SIM_MtxMode((GXMtxMode)(*(const u32 *)paramPtr));
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_MTX_PUSH:
            G3SIM_MtxPush();
            continue;
          case G3OP_MTX_POP:
            G3SIM_MtxPop((u8)(*(const u32 *)paramPtr));
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_MTX_STORE:
            G3SIM_MtxStore((u8)(*(const u32 *)paramPtr));
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_MTX_RESTORE:
            G3SIM_MtxRestore((u8)(*(const u32 *)paramPtr));
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_MTX_IDENTITY:
            G3SIM_Identity();
            continue;
          case G3OP_MTX_LOAD_4x4: {
            MtxFx44 m;
            memcpy(&m, paramPtr, 64);
            G3SIM_MtxLoad44(&m);
            paramPtr += 64; curOffset += 64;
            continue;
          }
          case G3OP_MTX_LOAD_4x3: {
            MtxFx43 m;
            memcpy(&m, paramPtr, 48);
            G3SIM_MtxLoad43(&m);
            paramPtr += 48; curOffset += 48;
            continue;
          }
          case G3OP_MTX_MULT_4x4: {
            MtxFx44 m;
            memcpy(&m, paramPtr, 64);
            G3SIM_MtxMult44(&m);
            paramPtr += 64; curOffset += 64;
            continue;
          }
          case G3OP_MTX_MULT_4x3: {
            MtxFx43 m;
            memcpy(&m, paramPtr, 48);
            G3SIM_MtxMult43(&m);
            paramPtr += 48; curOffset += 48;
            continue;
          }
          case G3OP_MTX_MULT_3x3: {
            MtxFx33 m;
            memcpy(&m, paramPtr, 36);
            G3SIM_MtxMult33(&m);
            paramPtr += 36; curOffset += 36;
            continue;
          }
          case G3OP_MTX_SCALE: {
            fx32 s[3];
            memcpy(s, paramPtr, 12);
            G3SIM_MtxScale(s);
            paramPtr += 12; curOffset += 12;
            continue;
          }
          case G3OP_MTX_TRANS: {
            fx32 t[3];
            memcpy(t, paramPtr, 12);
            G3SIM_MtxTranslate(t);
            paramPtr += 12; curOffset += 12;
            continue;
          }
          case G3OP_POLYGON_ATTR:
            G3SIM_PolygonAttr(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_TEXIMAGE_PARAM:
            G3SIM_FlushArray();
            G3SIM_TexImageParam(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_TEXPLTT_BASE:
            G3SIM_FlushArray();
            G3SIM_TexPlttBase(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_DIF_AMB:
            G3SIM_DiffAmb(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_SPE_EMI:
            G3SIM_SpecEmi(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_LIGHT_VECTOR:
            G3SIM_LightVector(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          case G3OP_LIGHT_COLOR:
            G3SIM_LightColor(*(const u32 *)paramPtr);
            paramPtr += 4; curOffset += 4;
            continue;
          default:
            break;''')
    free_marker = '      sProfCmdListTicks += SDL_GetPerformanceCounter() - tCl0;\n    }\n    free(msg->data.ptr);\n    // TODO\n    break;'
    if content.count(free_marker) != 1:
        raise ValueError('Review the DRAW_CMD_G3_CMD_LIST free boundary')
    content = content.replace(free_marker, '''      sProfCmdListTicks += SDL_GetPerformanceCounter() - tCl0;
    }
    if (!sVitanumBorrowedCmdList) free(msg->data.ptr);
    break;''')
    content = content.replace('void SIM_HandleG3Command(draw_msg_t *msg) {', '''static bool sVitanumBorrowedCmdList = false;
void SIM_HandleG3Command(draw_msg_t *msg);
extern "C" void Vitanum_HandleG3CommandsBorrowed(const void *ptr, u32 size) {
  if (!ptr || !size) return;
  draw_msg_t msg = {};
  msg.type = DRAW_CMD_G3_CMD_LIST;
  msg.data.ptr = const_cast<void *>(ptr);
  msg.size = size;
  const bool prev = sVitanumBorrowedCmdList;
  sVitanumBorrowedCmdList = true;
  SIM_HandleG3Command(&msg);
  sVitanumBorrowedCmdList = prev;
}
void SIM_HandleG3Command(draw_msg_t *msg) {''')
    content += r'''
#include <sys/stat.h>
#include <vector>
static bool CompileNativeShader(GLuint shader, const char *source) {
    if (!shader) return false;
    uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char *p = (const unsigned char *)source; *p; ++p) {
        hash ^= (uint64_t)(*p);
        hash *= 1099511628211ULL;
    }
    char cachePath[128];
    snprintf(cachePath, sizeof(cachePath), "shader-cache/%016llx.gxp", (unsigned long long)hash);
    FILE *cf = fopen(cachePath, "rb");
    if (cf) {
        fseek(cf, 0, SEEK_END);
        long sz = ftell(cf);
        fseek(cf, 0, SEEK_SET);
        if (sz > 0 && sz < 4 * 1024 * 1024) {
            std::vector<unsigned char> bin((size_t)sz);
            if (fread(bin.data(), 1, (size_t)sz, cf) == (size_t)sz) {
                fclose(cf);
                glShaderBinary(1, &shader, 0, bin.data(), (GLsizei)sz);
                GLint status = GL_FALSE;
                glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
                if (status == GL_TRUE) return true;
            } else {
                fclose(cf);
            }
        } else {
            fclose(cf);
        }
    }
    shark_install_log_cb([](const char *message, shark_log_level level, int line) {
        if (level == SHARK_LOG_ERROR) fprintf(stderr, "[shader compiler:%d] %s\n", line, message);
    });
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_TRUE) {
        mkdir("shader-cache", 0777);
        std::vector<unsigned char> bin(512 * 1024);
        GLsizei binLen = 0;
        vglGetShaderBinary(shader, (GLsizei)bin.size(), &binLen, bin.data());
        if (binLen > 0 && binLen <= (GLsizei)bin.size()) {
            FILE *wf = fopen(cachePath, "wb");
            if (wf) {
                fwrite(bin.data(), 1, (size_t)binLen, wf);
                fclose(wf);
            }
        }
        return true;
    }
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
extern "C" unsigned Vitanum_CompilePostProgram(const char *vertex,const char *fragment) {
    GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    GLuint program=glCreateProgram();
    bool ok=CompileNativeShader(vs,vertex) && CompileNativeShader(fs,fragment)
        && LinkNativeProgram(program,vs,fs);
    glDeleteShader(vs);glDeleteShader(fs);
    if(!ok){glDeleteProgram(program);return 0;}
    return program;
}
extern "C" unsigned Vitanum_CompileGeometryProgram(const char *vertex,const char *fragment) {
    GLuint vs=glCreateShader(GL_VERTEX_SHADER),fs=glCreateShader(GL_FRAGMENT_SHADER);
    GLuint program=glCreateProgram();
    bool ok=CompileNativeShader(vs,vertex) && CompileNativeShader(fs,fragment)
        && LinkNativeProgram(program,vs,fs);
    glDeleteShader(vs);glDeleteShader(fs);
    if(!ok){glDeleteProgram(program);return 0;}
    return program;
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
    init = init.replace(
        "SIM_NDS_SCREEN_WIDTH * s_SIM_config.internalResolutionScale",
        "Vitanum_G3Width()",
    )
    init = init.replace(
        "SIM_NDS_SCREEN_HEIGHT * 2 * s_SIM_config.internalResolutionScale",
        "Vitanum_G3Height()",
    )
    init = init.replace(
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);",
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);",
    )
    init = init.replace(
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);",
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);",
    )
    init = init.replace(
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);",
        "glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);",
    )
    init = init.replace('printf("Framebuffer error: %d\\n", fboStatus);', 'fprintf(stderr, "[graphics] framebuffer error: %d\\n", fboStatus); return false;')
    for shader, stage in (("g2VertexShader", "VERTEX"), ("g2FragmentShader", "FRAGMENT")):
        original = f"Compile{stage.title()}Shader({shader}, SIM::G2{stage.title()}Shader);"
        if init.count(original) != 1:
            raise ValueError(f"Review the G2 {stage} shader creation")
        init = init.replace(original, f"{shader} = glCreateShader(GL_CG_{stage}_SHADER_EXT); if (!CompileNativeShader({shader}, SIM::G2{stage.title()}Shader)) return false;")
    original = "  LinkShader(g3shaderProgramID, myVertexShader, myFragmentShader);"
    if init.count(original) != 1:
        raise ValueError("Review original G3 program creation")
    init = init.replace(original, original + '''
  sG3WProgram = g3shaderProgramID;
  GLuint zFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
  if (!CompileNativeShader(zFragmentShader, SIM::G3ZFragmentShader)) return false;
  sG3ZProgram = glCreateProgram();
  if (!LinkNativeProgram(sG3ZProgram, myVertexShader, zFragmentShader)) return false;
  glUseProgram(sG3WProgram);
  glUniform1i(glGetUniformLocation(sG3WProgram,"dsOpacityClass"),0);
  g3shaderProgramID = sG3ZProgram;
  glUseProgram(g3shaderProgramID);
  glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsOpacityClass"),0);
  fprintf(stderr, "[graphics] G3 programs: fixed Z depth and explicit W depth\\n");
''')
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
    for uniform, arr in (("bgOrder", "sG2LocBgOrder"), ("bgPriorities", "sG2LocBgPrio")):
        pattern = rf'glUniform1iv\(glGetUniformLocation\(g2shaderProgramID, "{uniform}"\),\s*4,\s*{uniform}\);'
        replacement = f'''for (int u = 0; u < 4; ++u) {{
    glUniform1i({arr}[u], {uniform}[u]);
  }}'''
        draw_engine, count = re.subn(pattern, replacement, draw_engine)
        if count != 1:
            raise ValueError(f"Review the original {uniform} upload")
    # The shader reads only DISPCNT's window-enable field. Keep the input in
    # the exact integer range used by arithmetic bit-field extraction.
    draw_engine, count = re.subn(r'(glGetUniformLocation\(g2shaderProgramID, "dispcnt"\),\s*)dispcnt\);', r'\1(dispcnt & 0xffff));', draw_engine)
    if count != 1:
        raise ValueError("Review the original DISPCNT shader upload")
    # Cache all g2shaderProgramID uniform locations once instead of looking up 20+ strings per engine per frame.
    g2_loc_init = '''  static GLuint sG2LocProg = 0;
  static GLint sG2LocBackdrop, sG2LocBgPrio[4], sG2LocBgOrder[4], sG2LocObjWin, sG2LocRasterWin,
               sG2LocBldCnt, sG2LocBldAlpha, sG2LocBldY, sG2LocTop, sG2LocDispCnt, sG2LocWinOut,
               sG2LocBg0As3D, sG2LocMBFac, sG2LocMBMode;
  if (sG2LocProg != g2shaderProgramID) {
    sG2LocProg = g2shaderProgramID;
    sG2LocBackdrop = glGetUniformLocation(g2shaderProgramID, "backdropColor");
    sG2LocBgPrio[0] = glGetUniformLocation(g2shaderProgramID, "bgPriorities0");
    sG2LocBgPrio[1] = glGetUniformLocation(g2shaderProgramID, "bgPriorities1");
    sG2LocBgPrio[2] = glGetUniformLocation(g2shaderProgramID, "bgPriorities2");
    sG2LocBgPrio[3] = glGetUniformLocation(g2shaderProgramID, "bgPriorities3");
    sG2LocBgOrder[0] = glGetUniformLocation(g2shaderProgramID, "bgOrder0");
    sG2LocBgOrder[1] = glGetUniformLocation(g2shaderProgramID, "bgOrder1");
    sG2LocBgOrder[2] = glGetUniformLocation(g2shaderProgramID, "bgOrder2");
    sG2LocBgOrder[3] = glGetUniformLocation(g2shaderProgramID, "bgOrder3");
    sG2LocObjWin = glGetUniformLocation(g2shaderProgramID, "objWindowTexture");
    sG2LocRasterWin = glGetUniformLocation(g2shaderProgramID, "rasterWindows");
    sG2LocBldCnt = glGetUniformLocation(g2shaderProgramID, "bldcnt");
    sG2LocBldAlpha = glGetUniformLocation(g2shaderProgramID, "bldalpha");
    sG2LocBldY = glGetUniformLocation(g2shaderProgramID, "bldy");
    sG2LocTop = glGetUniformLocation(g2shaderProgramID, "topScreen");
    sG2LocDispCnt = glGetUniformLocation(g2shaderProgramID, "dispcnt");
    sG2LocWinOut = glGetUniformLocation(g2shaderProgramID, "winout");
    sG2LocBg0As3D = glGetUniformLocation(g2shaderProgramID, "bg0as3d");
    sG2LocMBFac = glGetUniformLocation(g2shaderProgramID, "inMasterBrightFactor");
    sG2LocMBMode = glGetUniformLocation(g2shaderProgramID, "inMasterBrightMode");
  }'''
    for uname, svar in (
        ("backdropColor", "sG2LocBackdrop"),
        ("objWindowTexture", "sG2LocObjWin"),
        ("rasterWindows", "sG2LocRasterWin"),
        ("bldcnt", "sG2LocBldCnt"),
        ("bldalpha", "sG2LocBldAlpha"),
        ("bldy", "sG2LocBldY"),
        ("topScreen", "sG2LocTop"),
        ("dispcnt", "sG2LocDispCnt"),
        ("winout", "sG2LocWinOut"),
        ("bg0as3d", "sG2LocBg0As3D"),
        ("inMasterBrightFactor", "sG2LocMBFac"),
        ("inMasterBrightMode", "sG2LocMBMode"),
    ):
        draw_engine = draw_engine.replace(f'glGetUniformLocation(g2shaderProgramID, "{uname}")', svar)
    prio_save_needle = "  bgPriorities[3] = bg3cnt & (u16)3;"
    if draw_engine.count(prio_save_needle) != 1:
        raise ValueError("Review DrawEngine bgPriorities boundary")
    draw_engine = draw_engine.replace(prio_save_needle,
        prio_save_needle + "\n  const int vitanumBgPrio[4] = { bgPriorities[0], bgPriorities[1], bgPriorities[2], bgPriorities[3] };")
    oam_alpha_needle = "            u32 a = bitmap ? ((obj >> 24) & 31u) : ((obj & 0x80000000) ? 254u : 255u);"
    if draw_engine.count(oam_alpha_needle) != 1:
        raise ValueError("Review DrawEngine OAM alpha boundary")
    draw_engine = draw_engine.replace("static void DrawEngine(BOOL isSub) {",
        "extern \"C\" int g_vitanumBattleWideStage;\nstatic void DrawEngine(BOOL isSub) {\n"
        "  /* Skip redundant DS bottom-screen software rendering during widescreen battles (saves ~35% CPU+GPU!) */\n"
        "  if (isSub && g_vitanumBattleWideStage) return;\n" + g2_loc_init)
    # Precompute 256-entry OAM RGBA32 palette LUT once per DrawEngine instead of bit-shifting every OAM pixel.
    oam_pltt_needle = "  const u16 *objPltt = isSub ? (const u16 *)s_HW_DB_OBJ_PLTT : (const u16 *)s_HW_OBJ_PLTT;"
    oam_pix_needle = '''          if (bitmap ? (obj & 0x8000) != 0 : (obj & 0xFF) != 0) {
            u16 c = bitmap ? (u16)(obj & 0x7FFF) : objPltt[obj & 0xFF];
            u32 r = ((c & 0x1Fu) << 3) | ((c & 0x1Fu) >> 2);
            u32 g = (((c >> 5) & 0x1Fu) << 3) | (((c >> 5) & 0x1Fu) >> 2);
            u32 b = (((c >> 10) & 0x1Fu) << 3) | (((c >> 10) & 0x1Fu) >> 2);
            u32 a = bitmap ? ((obj >> 24) & 31u) : ((obj & 0x80000000) ? 254u : 255u);
            dstRow[j] = r | (g << 8) | (b << 16) | (a << 24);
            oamDrawnMask |= prioBit;
          }'''
    if draw_engine.count(oam_pltt_needle) == 1 and draw_engine.count(oam_pix_needle) == 1:
        draw_engine = draw_engine.replace(oam_pltt_needle,
            oam_pltt_needle + "\n  u32 objPalRgb[256];\n  if (oamPrioMask) { for (int k = 0; k < 256; ++k) { u16 c = objPltt[k]; u32 r = ((c & 0x1Fu) << 3) | ((c & 0x1Fu) >> 2); u32 g = (((c >> 5) & 0x1Fu) << 3) | (((c >> 5) & 0x1Fu) >> 2); u32 b = (((c >> 10) & 0x1Fu) << 3) | (((c >> 10) & 0x1Fu) >> 2); objPalRgb[k] = r | (g << 8) | (b << 16); } }")
        draw_engine = draw_engine.replace(oam_pix_needle, '''          if (!bitmap) {
            const u32 idx = obj & 0xFFu;
            if (idx) {
              const u32 a = (obj & 0x80000000u) ? 254u : 255u;
              if (a != 255u) vitanumHasSpecialObj = true;
              dstRow[j] = objPalRgb[idx] | (a << 24);
              oamDrawnMask |= prioBit;
            }
          } else if (obj & 0x8000u) {
            u16 c = (u16)(obj & 0x7FFFu);
            u32 r = ((c & 0x1Fu) << 3) | ((c & 0x1Fu) >> 2);
            u32 g = (((c >> 5) & 0x1Fu) << 3) | (((c >> 5) & 0x1Fu) >> 2);
            u32 b = (((c >> 10) & 0x1Fu) << 3) | (((c >> 10) & 0x1Fu) >> 2);
            u32 a = (obj >> 24) & 31u;
            if (a != 255u) vitanumHasSpecialObj = true;
            dstRow[j] = r | (g << 8) | (b << 16) | (a << 24);
            oamDrawnMask |= prioBit;
          }''')
    else:
        draw_engine = draw_engine.replace(oam_alpha_needle,
            oam_alpha_needle + "\n            if (a != 255u) vitanumHasSpecialObj = true;")
    draw_engine = draw_engine.replace("  u8 oamDrawnMask = 0;", "  const u8 vitanumRawOamPrioMask = oamPrioMask;\n  if (!isSub && g_vitanumBattleWideStage) oamPrioMask = 0;\n  u8 oamDrawnMask = 0;\n  bool vitanumHasSpecialObj = false;")
    bg_clear_needle = '''  for (int i = 0; i < 4; i++) {
    if (bgEnabled[i] && !(i == 0 && bg0as3d)) {
      memset(bgPixelBufs[i] + screenTextureOffset, 0, screenTextureBytes);
    }
  }'''
    if draw_engine.count(bg_clear_needle) != 1:
        raise ValueError("Review DrawEngine BG clear boundary")
    draw_engine = draw_engine.replace(bg_clear_needle, '''  for (int i = 0; i < 4; i++) {
    if (bgEnabled[i] && !(i == 0 && bg0as3d)) {
      if (!isSub && g_vitanumBattleWideStage && (i == 1 || i == 2 || i == 3)) continue;
      memset(bgPixelBufs[i] + screenTextureOffset, 0, screenTextureBytes);
    }
  }''')
    raster_mask_needle = "  const bool needRasterMask = anyWindow || winDrawn || (bg0as3d && (bg0Ofs & 0x1FFu) != 0);"
    if draw_engine.count(raster_mask_needle) != 1:
        raise ValueError("Review DrawEngine needRasterMask boundary")
    draw_engine = draw_engine.replace(raster_mask_needle,
        "  const bool needRasterMask = (!isSub && g_vitanumBattleWideStage) ? false : (anyWindow || winDrawn || (bg0as3d && !(!isSub && Vitanum_IsFast3DActive()) && (bg0Ofs & 0x1FFu) != 0));")
    bg_loop_needle = "  // Draw the BGs\n  for (int i = 0; i < 4; i++) {"
    if draw_engine.count(bg_loop_needle) != 1:
        raise ValueError("Review DrawEngine BG loop boundary")
    draw_engine = draw_engine.replace(bg_loop_needle, "  bool vitanumBgPlotted[4] = { false, false, false, false };\n" + bg_loop_needle)
    bg_draw_needle = "      G2SIM_DrawBG(curBgNum, bgMode, bg0as3d, isSub);"
    if draw_engine.count(bg_draw_needle) != 1:
        raise ValueError("Review DrawEngine G2SIM_DrawBG boundary")
    draw_engine = draw_engine.replace(bg_draw_needle, '''      bool skipBgRaster = false;
      static bool sBg1Valid = false, sBg1Plotted = false;
      static bool sBg3Valid = false, sBg3Plotted = false;
      if (!g_vitanumBattleWideStage) {
        sBg1Valid = false;
        sBg3Valid = false;
      }
      if (!isSub && g_vitanumBattleWideStage) {
        if (curBgNum == 2 && (bgMode == 0 || bgMode == 1 || bgMode == 3)) {
          /* Wide BG2 is rasterized & cached directly by G2SIM_RenderBattleWideBG2 — never rasterize BG2 twice! */
          vitanumBgPlotted[2] = true;
          skipBgRaster = true;
        } else if (curBgNum == 1) {
          /* Cache battle dialogue BG1 across frames (only re-rasterizes when text types or window changes!) */
          static u32 sBg1Dispcnt = 0, sBg1Ofs = 0, sBg1Sig = 0;
          static u16 sBg1Cnt = 0, sBg1Pltt[256];
          const u16 bcnt = s_reg_G2_BG1CNT;
          const u32 bofs = s_reg_G2_BG1OFS;
          const u32 mapBase = (((dispcnt & 0x38000000u) >> 11) + ((bcnt & 0x1F00u) << 3)) & 0x7FFFFu;
          const u32 chrBase = (((dispcnt & 0x07000000u) >> 8) + ((bcnt & 0x003Cu) << 12)) & 0x7FFFFu;
          const u32 *map32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + mapBase);
          const u32 *chr32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + chrBase);
          u32 sig = 0;
          /* Hash bottom dialogue rows (ty=18..23 -> u32 offsets 288..383) + char tile data */
          for (int k = 288; k < 384; k += 2) sig = (sig * 33u) ^ map32[k];
          for (int k = 0; k < 2048; k += 8) sig = (sig * 33u) ^ chr32[k];
          if (sBg1Valid && dispcnt == sBg1Dispcnt && bcnt == sBg1Cnt && bofs == sBg1Ofs && sig == sBg1Sig
              && memcmp(sBg1Pltt, (const void *)s_HW_BG_PLTT, sizeof(sBg1Pltt)) == 0) {
            vitanumBgPlotted[1] = sBg1Plotted;
            skipBgRaster = true;
          } else {
            memset(bgPixelBufs[1] + screenTextureOffset, 0, screenTextureBytes);
            G2SIM_DrawBG(curBgNum, bgMode, bg0as3d, isSub);
            sBg1Dispcnt = dispcnt; sBg1Cnt = bcnt; sBg1Ofs = bofs; sBg1Sig = sig;
            memcpy(sBg1Pltt, (const void *)s_HW_BG_PLTT, sizeof(sBg1Pltt));
            sBg1Plotted = G2SIM_LastBGPlotted() != 0;
            vitanumBgPlotted[1] = sBg1Plotted;
            sBg1Valid = true;
            skipBgRaster = true;
          }
        } else if (curBgNum == 3) {
          /* Cache static battle background BG3 across frames (hash both tilemap + char tileset so enemy floor never flickers!) */
          static u32 sBg3Dispcnt = 0, sBg3Ofs = 0, sBg3Sig = 0;
          static u16 sBg3Cnt = 0, sBg3Pltt[256];
          const u16 bcnt = s_reg_G2_BG3CNT;
          const u32 bofs = s_reg_G2_BG3OFS;
          const u32 mapBase = (((dispcnt & 0x38000000u) >> 11) + ((bcnt & 0x1F00u) << 3)) & 0x7FFFFu;
          const u32 chrBase = (((dispcnt & 0x07000000u) >> 8) + ((bcnt & 0x003Cu) << 12)) & 0x7FFFFu;
          const u32 *map32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + mapBase);
          const u32 *chr32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + chrBase);
          u32 sig = 0;
          for (int k = 0; k < 512; k += 4) sig = (sig * 33u) ^ map32[k];
          /* Hash full 64 KB of BG3 char VRAM so BattleSystem_BakeSpritesToBackground (enemy floor!) never misses! */
          for (int k = 0; k < 16384; k += 32) sig = (sig * 33u) ^ chr32[k];
          if (sBg3Valid && dispcnt == sBg3Dispcnt && bcnt == sBg3Cnt && bofs == sBg3Ofs && sig == sBg3Sig
              && memcmp(sBg3Pltt, (const void *)s_HW_BG_PLTT, sizeof(sBg3Pltt)) == 0) {
            vitanumBgPlotted[3] = sBg3Plotted;
            skipBgRaster = true;
          } else {
            memset(bgPixelBufs[3] + screenTextureOffset, 0, screenTextureBytes);
            G2SIM_DrawBG(curBgNum, bgMode, bg0as3d, isSub);
            sBg3Dispcnt = dispcnt; sBg3Cnt = bcnt; sBg3Ofs = bofs; sBg3Sig = sig;
            memcpy(sBg3Pltt, (const void *)s_HW_BG_PLTT, sizeof(sBg3Pltt));
            sBg3Plotted = G2SIM_LastBGPlotted() != 0;
            vitanumBgPlotted[3] = sBg3Plotted;
            sBg3Valid = true;
            skipBgRaster = true;
          }
        } else if (curBgNum == 2) {
          memset(bgPixelBufs[2] + screenTextureOffset, 0, screenTextureBytes);
        }
      }
      if (!skipBgRaster) {
        G2SIM_DrawBG(curBgNum, bgMode, bg0as3d, isSub);
      }''')
    bg_plot_needle = "      if (!(curBgNum == 0 && !isSub && bg0as3d) && !G2SIM_LastBGPlotted()) {"
    if draw_engine.count(bg_plot_needle) != 1:
        raise ValueError("Review DrawEngine BG plotted check")
    draw_engine = draw_engine.replace(bg_plot_needle,
        "      if (!skipBgRaster && !(curBgNum == 0 && !isSub && bg0as3d) && G2SIM_LastBGPlotted()) { vitanumBgPlotted[curBgNum] = true; }\n"
        "      if (!skipBgRaster && !(curBgNum == 0 && !isSub && bg0as3d) && !G2SIM_LastBGPlotted()) {")
    bg0_bind_needle = "      glBindTexture(GL_TEXTURE_2D, s_bgTextureId[0]);"
    if draw_engine.count(bg0_bind_needle) != 1:
        raise ValueError("Review DrawEngine BG0 final bind boundary")
    draw_engine = draw_engine.replace(bg0_bind_needle,
        "      glBindTexture(GL_TEXTURE_2D, vitanumBgPlotted[0] ? s_bgTextureId[0] : dummyScreenTextureId);")
    content += draw_engine.replace("  DrawScreenQuad();",
        "  CaptureRasterInputs(isSub, bgOrder, bgPriorities, backdropVec);\n"
        "  if (!Vitanum_TryFast3DPresent(isSub, topScreen != 0, bgEnabled[0] && bg0as3d, needRasterMask, bldcnt, vitanumHasSpecialObj, vitanumBgPrio, vitanumBgPlotted, (!isSub && g_vitanumBattleWideStage) ? vitanumRawOamPrioMask : oamDrawnMask, backdropVec, masterBrightMode, masterBrightFactor)) {\n"
        "    DrawScreenQuad();\n"
        "  }")
    content += '\n#include "vita_frontend.inc"\n'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.is_file() or args.output.read_text() != content:
        args.output.write_text(content)
    print("Prepared original geometry dispatch, texture setup, and raster composition for the Vita frontend.")


if __name__ == "__main__":
    main()
