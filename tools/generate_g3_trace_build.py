#!/usr/bin/env python3
"""Prepare native batch streaming, opt-in sampling and matched-draw capture."""
from pathlib import Path
import argparse

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    text = (ROOT / "engine/subprojects/libntr/libraries/sim/src/g3_draw.cpp").read_text()
    declaration = """
#include <cstdio>
#include <SDL2/SDL.h>
#include "g3_trace_api.h"
#include "g3_metadata_stream.h"
#include "vita_platform.h"
extern "C" void Vitanum_SelectG3DepthMode(unsigned);
extern "C" void Vitanum_BeginNextFrameG3(void);
extern "C" bool Vitanum_DSScanlinesEnabled(void);
extern GLuint g3shaderProgramID;
static void TraceG3Draw(const G3SIM_Vertex_t *, u32,
    const G3SIM_PolygonAttr_t &, const G3SIM_TexImageParam_t &, u8, bool);
static void TraceG3MetadataVertices(const G3SIM_Vertex_t *,u32);
static void CaptureG3TraceColor();
static void CaptureG3TraceMetadata();
static void RenderG3Edges();
static void CaptureG3Edges(const char *);
#include "g3_coverage.h"
static VitanumG3MetadataStream sG3MetadataStream;
static void Vitanum_AppendG3Metadata(unsigned index) {
    if(Vitanum_G3MetadataEnabled())sG3MetadataStream.append(index);
}
static void QueueG3Metadata(const G3SIM_Vertex_t *,const G3SIM_Vertex_t *,u32,
    const G3SIM_PolygonAttr_t &,const G3SIM_TexImageParam_t &,u8);
static void RenderG3Metadata();
static void DrawG3WithPolygonIDs(const G3SIM_Vertex_t *,u32,const G3SIM_PolygonAttr_t &,const G3SIM_TexImageParam_t &,u8,bool);
"""
    needle = "static void DrawVertices(const G3SIM_Vertex_t *vertices, u32 count)"
    if text.count(needle) != 1:
        raise ValueError("Review the original G3 draw interface")
    text = text.replace(needle, declaration + "\n" + needle)
    marker='static void TrimTextureCache()'
    if text.count(marker)!=1:raise ValueError('Review the layer texture lifetime boundary')
    text=text.replace(marker,'static bool G3LayersPinsTexture(GLuint);\n'+marker)
    marker='''        auto oldest = sTextureCache.begin();
        for (auto it = sTextureCache.begin(); it != sTextureCache.end(); ++it) {
            if (it->second.lastFrame < oldest->second.lastFrame) {
                oldest = it;
            }
        }'''
    if text.count(marker)!=1:raise ValueError('Review cache eviction while auxiliary geometry is retained')
    text=text.replace(marker,'''        auto oldest = sTextureCache.end();
        for (auto it = sTextureCache.begin(); it != sTextureCache.end(); ++it) {
            if(G3LayersPinsTexture(it->second.id))continue;
            if(oldest==sTextureCache.end() || it->second.lastFrame<oldest->second.lastFrame)oldest=it;
        }
        if(oldest==sTextureCache.end())break; // Current generation still owns all entries.
''')
    # VitaGL treats INVALIDATE_RANGE as a full VBO allocation/copy. The
    # desktop streaming arena therefore copies 3.84 MB for every small batch.
    # Use the driver's normal orphaning/lifetime tracking for one exact batch.
    begin = text.index(needle)
    end = text.index("\nextern G3SIM_TexImageParam_t", begin)
    text = text[:begin] + '''static bool VitanumG3ProfEnabled()
{
    static const bool enabled = []() {
        FILE *f = fopen("verbose-profile.enabled", "rb");
        if (f) fclose(f);
        return f != nullptr;
    }();
    return enabled;
}
static u64 sG3ProfCovTicks = 0, sG3ProfDrawTicks = 0, sG3ProfTexTicks = 0, sG3ProfReportStart = 0;
static u32 sG3ProfDraws = 0, sG3ProfVerts = 0, sG3ProfFrames = 0, sG3ProfDrawsThisTick = 0;
static int sVitanumDrawBias = 0;
struct VitanumFrameTexSlot {
    u64 frame;
    u32 texOff, plttBase, fmt, sSize, tSize, color0, vramTex, vramPltt;
    GLuint id;
    GLenum wrapS, wrapT;
};
static VitanumFrameTexSlot sVitanumFrameTexCache[512];

/* Per-frame GL state & uniform shadow cache to eliminate redundant VitaGL
 * uniform buffer uploads and driver state churn across hundreds of G3 draws. */
static GLuint sG3CacheProg = 0;
static GLuint sG3CacheTex0 = 0;
static bool sG3CacheBlendInit = false;
static int sG3CacheDepthMask = -1;
static GLenum sG3CacheDepthFunc = 0;
static int sG3CacheCullMode = -1;
static int sG3CachePolyOffset = -1;
static bool sG3CacheVaoReady = false;

extern "C" void Vitanum_ResetG3StateCache(void)
{
    sG3CacheProg = 0;
    sG3CacheTex0 = 0;
    sG3CacheBlendInit = false;
    sG3CacheDepthMask = -1;
    sG3CacheDepthFunc = 0;
    sG3CacheCullMode = -1;
    sG3CachePolyOffset = -1;
    sG3CacheVaoReady = false;
}

static void Vitanum_BindTex0Cached(GLuint texId)
{
    if (sG3CacheTex0 != texId) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texId);
        sG3CacheTex0 = texId;
    }
}

extern "C" void Vitanum_UseG3ProgCached(GLuint prog)
{
    if (sG3CacheProg != prog) {
        glUseProgram(prog);
        sG3CacheProg = prog;
    }
}

static void VitanumG3RotateStream()
{
    sVitanumDrawBias = 0;
    if (VitanumG3ProfEnabled() && sG3ProfDrawsThisTick > 0) {
        ++sG3ProfFrames;
        sG3ProfDrawsThisTick = 0;
        const u64 now = SDL_GetPerformanceCounter();
        const u64 freq = SDL_GetPerformanceFrequency();
        if (!sG3ProfReportStart) sG3ProfReportStart = now;
        if (now - sG3ProfReportStart >= freq) {
            const double inv = 1000.0 / (double)freq;
            const double denom = sG3ProfFrames ? (double)sG3ProfFrames : 1.0;
            fprintf(stderr, "[g3-prof] draws=%.1f verts=%.0f tex_ms=%.2f cov_ms=%.2f draw_ms=%.2f (per G3 tick)\\n",
                sG3ProfDraws / denom, sG3ProfVerts / denom,
                sG3ProfTexTicks * inv / denom, sG3ProfCovTicks * inv / denom, sG3ProfDrawTicks * inv / denom);
            sG3ProfCovTicks = 0; sG3ProfDrawTicks = 0; sG3ProfTexTicks = 0;
            sG3ProfDraws = 0; sG3ProfVerts = 0; sG3ProfFrames = 0;
            sG3ProfReportStart = now;
        }
    }
}

static void DrawVertices(const G3SIM_Vertex_t *vertices, u32 count)
{
    const u64 t0 = VitanumG3ProfEnabled() ? SDL_GetPerformanceCounter() : 0;
    // Client-side vertex pointers stream directly into VitaGL's per-frame GXM
    // ring buffer with zero vglMalloc/vglFree and zero glBufferSubData stalls.
    if (!sG3CacheVaoReady) {
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        sG3CacheVaoReady = true;
    }
    const u8 *base = (const u8 *)vertices;
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(G3SIM_Vertex_t), base + offsetof(G3SIM_Vertex_t, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(G3SIM_Vertex_t), base + offsetof(G3SIM_Vertex_t, s));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(G3SIM_Vertex_t), base + offsetof(G3SIM_Vertex_t, r));
    glDrawArrays(GL_TRIANGLES, 0, count);
    if (t0) {
        sG3ProfDrawTicks += SDL_GetPerformanceCounter() - t0;
        ++sG3ProfDraws;
        ++sG3ProfDrawsThisTick;
        sG3ProfVerts += count;
    }
}

static void VitanumDrawVertices(const G3SIM_Vertex_t *vertices, u32 count,
    const G3SIM_PolygonAttr_t &attr, const G3SIM_TexImageParam_t &tex, u8 wbuffer, bool translucent,
    const G3SIM_Vertex_t *metadata)
{
    static const bool coverage = []() {
        FILE *disabled = fopen("g3-coverage.disabled", "rb");
        if (disabled) fclose(disabled);
        fprintf(stderr, "[g3 coverage] opaque edge tolerance %s\\n", disabled ? "OFF" : "ON");
        return disabled == nullptr;
    }();
    static std::vector<G3SIM_Vertex_t> expanded;
    // Fractional-alpha polygons must retain their original edges: overlapping
    // those edges would double-blend shadows and other translucent effects.
    if (coverage && !Vitanum_DSScanlinesEnabled() && !translucent && attr.alpha >= 1.0f && count % 3 == 0
        && tex.textureFormat != GX_TEXFMT_A3I5 && tex.textureFormat != GX_TEXFMT_A5I3) {
        const u64 tc0 = VitanumG3ProfEnabled() ? SDL_GetPerformanceCounter() : 0;
        expanded.resize(count);
        for (u32 i = 0; i < count; i += 3)
            Vitanum_ExpandRasterTriangle(vertices + i, expanded.data() + i);
        vertices = expanded.data();
        if (tc0) sG3ProfCovTicks += SDL_GetPerformanceCounter() - tc0;
    }
    static const bool sampleGridOptIn = []() {
        FILE *f = fopen("g3-sample-grid.enabled", "rb");
        if (f) fclose(f);
        fprintf(stderr, "[g3 sample grid] %s\\n", f ? "ON (DS 1/16 texel snap)" : "default");
        return f != nullptr;
    }();
    // Ensure G3 FBO and shader program are bound before setting any G3 uniforms
    // (critical for battle/cutscene sub-loops that emit G3 draws outside main.c!).
    Vitanum_BeginNextFrameG3();
    Vitanum_UseG3ProgCached(g3shaderProgramID);
    // Capture the actual submitted geometry, including the coverage tolerance.
    struct TraceUniformCache {
        GLuint prog = 0;
        GLint sampleGridLoc = -1, texSizeLoc = -1, metaPassLoc = -1;
        int lastSampleGrid = -1, lastMetaPass = -1;
        float lastTexW = -1.0f, lastTexH = -1.0f;
    };
    static TraceUniformCache sTraceCache[4];
    TraceUniformCache *tc = &sTraceCache[0];
    for (int i = 0; i < 4; ++i) {
        if (sTraceCache[i].prog == g3shaderProgramID) { tc = &sTraceCache[i]; break; }
        if (sTraceCache[i].prog == 0) {
            tc = &sTraceCache[i];
            tc->prog = g3shaderProgramID;
            tc->sampleGridLoc = glGetUniformLocation(g3shaderProgramID, "dsSampleGrid");
            tc->texSizeLoc = glGetUniformLocation(g3shaderProgramID, "dsTextureSize");
            tc->metaPassLoc = glGetUniformLocation(g3shaderProgramID, "dsMetadataPass");
            break;
        }
    }
    const int wantGrid = (Vitanum_DSScanlinesEnabled() || sampleGridOptIn) ? 1 : 0;
    if (tc->sampleGridLoc >= 0 && tc->lastSampleGrid != wantGrid) {
        glUniform1i(tc->sampleGridLoc, wantGrid);
        tc->lastSampleGrid = wantGrid;
    }
    if (wantGrid && tc->texSizeLoc >= 0) {
        const float tw = tex.textureSSize ? (float)tex.textureSSize : 1.0f;
        const float th = tex.textureTSize ? (float)tex.textureTSize : 1.0f;
        if (tc->lastTexW != tw || tc->lastTexH != th) {
            glUniform2f(tc->texSizeLoc, tw, th);
            tc->lastTexW = tw;
            tc->lastTexH = th;
        }
    }
    TraceG3Draw(vertices, count, attr, tex, wbuffer, translucent);
    if (tc->metaPassLoc >= 0 && tc->lastMetaPass != 0) {
        glUniform1i(tc->metaPassLoc, 0);
        tc->lastMetaPass = 0;
    }
    if(Vitanum_G3MetadataEnabled())QueueG3Metadata(metadata,vertices,count,attr,tex,wbuffer);
    if(Vitanum_G3MetadataEnabled())TraceG3MetadataVertices(metadata,count);
    const bool applyTreeBias = !translucent && !attr.depthTest;
    if (applyTreeBias) {
        if (sG3CachePolyOffset != 1) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            sG3CachePolyOffset = 1;
        }
        glPolygonOffset(0.0f, (GLfloat)(sVitanumDrawBias++));
    } else if (sG3CachePolyOffset != 0) {
        glDisable(GL_POLYGON_OFFSET_FILL);
        sG3CachePolyOffset = 0;
    }
    DrawG3WithPolygonIDs(vertices,count,attr,tex,wbuffer,translucent);
    if (applyTreeBias) {
        glDisable(GL_POLYGON_OFFSET_FILL);
        sG3CachePolyOffset = 0;
    }
}
''' + text[end:]
    poly_state_old = '''static void ApplyPolygonState(const G3SIM_PolygonAttr_t &attr, bool translucent = false)
{
    // Accumulate premultiplied RGB and coverage separately. Squaring the
    // source alpha loses coverage when the 2D compositor blends BG0 later.
    glEnable(GL_BLEND);
    glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
        GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    // Transparent particles must not occlude later particles unless requested
    // by the polygon. Opaque draws and framebuffer clears still write depth.
    glDepthMask(!translucent || attr.translucentDepth ? GL_TRUE : GL_FALSE);
    glDepthFunc(attr.depthTest ? GL_LEQUAL : GL_LESS);
    if (attr.cullMode == GX_CULL_NONE) {
        glDisable(GL_CULL_FACE);
    } else {
        glEnable(GL_CULL_FACE);
        glCullFace(attr.cullMode == GX_CULL_ALL ? GL_FRONT_AND_BACK
            : attr.cullMode == GX_CULL_FRONT ? GL_BACK : GL_FRONT);
    }
}'''
    poly_state_new = '''static void ApplyPolygonState(const G3SIM_PolygonAttr_t &attr, bool translucent = false)
{
    if (!sG3CacheBlendInit) {
        glEnable(GL_BLEND);
        glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
            GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        sG3CacheBlendInit = true;
    }
    const int wantMask = (!translucent || attr.translucentDepth) ? 1 : 0;
    if (sG3CacheDepthMask != wantMask) {
        glDepthMask(wantMask ? GL_TRUE : GL_FALSE);
        sG3CacheDepthMask = wantMask;
    }
    const GLenum wantFunc = attr.depthTest ? GL_LEQUAL : GL_LESS;
    if (sG3CacheDepthFunc != wantFunc) {
        glDepthFunc(wantFunc);
        sG3CacheDepthFunc = wantFunc;
    }
    const int wantCull = (int)attr.cullMode;
    if (sG3CacheCullMode != wantCull) {
        if (attr.cullMode == GX_CULL_NONE) {
            glDisable(GL_CULL_FACE);
        } else {
            glEnable(GL_CULL_FACE);
            glCullFace(attr.cullMode == GX_CULL_ALL ? GL_FRONT_AND_BACK
                : attr.cullMode == GX_CULL_FRONT ? GL_BACK : GL_FRONT);
        }
        sG3CacheCullMode = wantCull;
    }
}'''
    if text.count(poly_state_old) != 1:
        raise ValueError("Review ApplyPolygonState boundary")
    text = text.replace(poly_state_old, poly_state_new)
    uloc_struct_old = '''struct G3UniformLocs {
    GLuint program = 0;
    GLint myTexture = -1;
    GLint useTexture = -1;
    GLint polygonMode = -1;
    GLint useWBuffer = -1;
    GLint useFog = -1;
    GLint fogColor = -1;
    GLint fogDepthBoundary = -1;
    GLint fogDensity = -1;
};'''
    uloc_struct_new = '''struct G3UniformLocs {
    GLuint program = 0;
    GLint myTexture = -1;
    GLint useTexture = -1;
    GLint polygonMode = -1;
    GLint useWBuffer = -1;
    GLint useFog = -1;
    GLint fogColor = -1;
    GLint fogDepthBoundary = -1;
    GLint fogDensity = -1;
    int lastMyTexture = -1;
    int lastUseTexture = -1;
    int lastPolygonMode = -1;
    int lastUseWBuffer = -1;
    int lastUseFog = -1;
};'''
    if text.count(uloc_struct_old) != 1:
        raise ValueError("Review G3UniformLocs struct boundary")
    text = text.replace(uloc_struct_old, uloc_struct_new)
    text = text.replace("static const G3UniformLocs &GetG3UniformLocs(GLuint program)",
                        "static G3UniformLocs &GetG3UniformLocs(GLuint program)")
    text = text.replace("const G3UniformLocs &uLocs = GetG3UniformLocs(g3shaderProgramID);",
                        "G3UniformLocs &uLocs = GetG3UniformLocs(g3shaderProgramID);")
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.myTexture, 0);",
        "if (uLocs.lastMyTexture != 0) { glProgramUniform1i(g3shaderProgramID, uLocs.myTexture, 0); uLocs.lastMyTexture = 0; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.useTexture, 1);",
        "if (uLocs.lastUseTexture != 1) { glProgramUniform1i(g3shaderProgramID, uLocs.useTexture, 1); uLocs.lastUseTexture = 1; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, GetG3UniformLocs(g3shaderProgramID).useTexture, 0);",
        "{ G3UniformLocs &ul = GetG3UniformLocs(g3shaderProgramID); if (ul.lastUseTexture != 0) { glProgramUniform1i(g3shaderProgramID, ul.useTexture, 0); ul.lastUseTexture = 0; } }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.useTexture, 0);",
        "if (uLocs.lastUseTexture != 0) { glProgramUniform1i(g3shaderProgramID, uLocs.useTexture, 0); uLocs.lastUseTexture = 0; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.polygonMode, s_curPolygonAttr.polygonMode);",
        "if (uLocs.lastPolygonMode != (int)s_curPolygonAttr.polygonMode) { glProgramUniform1i(g3shaderProgramID, uLocs.polygonMode, s_curPolygonAttr.polygonMode); uLocs.lastPolygonMode = (int)s_curPolygonAttr.polygonMode; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.polygonMode, item->polygonAttr.polygonMode);",
        "if (uLocs.lastPolygonMode != (int)item->polygonAttr.polygonMode) { glProgramUniform1i(g3shaderProgramID, uLocs.polygonMode, item->polygonAttr.polygonMode); uLocs.lastPolygonMode = (int)item->polygonAttr.polygonMode; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.useWBuffer, s_SIM_useWBuffer);",
        "if (uLocs.lastUseWBuffer != (int)s_SIM_useWBuffer) { glProgramUniform1i(g3shaderProgramID, uLocs.useWBuffer, s_SIM_useWBuffer); uLocs.lastUseWBuffer = (int)s_SIM_useWBuffer; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.useWBuffer, item->useWBuffer);",
        "if (uLocs.lastUseWBuffer != (int)item->useWBuffer) { glProgramUniform1i(g3shaderProgramID, uLocs.useWBuffer, item->useWBuffer); uLocs.lastUseWBuffer = (int)item->useWBuffer; }"
    )
    text = text.replace(
        "glProgramUniform1i(g3shaderProgramID, uLocs.useFog, useFog);",
        "if (uLocs.lastUseFog != useFog) { glProgramUniform1i(g3shaderProgramID, uLocs.useFog, useFog); uLocs.lastUseFog = useFog; }"
    )
    needle = "\tGLuint textureId = 0;"
    if text.count(needle) != 1:
        raise ValueError("Review the immediate G3 program selection boundary")
    text = text.replace(needle, "    Vitanum_BeginNextFrameG3();\n    Vitanum_SelectG3DepthMode(s_SIM_useWBuffer);\n" + needle)
    tex_start = "\tif( s_texImageParam.textureFormat != GX_TEXFMT_NONE )\n\t{"
    if text.count(tex_start) != 1:
        raise ValueError("Review the G3 texture lookup boundary")
    text = text.replace(tex_start, tex_start + """
        const u64 vitanumTexT0 = VitanumG3ProfEnabled() ? SDL_GetPerformanceCounter() : 0;
        const u32 vitanumTexIdx = ((s_texImageParam.textureOffset >> 3) ^ (s_texPlttBase >> 3) ^ ((u32)s_texImageParam.textureFormat << 5)) & 511u;
        VitanumFrameTexSlot &vitanumTexSlot = sVitanumFrameTexCache[vitanumTexIdx];
        const bool vitanumTexHit = (vitanumTexSlot.frame == sTextureCacheFrame + 1
            && vitanumTexSlot.texOff == s_texImageParam.textureOffset
            && vitanumTexSlot.plttBase == s_texPlttBase
            && vitanumTexSlot.fmt == (u32)s_texImageParam.textureFormat
            && vitanumTexSlot.sSize == s_texImageParam.textureSSize
            && vitanumTexSlot.tSize == s_texImageParam.textureTSize
            && vitanumTexSlot.color0 == (u32)s_texImageParam.color0
            && vitanumTexSlot.vramTex == (u32)s_SIM_GXVRamTex
            && vitanumTexSlot.vramPltt == (u32)s_SIM_GXVRamTexPltt);
        if (vitanumTexHit) {
            textureId = vitanumTexSlot.id;
            Vitanum_BindTex0Cached(textureId);
        } else {""")
    comp_vec = "        std::vector<u16> compressedDescriptors;"
    if text.count(comp_vec) != 1:
        raise ValueError("Review COMP4x4 descriptor vector")
    text = text.replace(comp_vec, "        static std::vector<u16> compressedDescriptors;")
    tex_wrap = '''        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
            !s_texImageParam.repeatS ? GL_CLAMP_TO_EDGE : s_texImageParam.flipS ? GL_MIRRORED_REPEAT : GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
            !s_texImageParam.repeatT ? GL_CLAMP_TO_EDGE : s_texImageParam.flipT ? GL_MIRRORED_REPEAT : GL_REPEAT);'''
    if text.count(tex_wrap) != 1:
        raise ValueError("Review the G3 texture wrap boundary")
    text = text.replace(tex_wrap, """        sG3CacheTex0 = textureId;
        vitanumTexSlot.frame = sTextureCacheFrame + 1;
        vitanumTexSlot.texOff = s_texImageParam.textureOffset;
        vitanumTexSlot.plttBase = s_texPlttBase;
        vitanumTexSlot.fmt = (u32)s_texImageParam.textureFormat;
        vitanumTexSlot.sSize = s_texImageParam.textureSSize;
        vitanumTexSlot.tSize = s_texImageParam.textureTSize;
        vitanumTexSlot.color0 = (u32)s_texImageParam.color0;
        vitanumTexSlot.vramTex = (u32)s_SIM_GXVRamTex;
        vitanumTexSlot.vramPltt = (u32)s_SIM_GXVRamTexPltt;
        vitanumTexSlot.id = textureId;
        vitanumTexSlot.wrapS = 0;
        vitanumTexSlot.wrapT = 0;
        }
        if (vitanumTexT0) sG3ProfTexTicks += SDL_GetPerformanceCounter() - vitanumTexT0;
        const GLenum wantWrapS = !s_texImageParam.repeatS ? GL_CLAMP_TO_EDGE : s_texImageParam.flipS ? GL_MIRRORED_REPEAT : GL_REPEAT;
        const GLenum wantWrapT = !s_texImageParam.repeatT ? GL_CLAMP_TO_EDGE : s_texImageParam.flipT ? GL_MIRRORED_REPEAT : GL_REPEAT;
        if (vitanumTexSlot.wrapS != wantWrapS) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wantWrapS);
            vitanumTexSlot.wrapS = wantWrapS;
        }
        if (vitanumTexSlot.wrapT != wantWrapT) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wantWrapT);
            vitanumTexSlot.wrapT = wantWrapT;
        }""")
    needle = "        ApplyPolygonState(item->polygonAttr, true);"
    if text.count(needle) != 1:
        raise ValueError("Review the deferred G3 program selection boundary")
    text = text.replace(needle, "        Vitanum_SelectG3DepthMode(item->useWBuffer);\n" + needle)
    needle = "        DrawVertices(s_G3DeferredVertices.data() + item->firstVertex, item->vertsCount);"
    if text.count(needle) != 1:
        raise ValueError("Review the deferred G3 draw")
    text = text.replace(needle, "        VitanumDrawVertices(s_G3DeferredVertices.data() + item->firstVertex, item->vertsCount, item->polygonAttr, item->texImageParam, item->useWBuffer, true, Vitanum_G3MetadataEnabled()?sG3MetadataStream.deferredData(item->firstVertex):nullptr);")
    # The immediate path has its own wrapper at the end of the original file.
    needle = "DrawVertices(s_G3DrawVerts, s_G3DrawCurVertIdx);"
    if text.count(needle) != 1:
        raise ValueError("Review the immediate G3 draw")
    text = text.replace(needle, "VitanumDrawVertices(s_G3DrawVerts, s_G3DrawCurVertIdx, s_curPolygonAttr, s_texImageParam, s_SIM_useWBuffer, false, Vitanum_G3MetadataEnabled()?sG3MetadataStream.data():nullptr);")
    marker='        s_G3DeferredVertices.insert(s_G3DeferredVertices.end(), s_G3DrawVerts,'
    if text.count(marker)!=1:raise ValueError('Review the deferred metadata arena')
    text=text.replace(marker,'''        if(Vitanum_G3MetadataEnabled() && !sG3MetadataStream.defer(s_G3DrawCurVertIdx,item->firstVertex))
            Vitanum_Fatal("G3 metadata deferred offset mismatch");
'''+marker)
    marker='    TrimTextureCache();'
    if text.count(marker)!=1:raise ValueError('Review metadata texture lifetime')
    text=text.replace(marker,'''    CaptureG3TraceColor(); // Before switching the executing color target.
    RenderG3Metadata(); // Before cache trimming can delete borrowed texture IDs.
    sG3MetadataStream.clearDeferred();
    VitanumG3RotateStream();
'''+marker)
    # Replace per-draw-call 32-element fog uniform uploads with a cached 256x1
    # GL_LINEAR LUT texture (GL_TEXTURE2) + fogRange uniform, eliminating both
    # ~5,100 uniform uploads/frame and the SGX543 binary-search shader stall.
    fog_locs_needle = "    GLint fogDepthBoundary = -1;\n    GLint fogDensity = -1;"
    if text.count(fog_locs_needle) != 1:
        raise ValueError("Review G3UniformLocs fog fields")
    text = text.replace(fog_locs_needle, "    GLint fogLutTex = -1;\n    GLint fogRange = -1;")
    fog_init_needle = '            cache[i].fogDepthBoundary = glGetUniformLocation(program, "fogDepthBoundary");\n            cache[i].fogDensity = glGetUniformLocation(program, "fogDensity");'
    if text.count(fog_init_needle) != 1:
        raise ValueError("Review G3UniformLocs fog cache[i] init")
    text = text.replace(fog_init_needle, '            cache[i].fogLutTex = glGetUniformLocation(program, "fogLutTex");\n            cache[i].fogRange = glGetUniformLocation(program, "fogRange");')
    fog_init0_needle = '    cache[0].fogDepthBoundary = glGetUniformLocation(program, "fogDepthBoundary");\n    cache[0].fogDensity = glGetUniformLocation(program, "fogDensity");'
    if text.count(fog_init0_needle) != 1:
        raise ValueError("Review G3UniformLocs fog cache[0] init")
    text = text.replace(fog_init0_needle, '    cache[0].fogLutTex = glGetUniformLocation(program, "fogLutTex");\n    cache[0].fogRange = glGetUniformLocation(program, "fogRange");')
    fog_helper = '''
static GLuint sVitanumFogLutTex = 0;
static u64 sVitanumFogBoundFrame = ~0ULL;
static u32 sVitanumFogColorReg = ~0u, sVitanumFogDispReg = ~0u, sVitanumFogOffReg = ~0u;
static u32 sVitanumFogTableReg[8];
static float sVitanumFogFirstZ = 0.0f, sVitanumFogLastZ = 0.0f;
static float sVitanumFogColorF[4] = {0, 0, 0, 0};
static float sVitanumFogRangeF[4] = {0, 0, 0, 0};
static bool sVitanumFogValid = false;
static GLuint sVitanumFogSyncedProg = 0;
static u32 sVitanumFogGen = 0, sVitanumFogProgGen[4] = {0, 0, 0, 0};
static GLuint sVitanumFogProgIds[4] = {0, 0, 0, 0};

static void Vitanum_UploadFogLutFromArrays(const float *boundary, const float *density, float outRange[4])
{
    u8 lutRgba[256 * 4];
    const float firstZ = boundary[0];
    const float lastZ = boundary[31];
    const float span = lastZ - firstZ;
    const float invSpan = (span > 1e-6f) ? (1.0f / span) : 0.0f;
    outRange[0] = firstZ;
    outRange[1] = invSpan;
    outRange[2] = 0.0f;
    outRange[3] = 0.0f;
    int slot = 0;
    for (int k = 0; k < 256; ++k) {
        const float z = firstZ + span * ((float)k / 255.0f);
        float d;
        if (span <= 1e-6f || z <= firstZ) {
            d = density[0];
        } else if (z >= lastZ) {
            d = density[31];
        } else {
            while (slot < 30 && z >= boundary[slot + 1]) ++slot;
            const float z0 = boundary[slot];
            const float z1 = boundary[slot + 1];
            const float denom = z1 - z0;
            const float t = (denom > 1e-7f) ? ((z - z0) / denom) : 0.0f;
            d = density[slot] + (density[slot + 1] - density[slot]) * (t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t));
        }
        if (d < 0.0f) d = 0.0f;
        if (d > 1.0f) d = 1.0f;
        const u8 b = (u8)(d * 255.0f + 0.5f);
        lutRgba[k * 4 + 0] = b;
        lutRgba[k * 4 + 1] = b;
        lutRgba[k * 4 + 2] = b;
        lutRgba[k * 4 + 3] = 255u;
    }
    glActiveTexture(GL_TEXTURE2);
    if (!sVitanumFogLutTex) {
        glGenTextures(1, &sVitanumFogLutTex);
        glBindTexture(GL_TEXTURE_2D, sVitanumFogLutTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, lutRgba);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, sVitanumFogLutTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, lutRgba);
    }
    glActiveTexture(GL_TEXTURE0);
    sVitanumFogBoundFrame = sTextureCacheFrame;
}

static void Vitanum_BindAndSyncG3Fog(GLuint program, const G3UniformLocs &uLocs)
{
    const u32 dispKey = s_reg_G3X_DISP3DCNT & 0x0F80u;
    const u32 fogShift = (s_reg_G3X_DISP3DCNT >> 8) & 0xFu;
    const u32 fogStep = 0x400u >> fogShift;
    const u32 fogOffset = s_reg_G3X_FOG_OFFSET;
    float firstZ = ((float)(fogOffset + fogStep) / 32767.0f) * 2.0f - 1.0f;
    float lastZ = ((float)(fogOffset + fogStep * 32u) / 32767.0f) * 2.0f - 1.0f;
    if (CameraDistance_AdjustFogDepth) {
        firstZ = CameraDistance_AdjustFogDepth(firstZ);
        lastZ = CameraDistance_AdjustFogDepth(lastZ);
    }
    const u32 *fogTableWords = (const u32 *)&s_reg_G3X_FOG_TABLE_0;
    const bool regsChanged = !sVitanumFogValid
        || sVitanumFogColorReg != s_reg_G3X_FOG_COLOR
        || sVitanumFogDispReg != dispKey
        || sVitanumFogOffReg != fogOffset
        || sVitanumFogFirstZ != firstZ
        || sVitanumFogLastZ != lastZ
        || memcmp(sVitanumFogTableReg, fogTableWords, sizeof(sVitanumFogTableReg)) != 0;
    if (regsChanged) {
        sVitanumFogColorReg = s_reg_G3X_FOG_COLOR;
        sVitanumFogDispReg = dispKey;
        sVitanumFogOffReg = fogOffset;
        sVitanumFogFirstZ = firstZ;
        sVitanumFogLastZ = lastZ;
        memcpy(sVitanumFogTableReg, fogTableWords, sizeof(sVitanumFogTableReg));
        sVitanumFogColorF[0] = (float)(s_reg_G3X_FOG_COLOR & 31u) / 32.0f;
        sVitanumFogColorF[1] = (float)((s_reg_G3X_FOG_COLOR >> 5) & 31u) / 32.0f;
        sVitanumFogColorF[2] = (float)((s_reg_G3X_FOG_COLOR >> 10) & 31u) / 32.0f;
        sVitanumFogColorF[3] = (float)((s_reg_G3X_FOG_COLOR >> 16) & 31u) / 32.0f;
        float boundary[32], density[32];
        const u8 *fogTablePtr = (const u8 *)&s_reg_G3X_FOG_TABLE_0;
        for (int i = 0; i < 32; ++i) {
            float b = ((float)(fogOffset + fogStep * (u32)(i + 1)) / 32767.0f) * 2.0f - 1.0f;
            if (CameraDistance_AdjustFogDepth) b = CameraDistance_AdjustFogDepth(b);
            boundary[i] = b;
            density[i] = (float)fogTablePtr[i] / 127.0f;
        }
        Vitanum_UploadFogLutFromArrays(boundary, density, sVitanumFogRangeF);
        sVitanumFogValid = true;
        ++sVitanumFogGen;
    } else if (sVitanumFogBoundFrame != sTextureCacheFrame) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, sVitanumFogLutTex);
        glActiveTexture(GL_TEXTURE0);
        sVitanumFogBoundFrame = sTextureCacheFrame;
    }
    int slot = -1;
    for (int i = 0; i < 4; ++i) {
        if (sVitanumFogProgIds[i] == program) { slot = i; break; }
        if (sVitanumFogProgIds[i] == 0 && slot < 0) slot = i;
    }
    if (slot < 0) slot = 0;
    if (sVitanumFogProgIds[slot] != program || sVitanumFogProgGen[slot] != sVitanumFogGen) {
        sVitanumFogProgIds[slot] = program;
        sVitanumFogProgGen[slot] = sVitanumFogGen;
        if (uLocs.fogColor >= 0) glProgramUniform4f(program, uLocs.fogColor, sVitanumFogColorF[0], sVitanumFogColorF[1], sVitanumFogColorF[2], sVitanumFogColorF[3]);
        if (uLocs.fogRange >= 0) glProgramUniform4f(program, uLocs.fogRange, sVitanumFogRangeF[0], sVitanumFogRangeF[1], sVitanumFogRangeF[2], sVitanumFogRangeF[3]);
        if (uLocs.fogLutTex >= 0) glProgramUniform1i(program, uLocs.fogLutTex, 2);
    }
}
'''
    flush_needle = "void G3SIM_FlushArray()"
    if text.count(flush_needle) != 1:
        raise ValueError("Review G3SIM_FlushArray boundary")
    text = text.replace(flush_needle, fog_helper + "\n" + flush_needle)
    fog_block_start = text.index("\tif(useFog) {\n\t\t// Fog color")
    fog_block_end = text.index("\n\t// If this is a translucent draw", fog_block_start)
    text = text[:fog_block_start] + "\tif(useFog) {\n\t\tVitanum_BindAndSyncG3Fog(g3shaderProgramID, uLocs);\n\t}\n" + text[fog_block_end:]
    deferred_fog_needle = "        glProgramUniform1i(g3shaderProgramID, uLocs.useFog,\n            getbit(s_reg_G3X_DISP3DCNT, 7) && item->polygonAttr.fogEnable);"
    if text.count(deferred_fog_needle) != 1:
        raise ValueError("Review deferred G3 fog uniform boundary")
    text = text.replace(deferred_fog_needle,
        "        const int itemUseFog = getbit(s_reg_G3X_DISP3DCNT, 7) && item->polygonAttr.fogEnable;\n"
        "        if (uLocs.lastUseFog != itemUseFog) { glProgramUniform1i(g3shaderProgramID, uLocs.useFog, itemUseFog); uLocs.lastUseFog = itemUseFog; }\n"
        "        if (itemUseFog) Vitanum_BindAndSyncG3Fog(g3shaderProgramID, uLocs);")
    deferred_tex_needle = "\t\t\tglActiveTexture(GL_TEXTURE0);\n\t\t\tglBindTexture(GL_TEXTURE_2D, item->textureId);"
    if text.count(deferred_tex_needle) == 1:
        text = text.replace(deferred_tex_needle, "\t\t\tVitanum_BindTex0Cached(item->textureId);")
    text += '\n#include "vita_g3_metadata.inc"\n#include "vita_g3_edges.inc"\n#include "vita_g3_ids.inc"\n#include "vita_g3_layers.inc"\n#include "vita_g3_resolve.inc"\n#include "vita_g3_sampling.inc"\n#include "vita_g3_trace.inc"\n'
    marker='\tmemcpy(&s_G3DrawVerts[s_G3DrawCurVertIdx], vtx, sizeof(G3SIM_Vertex_t));'
    if text.count(marker)!=1:raise ValueError('Review the bounded vertex arena')
    text=text.replace(marker,'''    // Flush only at a triangle boundary, before the fixed arena can fill.
    if (s_G3DrawCurVertIdx % 3 == 0 && s_G3DrawCurVertIdx + 3 >= G3_DRAW_MAX_VERTS) {
        G3SIM_FlushArray();
    }
    Vitanum_AppendG3Metadata(s_G3DrawCurVertIdx);
'''+marker)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.is_file() or args.output.read_text() != text:
        args.output.write_text(text)


if __name__ == "__main__":
    main()
