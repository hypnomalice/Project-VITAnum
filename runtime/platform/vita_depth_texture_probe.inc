/* Diagnostic only: establish whether the native depth attachment can be
 * sampled from a different render target. No game assets or screen changes. */
static void RunDepthTextureProbe()
{
    FILE *flag=fopen("depth-texture.enabled","rb");
    if(!flag)return;
    fclose(flag);
    GLint savedProgram,savedFramebuffer,savedViewport[4],savedBuffer,savedRenderbuffer;
    GLint savedActive,savedTexture,savedDepthFunc,savedDepthMask;
    glGetIntegerv(GL_CURRENT_PROGRAM,&savedProgram);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING,&savedFramebuffer);
    glGetIntegerv(GL_VIEWPORT,savedViewport);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&savedBuffer);
    glGetIntegerv(GL_RENDERBUFFER_BINDING,&savedRenderbuffer);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&savedActive);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&savedTexture);
    glGetIntegerv(GL_DEPTH_FUNC,&savedDepthFunc);
    glGetIntegerv(GL_DEPTH_WRITEMASK,&savedDepthMask);
    bool blend=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE);
    GLuint vao,buffer,output,alias,framebuffer;
    glGenVertexArrays(1,&vao);glGenBuffers(1,&buffer);
    GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    GLuint program=glCreateProgram();
    const char *vertex="void main(float4 position:POSITION,out float4 p:POSITION){p=position;}";
    const char *fragment="sampler2D depthSource; float2 sampleUV; float4 main():COLOR0 { float d=tex2D(depthSource,sampleUV).r; return float4(d,d,d,1); }";
    if(!CompileNativeShader(vs,vertex)||!CompileNativeShader(fs,fragment)||!LinkNativeProgram(program,vs,fs))
        Vitanum_Fatal("Depth texture diagnostic shader failed");
    glDeleteShader(vs);glDeleteShader(fs);
    glGenTextures(1,&output);glBindTexture(GL_TEXTURE_2D,output);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,32,32,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glGenFramebuffers(1,&framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,output,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        Vitanum_Fatal("Depth texture diagnostic framebuffer failed");
    glGenTextures(1,&alias);glBindTexture(GL_TEXTURE_2D,alias);
    // VitaGL's depth alias replaces gxm_tex, not the owned data pointer.
    // Give this slot its own allocation so deletion never owns source depth.
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    FILE *report=fopen("depth-texture.json","w");
    if(report)fputs("{\"scope\":\"synthetic native depth sampling\",\"cases\":[",report);
    const float values[]={-0.5f,0.0f,0.5f,1.0f};
    for(unsigned test=0;test<4;++test) {
        glBindFramebuffer(GL_FRAMEBUFFER,g3FrameBuffer);
        glViewport(0,192,32,32);
        glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glUseProgram(sG3ZProgram);
        glUniform1i(glGetUniformLocation(sG3ZProgram,"useTexture"),0);
        glUniform1i(glGetUniformLocation(sG3ZProgram,"useFog"),0);
        glUniform1i(glGetUniformLocation(sG3ZProgram,"polygonMode"),0);
        if(test<3)DepthProbeDraw(vao,buffer,values[test],1,0,0);
        glBindTexture(GL_TEXTURE_2D,alias);
        vglTexImageDepthBuffer(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glViewport(0,0,32,32);glDisable(GL_DEPTH_TEST);glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"depthSource"),0);
        glUniform2f(glGetUniformLocation(program,"sampleUV"),16.5f/256,208.5f/384);
        DepthProbeDraw(vao,buffer,0,1,1,1);
        unsigned char pixel[4]={};
        glFinish();glReadPixels(16,16,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        SDL_Delay(2);glReadPixels(16,16,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        unsigned error=glGetError();
        if(report)fprintf(report,"%s{\"depth\":%.3f,\"rgba\":[%u,%u,%u,%u],\"glError\":%u}",
            test?",":"",(values[test]+1)/2,pixel[0],pixel[1],pixel[2],pixel[3],error);
        fprintf(stderr,"[depth texture] depth=%.3f rgba=%u,%u,%u,%u GL=%u\n",
            (values[test]+1)/2,pixel[0],pixel[1],pixel[2],pixel[3],error);
    }
    if(report){fputs("]}\n",report);fclose(report);}
    glFinish();
    glBindFramebuffer(GL_FRAMEBUFFER,g3FrameBuffer);glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER,savedFramebuffer);
    glBindRenderbuffer(GL_RENDERBUFFER,savedRenderbuffer);
    glViewport(savedViewport[0],savedViewport[1],savedViewport[2],savedViewport[3]);
    glUseProgram(savedProgram);glDepthFunc(savedDepthFunc);glDepthMask(savedDepthMask);
    (blend?glEnable:glDisable)(GL_BLEND);(depth?glEnable:glDisable)(GL_DEPTH_TEST);(cull?glEnable:glDisable)(GL_CULL_FACE);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,savedBuffer);
    glDeleteBuffers(1,&buffer);glDeleteVertexArrays(1,&vao);
    glDeleteFramebuffers(1,&framebuffer);glDeleteTextures(1,&output);glDeleteTextures(1,&alias);
    glDeleteProgram(program);
    glBindTexture(GL_TEXTURE_2D,savedTexture);glActiveTexture(savedActive);
}
