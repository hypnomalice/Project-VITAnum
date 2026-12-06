/* Auxiliary opaque edge/AA resolve. Not selected by the game compositor. */
#include "g3_opaque_resolve.h"
namespace SIM {extern const char *G3ResolveFragmentShader;}
static GLuint sG3ResolveProgram,sG3ResolveDummy,sG3ResolveFramebuffer,sG3ResolveTexture;
static bool sG3ResolveValid,sG3ResolveFogUnavailable;
static unsigned sG3ResolveGeneration,sG3ResolvePasses;
static void InitializeG3Resolve(){
    if(sG3ResolveProgram)return;
    sG3ResolveProgram=Vitanum_CompilePostProgram(SIM::G3PostVertexShader,SIM::G3ResolveFragmentShader);
    if(!sG3ResolveProgram)Vitanum_Fatal("Opaque resolve shader failed");
    glActiveTexture(GL_TEXTURE0);glGenTextures(1,&sG3ResolveDummy);glBindTexture(GL_TEXTURE_2D,sG3ResolveDummy);
    const unsigned zero=0;glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,&zero);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static void DrawG3Resolve(GLuint target,const GLuint (&sources)[5],bool aa,bool coverage,bool fog){
    InitializeG3Resolve();
    glBindFramebuffer(GL_FRAMEBUFFER,target);glViewport(0,0,256,384);glUseProgram(sG3ResolveProgram);
    const bool stencil=glIsEnabled(GL_STENCIL_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_FALSE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    const char *names[]={"topSource","lowerSource","edgeSource","edgeFogSource","coverageSource"};
    for(unsigned i=0;i<5;++i){
        glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,sources[i]?sources[i]:sG3ResolveDummy);
        glUniform1i(glGetUniformLocation(sG3ResolveProgram,names[i]),i);
    }
    glUniform1f(glGetUniformLocation(sG3ResolveProgram,"antialias"),aa?1:0);
    glUniform1f(glGetUniformLocation(sG3ResolveProgram,"hasCoverage"),coverage?1:0);
    glUniform1f(glGetUniformLocation(sG3ResolveProgram,"hasEdgeFog"),fog?1:0);
    const G3SIM_Vertex_t quad[]={
        {-1,-1,0,1,0,0,1,1,1,1},{1,-1,0,1,1,0,1,1,1,1},{1,1,0,1,1,1,1,1,1,1},
        {1,1,0,1,1,1,1,1,1,1},{-1,1,0,1,0,1,1,1,1,1},{-1,-1,0,1,0,0,1,1,1,1}};
    DrawVertices(quad,6);if(stencil)glEnable(GL_STENCIL_TEST);
}
static bool G3ResolveEnabled(){
    static const bool enabled=[](){
        FILE *flag=Vitanum_QAEnabled()?fopen("g3-opaque-resolve.enabled","rb"):nullptr;
        if(flag)fclose(flag);
        if(flag && (!G3LayersEnabled() || !G3EdgesEnabled()))Vitanum_Fatal("Opaque resolve requires layer and edge passes");
        fprintf(stderr,"[g3 resolve] %s\n",flag?"auxiliary opaque edge/AA":"OFF");return flag!=nullptr;
    }();return enabled;
}
static void RenderG3Resolve(){
    if(!G3ResolveEnabled())return;
    sG3ResolveValid=false;sG3ResolveFogUnavailable=false;sG3ResolveGeneration=sG3LayerGeneration;
    // Edge color must receive the foreground pixel's fog before AA. The live
    // layer pipeline does not provide that factor/color yet; never silently
    // use unfogged outlines, or infer the factor from already-fogged RGB.
    for(const auto &record:sG3LayerDraws)if(record.fog){sG3ResolveFogUnavailable=true;return;}
    if(!sG3LayerValid || !sG3EdgeTexture)return;
    G3PostState saved(5);InitializeG3Resolve();
    if(!sG3ResolveFramebuffer)MakeG3PostTarget(&sG3ResolveFramebuffer,&sG3ResolveTexture);
    const GLuint sources[]={sG3LayerTexture[0],sG3LayerTexture[1],sG3EdgeTexture,0,0};
    DrawG3Resolve(sG3ResolveFramebuffer,sources,sG3LastEdgeParameters.aa,false,false);
    sG3ResolveValid=true;++sG3ResolvePasses;
}
static void CaptureG3Resolve(const char *prefix){
    if(!G3ResolveEnabled())return;
    bool valid=sG3ResolveValid && sG3LayerValid && sG3ResolveGeneration==sG3LayerGeneration;
    G3PostState saved(5);
    if(valid){
        InitializeG3Edges();
        if(!sG3DepthCaptureFramebuffer)MakeG3PostTarget(&sG3DepthCaptureFramebuffer,&sG3DepthCaptureTexture);
        DrawG3EdgeKernel(sG3DepthCaptureFramebuffer,sG3LastEdgeParameters,2,0,sG3ResolveTexture);
        WriteG3PostPixels(prefix,"g3-resolved.rgba",sG3DepthCaptureFramebuffer);
    }
    char path[128];snprintf(path,sizeof(path),"%sg3-resolve.json",prefix);FILE *out=fopen(path,"w");
    if(out){fprintf(out,"{\"generation\":%u,\"passes\":%u,\"valid\":%s,\"fogUnavailable\":%s,\"geometryCoverage\":false,\"aa\":%s,\"glError\":%u}\n",
        sG3ResolveGeneration,sG3ResolvePasses,valid?"true":"false",sG3ResolveFogUnavailable?"true":"false",
        sG3LastEdgeParameters.aa?"true":"false",(unsigned)glGetError());fclose(out);}
}
extern "C" void Vitanum_RunG3ResolveProbe(void){
    if(!Vitanum_QAEnabled())return;
    FILE *flag=fopen("g3-resolve-probe.enabled","rb");if(!flag)return;fclose(flag);
    G3PostState saved(5);InitializeG3Resolve();
    GLuint target,color,textures[5];MakeG3PostTarget(&target,&color);glGenTextures(5,textures);
    std::vector<VitanumRGBA8> pixels[5];for(auto &v:pixels)v.resize(256*384);
    for(unsigned at=0;at<256*384;++at){VitanumRGBA8 p[5];Vitanum_ResolveFixturePixel(at,p);for(unsigned i=0;i<5;++i)pixels[i][at]=p[i];}
    for(unsigned i=0;i<5;++i){
        glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,textures[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,384,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels[i].data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        char path[64];snprintf(path,sizeof(path),"resolve-probe-input-%u.rgba",i);FILE *out=fopen(path,"wb");
        if(!out)Vitanum_Fatal("Resolve probe input capture failed");
        size_t count=fwrite(pixels[i].data(),4,pixels[i].size(),out);int closed=fclose(out);
        if(count!=pixels[i].size() || closed)Vitanum_Fatal("Resolve probe input write failed");
    }
    const bool modes[3][3]={{false,false,false},{true,false,true},{true,true,true}};
    for(unsigned mode=0;mode<3;++mode){
        DrawG3Resolve(target,textures,modes[mode][0],modes[mode][1],modes[mode][2]);
        char prefix[48];snprintf(prefix,sizeof(prefix),"resolve-probe-%u-",mode);WriteG3PostPixels(prefix,"rgba",target);
    }
    unsigned error=glGetError();glDeleteTextures(5,textures);glDeleteTextures(1,&color);glDeleteFramebuffers(1,&target);
    FILE *out=fopen("resolve-probe.json.pending","w");if(!out)Vitanum_Fatal("Resolve probe receipt failed");
    fprintf(out,"{\"width\":256,\"height\":384,\"modes\":3,\"glError\":%u}\n",error);fclose(out);
    remove("resolve-probe.json");rename("resolve-probe.json.pending","resolve-probe.json");
    fprintf(stderr,"[g3 resolve] procedural edge/fog/AA canary captured\n");
}
