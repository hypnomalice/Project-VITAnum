/* Auxiliary opaque geometry layers for the unfinished DS AA resolve. These
 * colors are not displayed. Original programs and game color are untouched. */
#include <unordered_set>
namespace SIM {
extern const char *G3OpaqueLayerVertexShader;
extern const char *G3OpaqueLayerFragmentShader,*G3OpaqueLayerZFragmentShader;
extern const char *G3OpaqueLayerMaskFragmentShader;
}
struct G3LayerDraw {
    G3MetadataDraw source;
    bool fog;
    float fogColor[4],fogBoundary[32],fogDensity[32];
};
static std::vector<G3SIM_Vertex_t> sG3LayerVertices;
static std::vector<G3LayerDraw> sG3LayerDraws;
static std::unordered_set<GLuint> sG3LayerTextures;
static GLuint sG3LayerProgram[2],sG3LayerMaskProgram,sG3LayerStencil[2],sG3LayerFramebuffer[2],sG3LayerTexture[2],sG3LayerDepth[2];
static bool sG3LayerDirty,sG3LayerValid;
static unsigned sG3LayerGeneration,sG3LayerPasses;
static void RenderG3Resolve();

static bool G3LayersEnabled() {
    static const bool enabled=[](){
        FILE *flag=fopen("g3-opaque-layers.enabled","rb");if(flag)fclose(flag);
        const bool active=flag && Vitanum_G3MetadataEnabled();
        fprintf(stderr,"[g3 layers] %s\n",active?"auxiliary opaque front/lower geometry":"OFF (requires metadata)");
        return active;
    }();
    return enabled;
}
static bool G3LayersPinsTexture(GLuint texture) {
    return G3LayersEnabled() && sG3LayerTextures.count(texture)!=0;
}
static void ClearG3Layers() {
    if(!G3LayersEnabled())return;
    sG3LayerVertices.clear();sG3LayerDraws.clear();sG3LayerTextures.clear();
    sG3LayerDirty=sG3LayerValid=false;++sG3LayerGeneration;
}
static void QueueG3LayerDraw(const G3MetadataDraw &source,const G3SIM_Vertex_t *vertices) {
    if(!G3LayersEnabled() || !source.count)return;
    if(!vertices)Vitanum_Fatal("Missing opaque-layer color vertices");
    G3LayerDraw draw{};draw.source=source;draw.source.first=sG3LayerVertices.size();
    draw.fog=getbit(s_reg_G3X_DISP3DCNT,7) && source.attr.fogEnable;
    if(draw.fog) {
        for(unsigned channel=0;channel<4;++channel)
            draw.fogColor[channel]=((s_reg_G3X_FOG_COLOR>>(channel==3?16:channel*5))&31)/32.0f;
        unsigned step=0x400>>((s_reg_G3X_DISP3DCNT>>8)&15);
        const u8 *table=(const u8 *)&s_reg_G3X_FOG_TABLE_0;
        for(unsigned i=0;i<32;++i) {
            draw.fogBoundary[i]=((float)(s_reg_G3X_FOG_OFFSET+step*(i+1))/32767.0f)*2-1;
            if(CameraDistance_AdjustFogDepth)draw.fogBoundary[i]=CameraDistance_AdjustFogDepth(draw.fogBoundary[i]);
            draw.fogDensity[i]=table[i]/127.0f;
        }
    }
    sG3LayerVertices.insert(sG3LayerVertices.end(),vertices,vertices+source.count);
    sG3LayerDraws.push_back(draw);
    if(source.texture)sG3LayerTextures.insert(source.texture);
    sG3LayerDirty=true;
}
static void InitializeG3Layers() {
    if(sG3LayerProgram[0])return;
    sG3LayerProgram[0]=Vitanum_CompileGeometryProgram(SIM::G3OpaqueLayerVertexShader,SIM::G3OpaqueLayerZFragmentShader);
    sG3LayerProgram[1]=Vitanum_CompileGeometryProgram(SIM::G3OpaqueLayerVertexShader,SIM::G3OpaqueLayerFragmentShader);
    sG3LayerMaskProgram=Vitanum_CompileGeometryProgram(SIM::G3OpaqueLayerVertexShader,SIM::G3OpaqueLayerMaskFragmentShader);
    if(!sG3LayerProgram[0] || !sG3LayerProgram[1] || !sG3LayerMaskProgram)Vitanum_Fatal("Opaque geometry layer shaders failed");
    for(unsigned layer=0;layer<2;++layer) {
        MakeG3PostTarget(&sG3LayerFramebuffer[layer],&sG3LayerTexture[layer]);
        glGenRenderbuffers(1,&sG3LayerStencil[layer]);glBindRenderbuffer(GL_RENDERBUFFER,sG3LayerStencil[layer]);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_STENCIL_INDEX8,256,384);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,sG3LayerStencil[layer]);
        vglSetFramebufferStoreLoadMode(sG3LayerFramebuffer[layer],GL_TRUE,GL_TRUE);
        glActiveTexture(GL_TEXTURE1);glGenTextures(1,&sG3LayerDepth[layer]);
        glBindTexture(GL_TEXTURE_2D,sG3LayerDepth[layer]);
        // Independent allocation: the depth alias never owns the FBO surface.
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    }
}
static void AliasG3LayerDepth(unsigned layer) {
    glBindFramebuffer(GL_FRAMEBUFFER,sG3LayerFramebuffer[layer]);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,sG3LayerDepth[layer]);
    vglTexImageDepthBuffer(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static void RenderG3Layers() {
    if(!G3LayersEnabled() || !sG3LayerDirty)return;
    G3PostState saved;
    GLint depthFunc,cullFace,frontFace,renderbuffer;GLfloat clear[4],clearDepth;
    GLint stencilFunc,stencilRef,stencilRead,stencilWrite,stencilFail,stencilDepthFail,stencilPass,stencilClear;
    const bool stencil=glIsEnabled(GL_STENCIL_TEST);
    glGetIntegerv(GL_STENCIL_FUNC,&stencilFunc);glGetIntegerv(GL_STENCIL_REF,&stencilRef);
    glGetIntegerv(GL_STENCIL_VALUE_MASK,&stencilRead);glGetIntegerv(GL_STENCIL_WRITEMASK,&stencilWrite);
    glGetIntegerv(GL_STENCIL_FAIL,&stencilFail);glGetIntegerv(GL_STENCIL_PASS_DEPTH_FAIL,&stencilDepthFail);
    glGetIntegerv(GL_STENCIL_PASS_DEPTH_PASS,&stencilPass);glGetIntegerv(GL_STENCIL_CLEAR_VALUE,&stencilClear);
    glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);
    glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);glGetIntegerv(GL_CULL_FACE_MODE,&cullFace);
    glGetIntegerv(GL_FRONT_FACE,&frontFace);glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    glGetFloatv(GL_DEPTH_CLEAR_VALUE,&clearDepth);
    InitializeG3Layers();
    float rear[4];
    for(unsigned channel=0;channel<3;++channel) {
        unsigned value=(sG3MetadataClearColor>>(channel*5))&31;
        rear[channel]=(value?value*2+1:0)/63.0f;
    }
    rear[3]=((sG3MetadataClearColor>>16)&31)/31.0f;
    const unsigned rearDepth=((sG3MetadataClearDepth&0x7fff)<<9)|0x1ff;
    for(unsigned layer=0;layer<2;++layer) {
        glBindFramebuffer(GL_FRAMEBUFFER,sG3LayerFramebuffer[layer]);glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
        glDisable(GL_STENCIL_TEST);glStencilMask(255);glClearStencil(0);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glClearColor(rear[0],rear[1],rear[2],rear[3]);glClearDepthf(rearDepth/16777215.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
        if(layer) {
            glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,sG3LayerDepth[0]);
        }
        for(const auto &record:sG3LayerDraws) {
            const auto &draw=record.source;GLuint program=sG3LayerProgram[draw.wbuffer?1:0];
            glUseProgram(program);glViewport(draw.viewport[0],draw.viewport[1],draw.viewport[2],draw.viewport[3]);
            glDepthFunc(draw.attr.depthTest?GL_LEQUAL:GL_LESS);glFrontFace(draw.frontFace);
            if(draw.attr.cullMode==GX_CULL_NONE)glDisable(GL_CULL_FACE);
            else {
                glEnable(GL_CULL_FACE);
                glCullFace(draw.attr.cullMode==GX_CULL_ALL?GL_FRONT_AND_BACK:
                    draw.attr.cullMode==GX_CULL_FRONT?GL_BACK:GL_FRONT);
            }
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,draw.texture);
            if(draw.texture) {
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,!draw.tex.repeatS?GL_CLAMP_TO_EDGE:
                    draw.tex.flipS?GL_MIRRORED_REPEAT:GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,!draw.tex.repeatT?GL_CLAMP_TO_EDGE:
                    draw.tex.flipT?GL_MIRRORED_REPEAT:GL_REPEAT);
            }
            glUniform1i(glGetUniformLocation(program,"myTexture"),0);
            glUniform1i(glGetUniformLocation(program,"frontOpaqueDepth"),1);
            glUniform1i(glGetUniformLocation(program,"peelBehind"),draw.wbuffer?0:layer);
            glUniform1i(glGetUniformLocation(program,"useTexture"),draw.texture?1:0);
            glUniform1i(glGetUniformLocation(program,"polygonMode"),draw.attr.polygonMode);
            glUniform1i(glGetUniformLocation(program,"useWBuffer"),draw.wbuffer);
            glUniform1i(glGetUniformLocation(program,"useFog"),record.fog?1:0);
            glUniform1i(glGetUniformLocation(program,"dsMetadataPass"),0);
            glUniform1i(glGetUniformLocation(program,"dsOpacityClass"),0);
            glUniform1i(glGetUniformLocation(program,"dsSampleGrid"),1);
            glUniform2f(glGetUniformLocation(program,"dsTextureSize"),
                draw.tex.textureSSize?draw.tex.textureSSize:1,draw.tex.textureTSize?draw.tex.textureTSize:1);
            if(record.fog) {
                float layerFogRange[4];
                Vitanum_UploadFogLutFromArrays(record.fogBoundary, record.fogDensity, layerFogRange);
                sVitanumFogValid = false;
                glUniform4f(glGetUniformLocation(program,"fogColor"),record.fogColor[0],record.fogColor[1],record.fogColor[2],record.fogColor[3]);
                glUniform4f(glGetUniformLocation(program,"fogRange"),layerFogRange[0],layerFogRange[1],layerFogRange[2],layerFogRange[3]);
                glUniform1i(glGetUniformLocation(program,"fogLutTex"),2);
            }
            if(draw.wbuffer) {
                // In the tested native path a DEPTH output can bypass shader
                // rejection. Classify with a no-DEPTH program, then use the
                // hardware stencil test before the depth-replacement draw.
                glStencilMask(255);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
                glEnable(GL_STENCIL_TEST);glStencilFunc(GL_ALWAYS,1,255);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
                glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
                glUseProgram(sG3LayerMaskProgram);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"myTexture"),0);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"frontOpaqueDepth"),1);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"peelBehind"),layer);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"useTexture"),draw.texture?1:0);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"polygonMode"),draw.attr.polygonMode);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"useFog"),0);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"useWBuffer"),1);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"dsOpacityClass"),0);
                glUniform1i(glGetUniformLocation(sG3LayerMaskProgram,"dsSampleGrid"),1);
                glUniform2f(glGetUniformLocation(sG3LayerMaskProgram,"dsTextureSize"),
                    draw.tex.textureSSize?draw.tex.textureSSize:1,draw.tex.textureTSize?draw.tex.textureTSize:1);
                DrawVertices(sG3LayerVertices.data()+draw.first,draw.count);
                glStencilMask(0);glStencilFunc(GL_EQUAL,1,255);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
                glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glUseProgram(program);
            }
            DrawVertices(sG3LayerVertices.data()+draw.first,draw.count);
            glDisable(GL_STENCIL_TEST);
        }
        AliasG3LayerDepth(layer); // Lower pass samples completed front depth through the GPU.
    }
    sG3LayerDirty=false;sG3LayerValid=true;++sG3LayerPasses;
    RenderG3Resolve();
    glDepthFunc(depthFunc);glCullFace(cullFace);glFrontFace(frontFace);
    glBindRenderbuffer(GL_RENDERBUFFER,renderbuffer);
    glStencilFunc(stencilFunc,stencilRef,stencilRead);glStencilMask(stencilWrite);
    glStencilOp(stencilFail,stencilDepthFail,stencilPass);glClearStencil(stencilClear);
    (stencil?glEnable:glDisable)(GL_STENCIL_TEST);
    glClearColor(clear[0],clear[1],clear[2],clear[3]);glClearDepthf(clearDepth);
}
static void CaptureG3Layers(const char *prefix) {
    if(!G3LayersEnabled() || !sG3LayerValid)return;
    G3PostState saved;
    InitializeG3Edges();
    if(!sG3DepthCaptureFramebuffer)MakeG3PostTarget(&sG3DepthCaptureFramebuffer,&sG3DepthCaptureTexture);
    for(unsigned layer=0;layer<2;++layer) {
        // Copy after both layers execute. Reading a non-executing target's
        // host mirror directly can return an older image in Vita3K.
        DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,sG3LastEdgeParameters,2,0,sG3LayerTexture[layer]);
        WriteG3PostPixels(prefix,layer?"g3-lower.rgba":"g3-front.rgba",sG3DepthCaptureFramebuffer);
        DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,sG3LastEdgeParameters,1,sG3LayerDepth[layer]);
        WriteG3PostPixels(prefix,layer?"g3-lower-depth24.rgba":"g3-front-depth24.rgba",sG3DepthCaptureFramebuffer);
    }
    char path[128];snprintf(path,sizeof(path),"%sg3-layers.json",prefix);FILE *file=fopen(path,"w");
    if(file) {
        fprintf(file,"{\"generation\":%u,\"passes\":%u,\"draws\":%u,\"vertices\":%u,\"pinnedTextures\":%u,\"width\":256,\"height\":384,\"depthScale\":16777216,\"glError\":%u}\n",
            sG3LayerGeneration,sG3LayerPasses,(unsigned)sG3LayerDraws.size(),(unsigned)sG3LayerVertices.size(),
            (unsigned)sG3LayerTextures.size(),(unsigned)glGetError());fclose(file);
    }
}

