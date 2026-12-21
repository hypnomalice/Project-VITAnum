/* Last-translucent polygon IDs, distinct from opaque IDs used by edge marking.
 * Low seven stencil bits hold ID 0..63, or 64 after an opaque write/clear.
 * W draws use bit seven for no-DEPTH opacity classification. Two ordered
 * comparisons with a reversible low-bit inversion implement mask AND !=ID,
 * including overlaps inside a single submitted batch.
 */
namespace SIM {extern const char *G3VertexShader,*G3ZFragmentShader;}
static GLuint sG3IDStencil,sG3IDMaskProgram,sG3IDInvertProgram;
static bool G3PolygonIDsEnabled(){
    static const bool enabled=[](){
        FILE *flag=fopen("g3-polygon-ids.enabled","rb");
        if(flag)fclose(flag);fprintf(stderr,"[g3 polygon IDs] %s\n",flag?"translucent overlap rejection":"OFF");return flag!=nullptr;
    }();return enabled;
}
static void InitializeG3IDPrograms(){
    if(sG3IDMaskProgram)return;
    sG3IDMaskProgram=Vitanum_CompileGeometryProgram(SIM::G3VertexShader,SIM::G3ZFragmentShader);
    const char *fragment="float4 main(float2 uv : TEXCOORD0) : COLOR0 { return float4(0,0,0,0); }";
    sG3IDInvertProgram=Vitanum_CompilePostProgram(SIM::G3PostVertexShader,fragment);
    if(!sG3IDMaskProgram || !sG3IDInvertProgram)Vitanum_Fatal("Polygon-ID visibility shaders failed");
}
extern "C" unsigned Vitanum_G3PolygonIDClearMask(void){
    if(!G3PolygonIDsEnabled())return 0;
    glStencilMask(255);glClearStencil(64);return GL_STENCIL_BUFFER_BIT;
}
extern "C" void Vitanum_InitializeG3PolygonIDs(unsigned framebuffer, unsigned width, unsigned height){
    if(!G3PolygonIDsEnabled())return;
    if(!width)width=256;
    if(!height)height=384;
    G3PostState saved;GLint renderbuffer;glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glGenRenderbuffers(1,&sG3IDStencil);glBindRenderbuffer(GL_RENDERBUFFER,sG3IDStencil);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,sG3IDStencil);
    vglSetFramebufferStoreLoadMode(framebuffer,GL_TRUE,GL_TRUE);
    glDisable(GL_SCISSOR_TEST);glClear(Vitanum_G3PolygonIDClearMask());
    glBindRenderbuffer(GL_RENDERBUFFER,renderbuffer);InitializeG3IDPrograms();
}
extern "C" void Vitanum_ResizeG3PolygonIDs(unsigned framebuffer, unsigned width, unsigned height){
    if(!G3PolygonIDsEnabled() || !sG3IDStencil)return;
    GLint prevFb=0, prevRb=0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING,&prevFb);
    glGetIntegerv(GL_RENDERBUFFER_BINDING,&prevRb);
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glBindRenderbuffer(GL_RENDERBUFFER,sG3IDStencil);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,sG3IDStencil);
    glBindRenderbuffer(GL_RENDERBUFFER,prevRb);
    glBindFramebuffer(GL_FRAMEBUFFER,prevFb);
}
static void G3IDOpacityClass(GLuint program,unsigned opacity){
    glUniform1i(glGetUniformLocation(program,"dsOpacityClass"),opacity);
}
static void G3IDPrepareWMask(const G3SIM_Vertex_t *vertices,u32 count,
    const G3SIM_PolygonAttr_t &attr,const G3SIM_TexImageParam_t &tex,unsigned opacity){
    const bool scissor=glIsEnabled(GL_SCISSOR_TEST);glDisable(GL_SCISSOR_TEST);
    glStencilMask(128);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);if(scissor)glEnable(GL_SCISSOR_TEST);
    if(opacity==2)glStencilFunc(GL_NOTEQUAL,128|(attr.polygonId&63),127);
    else glStencilFunc(GL_ALWAYS,128,255);
    glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glUseProgram(sG3IDMaskProgram);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"myTexture"),0);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"useTexture"),tex.textureFormat?1:0);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"polygonMode"),attr.polygonMode);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"useFog"),0);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"useWBuffer"),0);
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"dsMetadataPass"),0);
    static const bool sampleGridOptIn = []() {
        FILE *f = fopen("g3-sample-grid.enabled", "rb");
        if (f) fclose(f);
        return f != nullptr;
    }();
    glUniform1i(glGetUniformLocation(sG3IDMaskProgram,"dsSampleGrid"),(Vitanum_DSScanlinesEnabled() || sampleGridOptIn)?1:0);
    glUniform2f(glGetUniformLocation(sG3IDMaskProgram,"dsTextureSize"),tex.textureSSize?tex.textureSSize:1,tex.textureTSize?tex.textureTSize:1);
    G3IDOpacityClass(sG3IDMaskProgram,opacity);DrawVertices(vertices,count);
    glUseProgram(g3shaderProgramID);G3IDOpacityClass(g3shaderProgramID,0);
    glEnable(GL_DEPTH_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
}
static void G3IDInvertVisible(bool depthWrite){
    const bool cull=glIsEnabled(GL_CULL_FACE),scissor=glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glUseProgram(sG3IDInvertProgram);
    glStencilFunc(GL_EQUAL,128,128);glStencilMask(127);glStencilOp(GL_KEEP,GL_KEEP,GL_INVERT);
    const G3SIM_Vertex_t quad[]={
        {-1,-1,0,1,0,0,1,1,1,1},{1,-1,0,1,1,0,1,1,1,1},{1,1,0,1,1,1,1,1,1,1},
        {1,1,0,1,1,1,1,1,1,1},{-1,1,0,1,0,1,1,1,1,1},{-1,-1,0,1,0,0,1,1,1,1}};
    DrawVertices(quad,6);glUseProgram(g3shaderProgramID);glEnable(GL_DEPTH_TEST);glDepthMask(depthWrite?GL_TRUE:GL_FALSE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);if(cull)glEnable(GL_CULL_FACE);if(scissor)glEnable(GL_SCISSOR_TEST);
}
static void DrawG3WithPolygonIDs(const G3SIM_Vertex_t *vertices,u32 count,
    const G3SIM_PolygonAttr_t &attr,const G3SIM_TexImageParam_t &tex,u8 wbuffer,bool translucent){
    if(!G3PolygonIDsEnabled()){DrawVertices(vertices,count);return;}
    InitializeG3IDPrograms();glEnable(GL_STENCIL_TEST);
    const bool opaque=attr.alpha>=0.99999f;
    const bool partial=translucent;
    if(opaque){
        if(wbuffer){
            G3IDPrepareWMask(vertices,count,attr,tex,1);
            glStencilFunc(GL_EQUAL,128|64,128);
        }else{G3IDOpacityClass(g3shaderProgramID,1);glStencilFunc(GL_ALWAYS,64,127);}
        glStencilMask(127);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);glDepthMask(GL_TRUE);
        DrawVertices(vertices,count);
    }
    if(partial){
        unsigned id=attr.polygonId&63;bool depthWrite=attr.translucentDepth;
        if(wbuffer){
            G3IDPrepareWMask(vertices,count,attr,tex,2);glDepthMask(depthWrite?GL_TRUE:GL_FALSE);
            glStencilFunc(GL_LESS,128|id,255);glStencilMask(127);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
            DrawVertices(vertices,count);
            G3IDInvertVisible(depthWrite);
            glStencilFunc(GL_LESS,128|(127-id),255);glStencilMask(127);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
            DrawVertices(vertices,count);G3IDInvertVisible(depthWrite);
        }else{
            G3IDOpacityClass(g3shaderProgramID,2);glStencilFunc(GL_NOTEQUAL,id,127);
            glStencilMask(127);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);glDepthMask(depthWrite?GL_TRUE:GL_FALSE);
            DrawVertices(vertices,count);
        }
    }
    G3IDOpacityClass(g3shaderProgramID,0);glDisable(GL_STENCIL_TEST);glStencilMask(255);glClearStencil(64);
    glDepthMask(!translucent || attr.translucentDepth?GL_TRUE:GL_FALSE);
}

