/* One opt-in frame of actual G3 draw inputs. Files stay in local player data. */
#include <cstdio>
#include <SDL2/SDL.h>
#include <unordered_map>
#include "g3_trace_api.h"

static FILE *sG3TraceMeta, *sG3TraceVertices, *sG3TracePolygons;
static FILE *sG3TraceMetadataVertices;
static unsigned sG3TraceFrame, sG3TraceDraws, sG3TracePolygonCount;
static size_t sG3TraceOffset;
static bool sG3TraceActive;
static bool sG3TraceFull, sG3TraceDisplayPending;
static bool sG3TraceSequence;
static bool sG3TraceColorCaptured;
static char sG3TracePrefix[48];
extern "C" int Vitanum_DevReplayTick(void);
static std::unordered_map<unsigned, bool> sG3TraceTextures;

static FILE *OpenG3Trace(const char *name, const char *mode) {
    char path[128];
    snprintf(path,sizeof(path),"%s%s",sG3TracePrefix,name);
    return fopen(path,mode);
}

extern "C" void Vitanum_G3TraceBeginFrame(unsigned frame)
{
    static const bool enabled = []() {
        FILE *f = fopen("g3-trace.enabled", "rb");
        if (!f) return false;
        fclose(f);
        return true;
    }();
    if (!enabled) return;
    int tick = Vitanum_DevReplayTick();
    sG3TraceSequence = tick >= 348 && tick <= 456;
    sG3TracePrefix[0] = 0;
    if (sG3TraceSequence) {
        snprintf(sG3TracePrefix,sizeof(sG3TracePrefix),"movement-%04d-",tick);
        sG3TraceFull = false;
    } else {
        FILE *request = fopen("g3-trace.request", "rb");
        if (!request) return;
        sG3TraceFull = fgetc(request) == 'F';
        fclose(request);
    }
    sG3TraceMeta = OpenG3Trace("g3-trace.jsonl", "w");
    sG3TraceVertices = OpenG3Trace("g3-vertices.bin", "wb");
    sG3TracePolygons = OpenG3Trace("g3-polygons.jsonl", "w");
    sG3TraceMetadataVertices=Vitanum_G3MetadataEnabled()?OpenG3Trace("g3-metadata-vertices.bin","wb"):nullptr;
    sG3TraceActive = sG3TraceMeta && sG3TraceVertices && sG3TracePolygons;
    if (!sG3TraceActive) {
        if (sG3TraceMeta) fclose(sG3TraceMeta);
        if (sG3TraceVertices) fclose(sG3TraceVertices);
        if (sG3TracePolygons) fclose(sG3TracePolygons);
        if (sG3TraceMetadataVertices) fclose(sG3TraceMetadataVertices);
        return;
    }
    sG3TraceFrame = frame;
    sG3TraceColorCaptured=false;
    sG3TraceDraws = 0;
    sG3TracePolygonCount = 0;
    sG3TraceOffset = 0;
    sG3TraceTextures.clear();
    FILE *state=OpenG3Trace("g3-state.json","w");
    if(state) {
        const unsigned palette[]={s_reg_G3X_EDGE_COLOR_0_L,s_reg_G3X_EDGE_COLOR_0_H,
            s_reg_G3X_EDGE_COLOR_1_L,s_reg_G3X_EDGE_COLOR_1_H,
            s_reg_G3X_EDGE_COLOR_2_L,s_reg_G3X_EDGE_COLOR_2_H,
            s_reg_G3X_EDGE_COLOR_3_L,s_reg_G3X_EDGE_COLOR_3_H};
        fprintf(state,"{\"frame\":%u,\"disp3DCnt\":%u,\"clearColor\":%u,\"clearDepth\":%u,\"edgePalette\":[",
            frame,(unsigned)s_reg_G3X_DISP3DCNT,(unsigned)s_reg_G3X_CLEAR_COLOR,(unsigned)s_reg_G3X_CLEAR_DEPTH);
        for(unsigned i=0;i<8;++i)fprintf(state,"%s%u",i?",":"",palette[i]);
        fputs("]}\n",state);fclose(state);
    }
}

static void TraceG3MetadataVertices(const G3SIM_Vertex_t *vertices,u32 count) {
    if(sG3TraceActive && sG3TraceMetadataVertices)
        fwrite(vertices,sizeof(*vertices),count,sG3TraceMetadataVertices);
}

/* This observes accepted polygons, without modifying their inputs or output.
 * Clip positions remain exact fx32 integers. UV/color are already floats in
 * the portable engine; record them as such rather than imply DS precision.
 * Submission order can differ from the deferred draw order. */
