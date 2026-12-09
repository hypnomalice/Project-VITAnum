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
};
static VitanumFrameTexSlot sVitanumFrameTexCache[128];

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
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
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
    glUseProgram(g3shaderProgramID);
    // Capture the actual submitted geometry, including the coverage tolerance.
    static GLuint sLastTraceProg = 0;
    static GLint sSampleGridLoc = -1, sTexSizeLoc = -1, sMetaPassLoc = -1;
    if (sLastTraceProg != g3shaderProgramID) {
        sLastTraceProg = g3shaderProgramID;
        sSampleGridLoc = glGetUniformLocation(g3shaderProgramID, "dsSampleGrid");
        sTexSizeLoc = glGetUniformLocation(g3shaderProgramID, "dsTextureSize");
        sMetaPassLoc = glGetUniformLocation(g3shaderProgramID, "dsMetadataPass");
    }
    if (sSampleGridLoc >= 0) glUniform1i(sSampleGridLoc, (Vitanum_DSScanlinesEnabled() || sampleGridOptIn)?1:0);
    if (sTexSizeLoc >= 0) glUniform2f(sTexSizeLoc,
        tex.textureSSize?tex.textureSSize:1,tex.textureTSize?tex.textureTSize:1);
    TraceG3Draw(vertices, count, attr, tex, wbuffer, translucent);
    if (sMetaPassLoc >= 0) glUniform1i(sMetaPassLoc, 0);
    if(Vitanum_G3MetadataEnabled())QueueG3Metadata(metadata,vertices,count,attr,tex,wbuffer);
    if(Vitanum_G3MetadataEnabled())TraceG3MetadataVertices(metadata,count);
    const bool applyTreeBias = !translucent && !attr.depthTest;
    if (applyTreeBias) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(0.0f, (GLfloat)(sVitanumDrawBias++));
    } else {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    DrawG3WithPolygonIDs(vertices,count,attr,tex,wbuffer,translucent);
    if (applyTreeBias) {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
}
''' + text[end:]
    needle = "\tGLuint textureId = 0;"
    if text.count(needle) != 1:
        raise ValueError("Review the immediate G3 program selection boundary")
    text = text.replace(needle, "    Vitanum_SelectG3DepthMode(s_SIM_useWBuffer);\n" + needle)
    tex_start = "\tif( s_texImageParam.textureFormat != GX_TEXFMT_NONE )\n\t{"
    if text.count(tex_start) != 1:
        raise ValueError("Review the G3 texture lookup boundary")
    text = text.replace(tex_start, tex_start + """
        const u64 vitanumTexT0 = VitanumG3ProfEnabled() ? SDL_GetPerformanceCounter() : 0;
        const u32 vitanumTexIdx = ((s_texImageParam.textureOffset >> 3) ^ (s_texPlttBase >> 3) ^ ((u32)s_texImageParam.textureFormat << 5)) & 127u;
        VitanumFrameTexSlot &vitanumTexSlot = sVitanumFrameTexCache[vitanumTexIdx];
        if (vitanumTexSlot.frame == sTextureCacheFrame + 1
            && vitanumTexSlot.texOff == s_texImageParam.textureOffset
            && vitanumTexSlot.plttBase == s_texPlttBase
            && vitanumTexSlot.fmt == (u32)s_texImageParam.textureFormat
            && vitanumTexSlot.sSize == s_texImageParam.textureSSize
            && vitanumTexSlot.tSize == s_texImageParam.textureTSize
            && vitanumTexSlot.color0 == (u32)s_texImageParam.color0
            && vitanumTexSlot.vramTex == (u32)s_SIM_GXVRamTex
            && vitanumTexSlot.vramPltt == (u32)s_SIM_GXVRamTexPltt) {
            textureId = vitanumTexSlot.id;
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textureId);
        } else {""")
    comp_vec = "        std::vector<u16> compressedDescriptors;"
    if text.count(comp_vec) != 1:
        raise ValueError("Review COMP4x4 descriptor vector")
    text = text.replace(comp_vec, "        static std::vector<u16> compressedDescriptors;")
    tex_wrap = "        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,"
    if text.count(tex_wrap) != 1:
        raise ValueError("Review the G3 texture wrap boundary")
    text = text.replace(tex_wrap, """        vitanumTexSlot.frame = sTextureCacheFrame + 1;
        vitanumTexSlot.texOff = s_texImageParam.textureOffset;
        vitanumTexSlot.plttBase = s_texPlttBase;
        vitanumTexSlot.fmt = (u32)s_texImageParam.textureFormat;
        vitanumTexSlot.sSize = s_texImageParam.textureSSize;
        vitanumTexSlot.tSize = s_texImageParam.textureTSize;
        vitanumTexSlot.color0 = (u32)s_texImageParam.color0;
        vitanumTexSlot.vramTex = (u32)s_SIM_GXVRamTex;
        vitanumTexSlot.vramPltt = (u32)s_SIM_GXVRamTexPltt;
        vitanumTexSlot.id = textureId;
        }
        if (vitanumTexT0) sG3ProfTexTicks += SDL_GetPerformanceCounter() - vitanumTexT0;
""" + tex_wrap)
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
