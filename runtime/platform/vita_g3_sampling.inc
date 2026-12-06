/* Native sampler canary, gated separately from all displayed geometry. */
#include "g3_sampling_probe.h"
namespace SIM {extern const char *G3VertexShader,*G3ZFragmentShader;}
extern "C" void Vitanum_RunG3SamplingProbe(void){
    if(!Vitanum_QAEnabled())return;
    FILE *flag=fopen("g3-sampling-probe.enabled","rb");if(!flag)return;fclose(flag);
    G3PostState saved;GLfloat oldClear[4];glGetFloatv(GL_COLOR_CLEAR_VALUE,oldClear);
    GLuint program=Vitanum_CompileGeometryProgram(SIM::G3VertexShader,SIM::G3ZFragmentShader);
    if(!program)Vitanum_Fatal("Sampling probe shader failed");
    GLuint target,color,texture;MakeG3PostTarget(&target,&color);
    glGenTextures(1,&texture);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    unsigned char texels[32*32*4];
    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
        auto *p=&texels[(y*32+x)*4];p[0]=x;p[1]=y;p[2]=(x*37+y*19)&255;p[3]=255;
    }
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,32,32,0,GL_RGBA,GL_UNSIGNED_BYTE,texels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glUseProgram(program);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    glUniform1i(glGetUniformLocation(program,"myTexture"),0);glUniform1i(glGetUniformLocation(program,"useTexture"),1);
    glUniform1i(glGetUniformLocation(program,"polygonMode"),0);glUniform1i(glGetUniformLocation(program,"useFog"),0);
    glUniform1i(glGetUniformLocation(program,"useWBuffer"),0);glUniform1i(glGetUniformLocation(program,"dsMetadataPass"),0);
    glUniform1i(glGetUniformLocation(program,"dsSampleGrid"),1);glUniform2f(glGetUniformLocation(program,"dsTextureSize"),32,32);
    unsigned counts[2]={};
    for(unsigned half=0;half<2;++half){
        glViewport(0,half?0:192,256,192);
        for(unsigned index=0;index<24;++index){
            const auto vertices=Vitanum_SamplingVertices(index,half!=0);
            if(vertices.empty())Vitanum_Fatal("Sampling probe geometry failed");
            DrawVertices(vertices.data(),vertices.size());counts[half]+=vertices.size();
        }
    }
    WriteG3PostPixels("sampling-probe-","rgba",target);
    FILE *out=fopen("sampling-probe.json.pending","w");if(!out)Vitanum_Fatal("Sampling probe receipt failed");
    fprintf(out,"{\"width\":256,\"height\":384,\"cases\":24,\"rowVertices\":%u,\"pixelVertices\":%u,\"glError\":%u}\n",counts[0],counts[1],(unsigned)glGetError());fclose(out);
    glDeleteTextures(1,&texture);glDeleteTextures(1,&color);glDeleteFramebuffers(1,&target);glDeleteProgram(program);
    glClearColor(oldClear[0],oldClear[1],oldClear[2],oldClear[3]);
    remove("sampling-probe.json");rename("sampling-probe.json.pending","sampling-probe.json");
    fprintf(stderr,"[g3 sampling] native procedural row/pixel canary captured\n");
}
