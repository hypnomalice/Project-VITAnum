/* Opt-in auxiliary opaque-ID/possible-edge/fog map. It is not composited into
 * the game yet. Texture handles are consumed before the cache can trim them. */
#include <SDL2/SDL.h>
struct G3MetadataDraw {
    std::size_t first;
    u32 count;
    G3SIM_PolygonAttr_t attr;
    G3SIM_TexImageParam_t tex;
    GLuint texture;
    u8 wbuffer;
    GLint viewport[4],frontFace;
};
static std::vector<G3SIM_Vertex_t> sG3MetadataVertices;
static std::vector<G3MetadataDraw> sG3MetadataDraws;
static GLuint sG3MetadataFramebuffer,sG3MetadataTexture;
static bool sG3MetadataNeedsClear=true;
static unsigned sG3MetadataClearColor,sG3MetadataClearDepth=0x7fff;
static unsigned sG3MetadataLastDraws,sG3MetadataLastVertices,sG3MetadataPartialDraws;
static bool G3LayersEnabled();
static void ClearG3Layers();
static void QueueG3LayerDraw(const G3MetadataDraw &,const G3SIM_Vertex_t *);
static void RenderG3Layers();

extern "C" bool Vitanum_G3MetadataEnabled(void) {
    static const bool enabled=[]() {
        FILE *flag=fopen("g3-metadata.enabled","rb");
        if(flag)fclose(flag);
        bool active=flag && Vitanum_DSScanlinesEnabled();
        fprintf(stderr,"[g3 metadata] %s\n",active?"auxiliary visibility map":"OFF (requires scanlines)");
        return active;
    }();
    return enabled;
}
extern "C" void Vitanum_G3SetVertexMetadata(const G3SIM_Vertex_t *vertex) {
    sG3MetadataStream.set(*vertex);
}
extern "C" void Vitanum_G3MetadataClear(void) {
    if(!Vitanum_G3MetadataEnabled())return;
    sG3MetadataNeedsClear=true;
    sG3MetadataClearColor=s_reg_G3X_CLEAR_COLOR;
    sG3MetadataClearDepth=s_reg_G3X_CLEAR_DEPTH;
    ClearG3Layers();
}
static void QueueG3Metadata(const G3SIM_Vertex_t *vertices,const G3SIM_Vertex_t *color,u32 count,
    const G3SIM_PolygonAttr_t &attr,const G3SIM_TexImageParam_t &tex,u8 wbuffer) {
    if(!vertices && count)Vitanum_Fatal("Missing parallel G3 metadata");
    G3MetadataDraw draw{};
    draw.first=sG3MetadataVertices.size();draw.count=count;draw.attr=attr;draw.tex=tex;draw.wbuffer=wbuffer;
    glGetIntegerv(GL_VIEWPORT,draw.viewport);glGetIntegerv(GL_FRONT_FACE,&draw.frontFace);
    GLint texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    draw.texture=tex.textureFormat?texture:0;
    QueueG3LayerDraw(draw,color);
    sG3MetadataVertices.insert(sG3MetadataVertices.end(),vertices,vertices+count);
    sG3MetadataDraws.push_back(draw);
}
static void InitializeG3Metadata() {
    if(sG3MetadataFramebuffer)return;
    glGenTextures(1,&sG3MetadataTexture);glBindTexture(GL_TEXTURE_2D,sG3MetadataTexture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,384,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&sG3MetadataFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER,sG3MetadataFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sG3MetadataTexture,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        Vitanum_Fatal("G3 metadata framebuffer incomplete");
    vglSetFramebufferStoreLoadMode(sG3MetadataFramebuffer,GL_TRUE,GL_TRUE);
}
static void RenderG3Metadata() {
    if(!Vitanum_G3MetadataEnabled() || sG3MetadataDraws.empty())return;
    GLint savedFramebuffer,savedRenderbuffer,savedViewport[4],savedProgram,savedActive,savedTexture;
    GLint savedDepthFunc,savedDepthMask,savedCullFace,savedFrontFace,savedColorMask[4];
    GLfloat savedClear[4],savedClearDepth;
    GLuint savedG3Program=g3shaderProgramID;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING,&savedFramebuffer);
    glGetIntegerv(GL_RENDERBUFFER_BINDING,&savedRenderbuffer);
    glGetIntegerv(GL_VIEWPORT,savedViewport);glGetIntegerv(GL_CURRENT_PROGRAM,&savedProgram);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&savedActive);glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&savedTexture);
    glGetIntegerv(GL_DEPTH_FUNC,&savedDepthFunc);glGetIntegerv(GL_DEPTH_WRITEMASK,&savedDepthMask);
    glGetIntegerv(GL_CULL_FACE_MODE,&savedCullFace);glGetIntegerv(GL_FRONT_FACE,&savedFrontFace);
    glGetIntegerv(GL_COLOR_WRITEMASK,savedColorMask);
    glGetFloatv(GL_COLOR_CLEAR_VALUE,savedClear);glGetFloatv(GL_DEPTH_CLEAR_VALUE,&savedClearDepth);
    bool blend=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE);
    bool scissor=glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    InitializeG3Metadata();glBindFramebuffer(GL_FRAMEBUFFER,sG3MetadataFramebuffer);
    glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    if(sG3MetadataNeedsClear) {
        glClearColor(((sG3MetadataClearColor>>24)&63)/255.0f,0,
            (sG3MetadataClearColor&0x8000)?1.0f:0.0f,0);
        unsigned z=((sG3MetadataClearDepth&0x7fff)<<9)|0x1ff;
        glClearDepthf(z/16777215.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        sG3MetadataNeedsClear=false;
    }
    sG3MetadataLastDraws=sG3MetadataDraws.size();
    sG3MetadataLastVertices=sG3MetadataVertices.size();sG3MetadataPartialDraws=0;
    for(const auto &draw:sG3MetadataDraws) {
        Vitanum_SelectG3DepthMode(draw.wbuffer);
        glViewport(draw.viewport[0],draw.viewport[1],draw.viewport[2],draw.viewport[3]);
        glDepthFunc(draw.attr.depthTest?GL_LEQUAL:GL_LESS);glDepthMask(GL_TRUE);
        glFrontFace(draw.frontFace);
        if(draw.attr.cullMode==GX_CULL_NONE)glDisable(GL_CULL_FACE);
        else {
            glEnable(GL_CULL_FACE);
            glCullFace(draw.attr.cullMode==GX_CULL_ALL?GL_FRONT_AND_BACK:
                draw.attr.cullMode==GX_CULL_FRONT?GL_BACK:GL_FRONT);
        }
        glBindTexture(GL_TEXTURE_2D,draw.texture);
        if(draw.texture) {
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,!draw.tex.repeatS?GL_CLAMP_TO_EDGE:
                draw.tex.flipS?GL_MIRRORED_REPEAT:GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,!draw.tex.repeatT?GL_CLAMP_TO_EDGE:
                draw.tex.flipT?GL_MIRRORED_REPEAT:GL_REPEAT);
        }
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"useTexture"),draw.texture?1:0);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"polygonMode"),draw.attr.polygonMode);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"useFog"),0);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"useWBuffer"),draw.wbuffer);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsSampleGrid"),1);
        glUniform2f(glGetUniformLocation(g3shaderProgramID,"dsTextureSize"),
            draw.tex.textureSSize?draw.tex.textureSSize:1,draw.tex.textureTSize?draw.tex.textureTSize:1);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsMetadataPass"),1);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsOpacityClass"),0);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        DrawVertices(sG3MetadataVertices.data()+draw.first,draw.count);
        if(draw.attr.translucentDepth) {
            // Disjoint partial-alpha pixels can update depth without changing
            // the underlying opaque ID/edge/fog metadata.
            glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsMetadataPass"),2);
            glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
            DrawVertices(sG3MetadataVertices.data()+draw.first,draw.count);
            ++sG3MetadataPartialDraws;
        }
    }
    CaptureG3TraceMetadata(); // Before another target executes.
    RenderG3Edges();
    RenderG3Layers();
    for(unsigned mode=0;mode<2;++mode) {
        Vitanum_SelectG3DepthMode(mode);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsMetadataPass"),0);
    }
    g3shaderProgramID=savedG3Program;glUseProgram(savedProgram);
    glBindFramebuffer(GL_FRAMEBUFFER,savedFramebuffer);glBindRenderbuffer(GL_RENDERBUFFER,savedRenderbuffer);
    glViewport(savedViewport[0],savedViewport[1],savedViewport[2],savedViewport[3]);
    glDepthFunc(savedDepthFunc);glDepthMask(savedDepthMask);
    glCullFace(savedCullFace);glFrontFace(savedFrontFace);
    glColorMask(savedColorMask[0],savedColorMask[1],savedColorMask[2],savedColorMask[3]);
    glClearColor(savedClear[0],savedClear[1],savedClear[2],savedClear[3]);glClearDepthf(savedClearDepth);
    (blend?glEnable:glDisable)(GL_BLEND);(depth?glEnable:glDisable)(GL_DEPTH_TEST);
    (cull?glEnable:glDisable)(GL_CULL_FACE);(scissor?glEnable:glDisable)(GL_SCISSOR_TEST);
    glBindTexture(GL_TEXTURE_2D,savedTexture);glActiveTexture(savedActive);
    sG3MetadataVertices.clear();sG3MetadataDraws.clear();
}
static void WriteG3MetadataState(const char *prefix) {
    char path[128];snprintf(path,sizeof(path),"%sg3-metadata.json",prefix);FILE *file=fopen(path,"w");
    if(file) {
        fprintf(file,"{\"draws\":%u,\"vertices\":%u,\"partialDepthDraws\":%u,\"clearColor\":%u,\"clearDepth\":%u,\"glError\":%u}\n",
            sG3MetadataLastDraws,sG3MetadataLastVertices,sG3MetadataPartialDraws,
            sG3MetadataClearColor,sG3MetadataClearDepth,(unsigned)glGetError());
        fclose(file);
    }
}
static void CaptureG3Metadata(const char *prefix) {
    if(!Vitanum_G3MetadataEnabled() || !sG3MetadataFramebuffer)return;
    GLint saved;glGetIntegerv(GL_FRAMEBUFFER_BINDING,&saved);
    glBindFramebuffer(GL_FRAMEBUFFER,sG3MetadataFramebuffer);
    std::vector<unsigned char> pixels(256*384*4);
    // Standard readback accepts ordinary CPU storage. Read while this is the
    // executing target; the edge path instead copies it after evaluation.
    glFinish();glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    SDL_Delay(2);glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    char path[128];snprintf(path,sizeof(path),"%sg3-metadata.rgba",prefix);
    FILE *file=fopen(path,"wb");
    if(file){fwrite(pixels.data(),1,pixels.size(),file);fclose(file);}
    WriteG3MetadataState(prefix);glBindFramebuffer(GL_FRAMEBUFFER,saved);
}