#include "g3_id_probe.h"
extern "C" void Vitanum_RunG3IDProbe(unsigned framebuffer){
    if(!Vitanum_QAEnabled())return;
    FILE *flag=fopen("g3-id-probe.enabled","rb");if(!flag)return;fclose(flag);
    if(!G3PolygonIDsEnabled())Vitanum_Fatal("ID probe requires polygon-ID storage");
    FILE *controlFile=fopen("g3-id-probe-control.enabled","rb");bool control=controlFile!=nullptr;if(controlFile)fclose(controlFile);
    G3PostState saved;GLfloat oldClear[4],oldDepth;GLint depthFunc;glGetFloatv(GL_COLOR_CLEAR_VALUE,oldClear);glGetFloatv(GL_DEPTH_CLEAR_VALUE,&oldDepth);glGetIntegerv(GL_DEPTH_FUNC,&depthFunc);
    GLuint oldProgram=g3shaderProgramID,textures[3];glGenTextures(3,textures);
    for(unsigned type=1;type<=3;++type){
        unsigned char pixels[8*8*4];for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){auto *p=&pixels[(y*8+x)*4];p[0]=p[1]=p[2]=255;p[3]=Vitanum_IDProbeTexAlpha(type,x);}
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,textures[type-1]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);
    glEnable(GL_BLEND);glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE);glClearColor(0,0,0,0);glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|Vitanum_G3PolygonIDClearMask());
    FILE *commands=fopen("id-probe-commands.jsonl","w");if(!commands)Vitanum_Fatal("ID probe command capture failed");
    auto draw=[&](unsigned half,int x,int y,unsigned kind,unsigned row,unsigned sequence,const VitanumIDCommand &c){
        bool wbuffer=bool(half)^c.oppositeW;Vitanum_SelectG3DepthMode(wbuffer);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"myTexture"),0);glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,c.texture?textures[c.texture-1]:0);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"useTexture"),c.texture?1:0);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"polygonMode"),c.decal?1:0);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"useFog"),0);glUniform1i(glGetUniformLocation(g3shaderProgramID,"useWBuffer"),wbuffer);
        glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsMetadataPass"),0);glUniform1i(glGetUniformLocation(g3shaderProgramID,"dsSampleGrid"),0);
        glUniform2f(glGetUniformLocation(g3shaderProgramID,"dsTextureSize"),8,8);G3IDOpacityClass(g3shaderProgramID,0);
        G3SIM_PolygonAttr_t attr{};attr.alphaInt=c.alpha;attr.alpha=c.alpha/31.0f;attr.polygonId=c.id;attr.translucentDepth=c.depthWrite;attr.polygonMode=c.decal?1:0;
        G3SIM_TexImageParam_t tex{};tex.textureFormat=c.texture==2?3:c.texture?1:0;tex.textureSSize=tex.textureTSize=8;
        bool translucent=c.alpha<31 || c.texture==1 || c.texture==3;glDepthMask(!translucent || c.depthWrite?GL_TRUE:GL_FALSE);
        float w=wbuffer?(c.z+1)*2048:1;auto vertex=[&](int px,int py,float s,float t){return G3SIM_Vertex_t{px/128.0f-1,1-py/96.0f,c.z,w,s,t,float(c.r),float(c.g),float(c.b),attr.alpha};};
        G3SIM_Vertex_t v[]={vertex(x,y,0,0),vertex(x+8,y,1,0),vertex(x+8,y+8,1,1),vertex(x+8,y+8,1,1),vertex(x,y+8,0,1),vertex(x,y,0,0),
            vertex(x,y,0,0),vertex(x+8,y,1,0),vertex(x+8,y+8,1,1),vertex(x+8,y+8,1,1),vertex(x,y+8,0,1),vertex(x,y,0,0)};
        if(control)DrawVertices(v,c.duplicate?12:6);else DrawG3WithPolygonIDs(v,c.duplicate?12:6,attr,tex,wbuffer,translucent);
        fprintf(commands,"{\"half\":%u,\"kind\":%u,\"row\":%u,\"sequence\":%u,\"x\":%d,\"y\":%d,\"id\":%u,\"alpha5\":%u,\"rgb\":[%u,%u,%u],\"texture\":%u,\"decal\":%s,\"depthWrite\":%s,\"wbuffer\":%s,\"duplicate\":%s,\"z\":%.3f}\n",
            half,kind,row,sequence,x,y,c.id,c.alpha,c.r,c.g,c.b,c.texture,c.decal?"true":"false",c.depthWrite?"true":"false",wbuffer?"true":"false",c.duplicate?"true":"false",c.z);
    };
    for(unsigned half=0;half<2;++half){glViewport(0,half?0:192,256,192);for(unsigned row=0;row<8;++row)for(unsigned kind=0;kind<16;++kind){
        auto recipe=Vitanum_IDProbeRecipe(kind,row);for(unsigned i=0;i<recipe.size();++i)draw(half,kind*16,row*20,kind,row,i,recipe[i]);
    }}
    fflush(commands);WriteG3PostPixels("id-probe-","rgba",framebuffer);
    glDepthMask(GL_TRUE);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|Vitanum_G3PolygonIDClearMask());
    VitanumIDCommand once{};once.id=0;once.alpha=9;once.r=1;once.z=0;
    for(unsigned half=0;half<2;++half){glViewport(0,half?0:192,256,192);draw(half,16,20,99,0,0,once);}
    fclose(commands);
    WriteG3PostPixels("id-probe-cleared-","rgba",framebuffer);
    unsigned error=glGetError();glDepthMask(GL_TRUE);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|Vitanum_G3PolygonIDClearMask());glDeleteTextures(3,textures);
    g3shaderProgramID=oldProgram;glUseProgram(oldProgram);glDepthFunc(depthFunc);glClearColor(oldClear[0],oldClear[1],oldClear[2],oldClear[3]);glClearDepthf(oldDepth);
    FILE *out=fopen("id-probe.json.pending","w");if(!out)Vitanum_Fatal("ID probe receipt failed");
    fprintf(out,"{\"width\":256,\"height\":384,\"kinds\":16,\"rows\":8,\"control\":%s,\"glError\":%u}\n",control?"true":"false",error);fclose(out);
    remove("id-probe.json");rename("id-probe.json.pending","id-probe.json");
    fprintf(stderr,"[g3 polygon IDs] native Z/W overlap probe captured\n");
}