extern "C" void Vitanum_G3TracePolygon(const G3SIM_FxVtx_t *clip, unsigned count,
    const G3SIM_Vertex_t *host, unsigned hostCount, unsigned viewport,unsigned polygonAttr,
    unsigned submittedCount,unsigned rasterized)
{
    if (!sG3TraceActive) return;
    fprintf(sG3TracePolygons,
        "{\"frame\":%u,\"polygon\":%u,\"viewport\":%u,\"textureOffset\":%u,\"size\":[%u,%u],\"format\":%u,\"useWBuffer\":%u,\"disp3DCnt\":%u,\"polygonAttr\":%u,\"submittedVertices\":%u,\"scanlines\":%u,\"clip\":[",
        sG3TraceFrame,sG3TracePolygonCount++,viewport,
        (unsigned)s_texImageParam.textureOffset,(unsigned)s_texImageParam.textureSSize,
        (unsigned)s_texImageParam.textureTSize,(unsigned)s_texImageParam.textureFormat,
        (unsigned)s_SIM_useWBuffer,(unsigned)s_reg_G3X_DISP3DCNT,polygonAttr,submittedCount,rasterized);
    for (unsigned i=0;i<count;++i) {
        const auto &v=clip[i];
        fprintf(sG3TracePolygons,"%s[%ld,%ld,%ld,%ld,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g]",
            i ? "," : "",(long)v.x,(long)v.y,(long)v.z,(long)v.w,
            v.s,v.t,v.r,v.g,v.b,v.a);
    }
    fputs("],\"host\":[",sG3TracePolygons);
    for (unsigned i=0;i<hostCount;++i) {
        const auto &v=host[i];
        fprintf(sG3TracePolygons,"%s[%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g]",
            i ? "," : "",v.x,v.y,v.z,v.w,v.s,v.t,v.r,v.g,v.b,v.a);
    }
    fputs("]}\n",sG3TracePolygons);
}

static void TraceFloats(const char *name, const float *values, unsigned count)
{
    fprintf(sG3TraceMeta, ",\"%s\":[", name);
    for (unsigned i = 0; i < count; ++i) fprintf(sG3TraceMeta, "%s%.9g", i ? "," : "", values[i]);
    fputc(']', sG3TraceMeta);
}

static void TraceG3Draw(const G3SIM_Vertex_t *vertices, u32 count,
    const G3SIM_PolygonAttr_t &attr, const G3SIM_TexImageParam_t &tex, u8 wbuffer, bool translucent)
{
    if (!sG3TraceActive) return;
    GLint texture = 0, viewport[4], depthFunc = 0, cullFace = 0, frontFace = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
    glGetIntegerv(GL_CULL_FACE_MODE, &cullFace);
    glGetIntegerv(GL_FRONT_FACE, &frontFace);
    unsigned width = tex.textureSSize, height = tex.textureTSize;
    unsigned useTexture = tex.textureFormat != GX_TEXFMT_NONE;
    unsigned useFog = getbit(s_reg_G3X_DISP3DCNT, 7) && attr.fogEnable;
    if (useTexture && !sG3TraceTextures.count(texture)) {
        const void *pixels = vglGetTexDataPointer(GL_TEXTURE_2D);
        char path[64];
        snprintf(path, sizeof(path), "g3-texture-%u.rgba", (unsigned)texture);
        FILE *file = pixels ? OpenG3Trace(path, "wb") : nullptr;
        if (file) { fwrite(pixels, 1, width * height * 4, file); fclose(file); }
        sG3TraceTextures[texture] = true;
    }
    fprintf(sG3TraceMeta, "{\"frame\":%u,\"draw\":%u,\"offset\":%u,\"count\":%u,\"stride\":%u,\"texture\":%u,\"size\":[%u,%u],\"format\":%u,\"useTexture\":%u,\"polygonMode\":%u,\"useWBuffer\":%u,\"useFog\":%u,\"viewport\":[%d,%d,%d,%d],\"depthFunc\":%d,\"depthMask\":%u,\"cullEnabled\":%u,\"cullFace\":%d,\"frontFace\":%d,\"repeat\":[%u,%u],\"flip\":[%u,%u]",
        sG3TraceFrame, sG3TraceDraws, (unsigned)sG3TraceOffset, (unsigned)count, (unsigned)sizeof(*vertices),
        (unsigned)texture, width, height, (unsigned)tex.textureFormat, useTexture,
        (unsigned)attr.polygonMode, (unsigned)wbuffer, useFog,
        viewport[0], viewport[1], viewport[2], viewport[3], depthFunc,
        (unsigned)(!translucent || attr.translucentDepth), (unsigned)glIsEnabled(GL_CULL_FACE), cullFace, frontFace,
        (unsigned)tex.repeatS, (unsigned)tex.repeatT, (unsigned)tex.flipS, (unsigned)tex.flipT);
    fprintf(sG3TraceMeta,",\"dsSampleGrid\":%u,\"dsTextureSize\":[%u,%u],\"textureOffset\":%u",
        Vitanum_DSScanlinesEnabled()?1u:0u,width?width:1,height?height:1,(unsigned)tex.textureOffset);
    fprintf(sG3TraceMeta,",\"translucentDepth\":%u",(unsigned)attr.translucentDepth);
    if (useFog) {
        float color[4], boundary[32], density[32];
        for (unsigned i = 0; i < 3; ++i) color[i] = ((s_reg_G3X_FOG_COLOR >> (i * 5)) & 31) / 32.0f;
        color[3] = ((s_reg_G3X_FOG_COLOR >> 16) & 31) / 32.0f;
        unsigned step = 0x400 >> ((s_reg_G3X_DISP3DCNT >> 8) & 15);
        const u8 *table = (const u8 *)&s_reg_G3X_FOG_TABLE_0;
        for (unsigned i = 0; i < 32; ++i) {
            boundary[i] = ((float)(s_reg_G3X_FOG_OFFSET + step * (i + 1)) / 32767.0f) * 2.0f - 1.0f;
            if (CameraDistance_AdjustFogDepth) boundary[i] = CameraDistance_AdjustFogDepth(boundary[i]);
            density[i] = table[i] / 127.0f;
        }
        TraceFloats("fogColor", color, 4);
        TraceFloats("fogDepthBoundary", boundary, 32);
        TraceFloats("fogDensity", density, 32);
    }
    fputs("}\n", sG3TraceMeta);
    size_t bytes = count * sizeof(*vertices);
    fwrite(vertices, 1, bytes, sG3TraceVertices);
    sG3TraceOffset += bytes;
    ++sG3TraceDraws;
}

