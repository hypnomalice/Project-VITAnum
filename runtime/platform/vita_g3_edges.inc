/* Opt-in native edge evaluation. Output stores logical RGB6/coverage bytes;
 * it is not displayed until the original AA/fog/lower-layer resolve exists. */
namespace SIM {extern const char *G3PostVertexShader,*G3EdgesFragmentShader;}
struct G3EdgeParameters {
    unsigned palette[8];
    unsigned rearId,rearDepth;
    bool enabled,aa;
    unsigned probePattern;
};
struct G3PostState {
    GLint framebuffer,program,viewport[4],active,textures[5],depthMask,colorMask[4];
    unsigned units;
    bool blend,depth,cull,scissor;
    G3PostState(unsigned textureUnits=2):units(textureUnits) {
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&framebuffer);glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        for(unsigned i=0;i<units;++i){glActiveTexture(GL_TEXTURE0+i);glGetIntegerv(GL_TEXTURE_BINDING_2D,&textures[i]);}
        glGetIntegerv(GL_DEPTH_WRITEMASK,&depthMask);glGetIntegerv(GL_COLOR_WRITEMASK,colorMask);
        blend=glIsEnabled(GL_BLEND);depth=glIsEnabled(GL_DEPTH_TEST);cull=glIsEnabled(GL_CULL_FACE);scissor=glIsEnabled(GL_SCISSOR_TEST);
    }
    ~G3PostState() {
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);glUseProgram(program);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glDepthMask(depthMask);
        glColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);
        (blend?glEnable:glDisable)(GL_BLEND);(depth?glEnable:glDisable)(GL_DEPTH_TEST);
        (cull?glEnable:glDisable)(GL_CULL_FACE);(scissor?glEnable:glDisable)(GL_SCISSOR_TEST);
        for(unsigned i=0;i<units;++i){glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,textures[i]);}
        glActiveTexture(active);
    }
};
static GLuint sG3EdgeProgram,sG3EdgeFramebuffer,sG3EdgeTexture,sG3EdgeDepthAlias;
static GLuint sG3DepthCaptureFramebuffer,sG3DepthCaptureTexture;
static G3EdgeParameters sG3LastEdgeParameters;
static bool G3EdgesEnabled() {
    static const bool enabled=[](){
        FILE *flag=fopen("g3-edges.enabled","rb");if(flag)fclose(flag);
        bool active=flag && Vitanum_G3MetadataEnabled();
        fprintf(stderr,"[g3 edges] %s\n",active?"native auxiliary edge evaluation":"OFF (requires metadata)");
        return active;
    }();
    return enabled;
}
static void MakeG3PostTarget(GLuint *framebuffer,GLuint *texture) {
    glActiveTexture(GL_TEXTURE0);glGenTextures(1,texture);glBindTexture(GL_TEXTURE_2D,*texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,384,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,*framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,*texture,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)Vitanum_Fatal("G3 postprocess framebuffer incomplete");
}
static void InitializeG3Edges() {
    if(sG3EdgeProgram)return;
    sG3EdgeProgram=Vitanum_CompilePostProgram(SIM::G3PostVertexShader,SIM::G3EdgesFragmentShader);
    if(!sG3EdgeProgram)Vitanum_Fatal("G3 edge evaluation shader failed");
    MakeG3PostTarget(&sG3EdgeFramebuffer,&sG3EdgeTexture);
    glActiveTexture(GL_TEXTURE1);glGenTextures(1,&sG3EdgeDepthAlias);glBindTexture(GL_TEXTURE_2D,sG3EdgeDepthAlias);
    // The alias replaces the GXM view, not the separately owned data pointer.
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
}
static void RefreshG3EdgeDepthAlias() {
    glBindFramebuffer(GL_FRAMEBUFFER,sG3MetadataFramebuffer);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,sG3EdgeDepthAlias);
    vglTexImageDepthBuffer(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static void DrawG3EdgeKernel(GLuint target,const G3EdgeParameters &parameters,unsigned outputMode,GLuint depthOverride=0,GLuint colorOverride=0) {
    glBindFramebuffer(GL_FRAMEBUFFER,target);glViewport(0,0,256,384);glUseProgram(sG3EdgeProgram);
    glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,colorOverride?colorOverride:sG3MetadataTexture);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,depthOverride?depthOverride:sG3EdgeDepthAlias);
    glUniform1i(glGetUniformLocation(sG3EdgeProgram,"metadataSource"),0);
    glUniform1i(glGetUniformLocation(sG3EdgeProgram,"depthSource"),1);
    glUniform1f(glGetUniformLocation(sG3EdgeProgram,"rearId"),parameters.rearId);
    glUniform1f(glGetUniformLocation(sG3EdgeProgram,"rearDepth"),parameters.rearDepth);
    glUniform1f(glGetUniformLocation(sG3EdgeProgram,"edgeEnabled"),parameters.enabled?1:0);
    glUniform1f(glGetUniformLocation(sG3EdgeProgram,"edgeAA"),parameters.aa?1:0);
    glUniform1f(glGetUniformLocation(sG3EdgeProgram,"outputDepth"),outputMode);
    for(unsigned i=0;i<8;++i) {
        unsigned color=parameters.palette[i];float rgb[3];
        for(unsigned channel=0;channel<3;++channel){unsigned c=(color>>(channel*5))&31;rgb[channel]=c?c*2+1:0;}
        char name[32];snprintf(name,sizeof(name),"edgeColor%u",i);
        glUniform3f(glGetUniformLocation(sG3EdgeProgram,name),rgb[0],rgb[1],rgb[2]);
    }
    const G3SIM_Vertex_t quad[]={
        {-1,-1,0,1,0,0,1,1,1,1},{1,-1,0,1,1,0,1,1,1,1},{1,1,0,1,1,1,1,1,1,1},
        {1,1,0,1,1,1,1,1,1,1},{-1,1,0,1,0,1,1,1,1,1},{-1,-1,0,1,0,0,1,1,1,1}};
    DrawVertices(quad,6);
}
static void RenderG3Edges() {
    if(!G3EdgesEnabled())return;
    G3PostState saved;
    InitializeG3Edges();RefreshG3EdgeDepthAlias();
    const unsigned colors[]={s_reg_G3X_EDGE_COLOR_0_L,s_reg_G3X_EDGE_COLOR_0_H,
        s_reg_G3X_EDGE_COLOR_1_L,s_reg_G3X_EDGE_COLOR_1_H,s_reg_G3X_EDGE_COLOR_2_L,s_reg_G3X_EDGE_COLOR_2_H,
        s_reg_G3X_EDGE_COLOR_3_L,s_reg_G3X_EDGE_COLOR_3_H};
    for(unsigned i=0;i<8;++i)sG3LastEdgeParameters.palette[i]=colors[i];
    sG3LastEdgeParameters.rearId=(sG3MetadataClearColor>>24)&63;
    sG3LastEdgeParameters.rearDepth=((sG3MetadataClearDepth&0x7fff)<<9)|0x1ff;
    sG3LastEdgeParameters.enabled=(s_reg_G3X_DISP3DCNT&32)!=0;
    sG3LastEdgeParameters.aa=(s_reg_G3X_DISP3DCNT&16)!=0;
    sG3LastEdgeParameters.probePattern=0;
    DrawG3EdgeKernel(sG3EdgeFramebuffer,sG3LastEdgeParameters,false);
}
static void WriteG3PostPixels(const char *prefix,const char *name,GLuint target) {
    glBindFramebuffer(GL_FRAMEBUFFER,target);
    std::vector<unsigned char> pixels(256*384*4);
    glFinish();glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    SDL_Delay(2);glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    char path[128];snprintf(path,sizeof(path),"%s%s",prefix,name);FILE *file=fopen(path,"wb");
    if(file){fwrite(pixels.data(),1,pixels.size(),file);fclose(file);}
}
static void CaptureG3EdgeResult(const char *prefix,const G3EdgeParameters &parameters) {
    G3PostState saved;
    if(!sG3DepthCaptureFramebuffer)MakeG3PostTarget(&sG3DepthCaptureFramebuffer,&sG3DepthCaptureTexture);
    // A later resolve target can leave the edge target's host mirror stale.
    // Sample its completed GPU color before CPU readback, as for layer colors.
    DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,parameters,2,0,sG3EdgeTexture);
    WriteG3PostPixels(prefix,"g3-edges.rgba",sG3DepthCaptureFramebuffer);
    // Copy through the GPU after evaluation, so tracing does not force a
    // metadata/depth finish before the edge kernel samples its actual inputs.
    DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,parameters,2);
    WriteG3PostPixels(prefix,"g3-metadata.rgba",sG3DepthCaptureFramebuffer);
    WriteG3MetadataState(prefix);
    DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,parameters,true);
    WriteG3PostPixels(prefix,"g3-depth24.rgba",sG3DepthCaptureFramebuffer);
    char path[128];snprintf(path,sizeof(path),"%sg3-edges.json",prefix);FILE *file=fopen(path,"w");
    if(file) {
        fprintf(file,"{\"width\":256,\"height\":384,\"halfHeight\":192,\"rearId\":%u,\"rearDepth\":%u,\"enabled\":%s,\"aa\":%s,\"depthScale\":16777216,\"palette\":[",
            parameters.rearId,parameters.rearDepth,parameters.enabled?"true":"false",parameters.aa?"true":"false");
        for(unsigned i=0;i<8;++i)fprintf(file,"%s%u",i?",":"",parameters.palette[i]);
        fprintf(file,"],\"probePattern\":%u,\"glError\":%u}\n",parameters.probePattern,(unsigned)glGetError());fclose(file);
    }
}
static void CaptureG3Edges(const char *prefix) {
    if(G3EdgesEnabled() && sG3EdgeFramebuffer)CaptureG3EdgeResult(prefix,sG3LastEdgeParameters);
}