extern "C" void Vitanum_RunG3LayerProbe(void) {
    FILE *flag=fopen("g3-layer-probe.enabled","rb");if(!flag)return;fclose(flag);
    if(!G3LayersEnabled())Vitanum_Fatal("Layer probe requires opaque layers and metadata");
    G3PostState saved;ClearG3Layers();
    const unsigned oldColor=sG3MetadataClearColor,oldDepth=sG3MetadataClearDepth;
    sG3MetadataClearColor=0;sG3MetadataClearDepth=0x7fff;
    GLuint texture;glActiveTexture(GL_TEXTURE0);glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    unsigned char pixels[8*8*4];
    for(unsigned i=0;i<64;++i){pixels[i*4]=255;pixels[i*4+1]=pixels[i*4+2]=0;pixels[i*4+3]=(i%4)*85;}
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    auto quad=[&](unsigned half,int x,int y,float z,float r,float g,float b,float alpha,bool textured,bool decal,bool equal,bool wbuffer,const float *cornerW=nullptr) {
        G3MetadataDraw draw{};draw.count=6;draw.viewport[1]=half?0:192;draw.viewport[2]=256;draw.viewport[3]=192;
        draw.frontFace=GL_CCW;draw.attr.cullMode=GX_CULL_NONE;draw.attr.depthTest=equal;
        draw.attr.polygonMode=decal?1:0;draw.attr.alpha=alpha;draw.wbuffer=wbuffer;
        draw.texture=textured?texture:0;draw.tex.textureSSize=draw.tex.textureTSize=8;draw.tex.textureFormat=textured?1:0;
        const float w=wbuffer?(z+1)*2048:1;
        const float l=x/128.0f-1,rt=(x+8)/128.0f-1,top=1-y/96.0f,bt=1-(y+8)/96.0f;
        G3SIM_Vertex_t v[]={
            {l,top,z,w,0,0,r,g,b,alpha},{rt,top,z,w,1,0,r,g,b,alpha},{rt,bt,z,w,1,1,r,g,b,alpha},
            {rt,bt,z,w,1,1,r,g,b,alpha},{l,bt,z,w,0,1,r,g,b,alpha},{l,top,z,w,0,0,r,g,b,alpha}};
        if(cornerW) {
            const unsigned corners[]={0,1,2,2,3,0};
            for(unsigned i=0;i<6;++i)v[i].w=cornerW[corners[i]];
        }
        QueueG3LayerDraw(draw,v);
    };
    for(unsigned half=0;half<2;++half)for(unsigned row=0;row<8;++row)for(unsigned column=0;column<16;++column) {
        int x=column*16,y=row*20;unsigned kind=column%8;bool wbuffer=(column/8)!=0;
        // Blue rear, green middle, red near. Ties and geometry opacity are
        // tested before any future AA resolve or final display integration.
        quad(half,x,y,.5,0,0,1,1,false,false,false,wbuffer);
        if(kind==7)continue;
        quad(half,x,y,0,0,1,0,1,false,false,false,wbuffer);
        quad(half,x,y,-.5,1,0,0,kind==5?.5f:1,kind==3 || kind==4,kind==4,false,wbuffer);
        if(kind==1 || kind==2)quad(half,x,y,-.5,1,1,0,1,false,false,kind==2,wbuffer);
        if(kind==6)quad(half,x,y,.75,1,0,1,1,false,false,false,wbuffer);
    }
    RenderG3Layers();CaptureG3Layers("layer-probe-");
    // No new geometry must preserve both layers without a redundant replay.
    const unsigned passes=sG3LayerPasses;RenderG3Layers();
    if(sG3LayerPasses!=passes)Vitanum_Fatal("Opaque layers replayed an unchanged refresh");
    ClearG3Layers();
    if(sG3LayerValid || !sG3LayerTextures.empty() || !sG3LayerDraws.empty())Vitanum_Fatal("Opaque layer generation did not clear");
    quad(0,16,20,0,0,1,0,1,false,false,false,false);
    RenderG3Layers();CaptureG3Layers("layer-probe-cleared-");ClearG3Layers();
    // Nonconstant clip W exercises perspective interpolation and crosses the
    // blue plane. Constant quarter-depth planes alone cannot establish this.
    const float corners[]={512,1024,3584,1024};
    for(unsigned half=0;half<2;++half) {
        quad(half,16,20,0,0,0,1,1,false,false,false,true);
        quad(half,16,20,0,1,0,0,1,false,false,false,true,corners);
    }
    RenderG3Layers();CaptureG3Layers("layer-probe-varying-");ClearG3Layers();
    glDeleteTextures(1,&texture);sG3MetadataClearColor=oldColor;sG3MetadataClearDepth=oldDepth;
    fprintf(stderr,"[g3 layers] opaque front/lower startup probe captured\n");
}