static void CaptureG3TraceColor()
{
    if(!sG3TraceActive || !sG3TraceDraws || sG3TraceColorCaptured)return;
    glFinish();
    std::vector<unsigned char> pixels(256*384*4);
    // Once another FBO executes, Vita3K's host mirror can be a frame old.
    // Read this surface while it is still the currently executing target.
    glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    SDL_Delay(2);glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    FILE *file=OpenG3Trace("g3-native.rgba","wb");
    if(file){fwrite(pixels.data(),1,pixels.size(),file);fclose(file);sG3TraceColorCaptured=true;}
}

static void CaptureG3TraceMetadata() {
    if(sG3TraceActive && sG3TraceDraws && !G3EdgesEnabled())CaptureG3Metadata(sG3TracePrefix);
}

extern "C" void Vitanum_G3TraceCaptureDisplay(unsigned frame)
{
    static const bool displayOnly=[](){FILE *f=fopen("g3-display-sequence.enabled","rb");if(f)fclose(f);return f!=nullptr;}();
    char prefix[48];
    const int inputTick=Vitanum_DevReplayTick();
    // Geometry tracing is armed at the end of the previous refresh, before
    // the next PreRender polls/advances input. Use that same boundary here.
    const int sourceTick=inputTick-1;
    if(displayOnly) {
        if(sourceTick<348 || sourceTick>456)return;
        snprintf(prefix,sizeof(prefix),"movement-%04d-",sourceTick);
    } else {
        if(!sG3TraceSequence || !sG3TraceColorCaptured || !sG3TraceDraws)return;
        snprintf(prefix,sizeof(prefix),"%s",sG3TracePrefix);
    }
    std::vector<unsigned char> pixels(960*544*4);
    glFinish();glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    SDL_Delay(2);glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    char path[128];snprintf(path,sizeof(path),"%sg3-display.rgba",prefix);
    FILE *file=fopen(path,"wb");
    if(file){fwrite(pixels.data(),1,pixels.size(),file);fclose(file);}
    snprintf(path,sizeof(path),"%sg3-display.json",prefix);file=fopen(path,"w");
    if(file){fprintf(file,"{\"renderFrame\":%u,\"inputTick\":%d,\"sourceTick\":%d,\"displayOnly\":%s}\n",
        frame,inputTick,sourceTick,displayOnly?"true":"false");fclose(file);}
}

extern "C" void Vitanum_G3TraceEndFrame(void)
{
    if (!sG3TraceActive) return;
    fclose(sG3TraceMeta);
    fclose(sG3TraceVertices);
    fclose(sG3TracePolygons);
    if(sG3TraceMetadataVertices){fclose(sG3TraceMetadataVertices);sG3TraceMetadataVertices=nullptr;}
    sG3TraceActive = false;
    if (!sG3TraceDraws) return; // A fixed-30Hz tick may contain no 3D draw: retry.
    if(!sG3TraceColorCaptured){fprintf(stderr,"[g3 trace] missing current-scene color readback\n");return;}
    CaptureG3Edges(sG3TracePrefix);
    CaptureG3Layers(sG3TracePrefix);
    CaptureG3Resolve(sG3TracePrefix);
    sG3TraceDisplayPending = sG3TraceFull;
    if (!sG3TraceFull && !sG3TraceSequence) rename("g3-trace.request", "g3-trace.captured");
    fprintf(stderr, "[g3 trace] frame %u, %u draws, %u textures captured\n",
        sG3TraceFrame, sG3TraceDraws, (unsigned)sG3TraceTextures.size());
}

extern "C" bool Vitanum_G3TraceNeedsDisplay(void) { return sG3TraceDisplayPending; }
extern "C" void Vitanum_G3TraceCompleteDisplay(void)
{
    sG3TraceDisplayPending = false;
    rename("g3-trace.request", "g3-trace.captured");
}