extern "C" void Vitanum_RunG3EdgeProbe(void) {
    FILE *flag=fopen("g3-edge-probe.enabled","rb");if(!flag)return;fclose(flag);
    G3PostState saved;
    GLint depthFunc;GLfloat clear[4],clearDepth;
    glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    glGetFloatv(GL_DEPTH_CLEAR_VALUE,&clearDepth);
    GLuint savedG3Program=g3shaderProgramID;
    InitializeG3Metadata();glBindFramebuffer(GL_FRAMEBUFFER,sG3MetadataFramebuffer);
    glViewport(0,0,256,384);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(63.0f/255,0,0,0);glClearDepthf(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    Vitanum_SelectG3DepthMode(0);glUseProgram(g3shaderProgramID);
    for(const char *name:{"useTexture","useFog","polygonMode","useWBuffer","dsMetadataPass","dsSampleGrid"})
        glUniform1i(glGetUniformLocation(g3shaderProgramID,name),0);
    // Two separate DS halves, 64 IDs each. Exact binary clip positions and
    // quarter depths make orientation, stride and palette selection testable.
    for(unsigned row=0;row<16;++row)for(unsigned column=0;column<8;++column)for(unsigned half=0;half<2;++half) {
        unsigned id=(row%8)*8+column;
        float x=column*.25f+half*.125f-1,y=row*.125f-1,z=(int((id/2+half)%3)-1)*.5f;
        float r=id/255.0f,g=id%5!=2?1.0f:0.0f;
        G3SIM_Vertex_t q[]={
            {x,y,z,1,0,0,r,g,0,1},{x+.125f,y,z,1,0,0,r,g,0,1},{x+.125f,y+.125f,z,1,0,0,r,g,0,1},
            {x+.125f,y+.125f,z,1,0,0,r,g,0,1},{x,y+.125f,z,1,0,0,r,g,0,1},{x,y,z,1,0,0,r,g,0,1}};
        DrawVertices(q,6);
    }
    WriteG3PostPixels("edge-probe-","g3-metadata.rgba",sG3MetadataFramebuffer);
    InitializeG3Edges();RefreshG3EdgeDepthAlias();
    const unsigned colors[]={0,0x1f,0x3e0,0x7c00,0x7fff,0x421,0x2108,0x1234};
    G3EdgeParameters parameters{};
    for(unsigned i=0;i<8;++i)parameters.palette[i]=colors[i];
    parameters.rearId=63;parameters.rearDepth=0xffffff;parameters.probePattern=2;
    for(unsigned test=0;test<3;++test) {
        parameters.enabled=test<2;parameters.aa=test==1;
        DrawG3EdgeKernel(sG3EdgeFramebuffer,parameters,false);
        char prefix[48];snprintf(prefix,sizeof(prefix),"edge-probe-%s-",test==2?"disabled":test==1?"aa1":"aa0");
        CaptureG3EdgeResult(prefix,parameters);
    }
    sG3MetadataNeedsClear=true;
    g3shaderProgramID=savedG3Program;glDepthFunc(depthFunc);
    glClearColor(clear[0],clear[1],clear[2],clear[3]);glClearDepthf(clearDepth);
    fprintf(stderr,"[g3 edge probe] synthetic 64-ID/two-screen cases captured\n");
}
