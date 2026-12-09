/* Opt-in comparison: compose a DS frame once before scaling its final color. */
#include <vector>
#include "presentation_sampling.h"
namespace SIM { extern const char *PresentationFragmentShader; }
static bool sNativeComposition;
static bool sNativeAreaScaling;
static GLuint sNativeSceneFramebuffer, sNativeSceneTexture, sNativeSceneProgram;
static GLuint sNativeSceneWideFramebuffer, sNativeSceneWideTexture;

static void EnsureNativeWideTarget()
{
    if (!sNativeComposition || sNativeSceneWideFramebuffer) return;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &sNativeSceneWideTexture);
    glBindTexture(GL_TEXTURE_2D, sNativeSceneWideTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 340, 192, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &sNativeSceneWideFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, sNativeSceneWideFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sNativeSceneWideTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Vitanum_Fatal("Native widescreen composition framebuffer incomplete");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static GLint sPresLocTex = -2, sPresLocSrc = -2, sPresLocOut = -2, sPresLocArea = -2;
static GLint sPresLocVMin = -2, sPresLocVSpan = -2, sPresLocHeal = -2;
static GLint sPresLocMBMode = -2, sPresLocMBFac = -2, sPresLocKeepA = -2, sPresLocEdgeCap = -2;

static void EnsurePresentationUniforms()
{
    if (sPresLocTex != -2) return;
    sPresLocTex = glGetUniformLocation(sNativeSceneProgram, "nativeScene");
    sPresLocSrc = glGetUniformLocation(sNativeSceneProgram, "sourceSize");
    sPresLocOut = glGetUniformLocation(sNativeSceneProgram, "outputSize");
    sPresLocArea = glGetUniformLocation(sNativeSceneProgram, "areaEnabled");
    sPresLocVMin = glGetUniformLocation(sNativeSceneProgram, "vMin");
    sPresLocVSpan = glGetUniformLocation(sNativeSceneProgram, "vSpan");
    sPresLocHeal = glGetUniformLocation(sNativeSceneProgram, "healSeams");
    sPresLocMBMode = glGetUniformLocation(sNativeSceneProgram, "masterBrightMode");
    sPresLocMBFac = glGetUniformLocation(sNativeSceneProgram, "masterBrightFactor");
    sPresLocKeepA = glGetUniformLocation(sNativeSceneProgram, "keepAlpha");
    sPresLocEdgeCap = glGetUniformLocation(sNativeSceneProgram, "edgeCapMode");
}

static void PresentQuadWithProgram(GLuint tex, float srcW, float srcH,
    int vx, int vy, int vw, int vh, bool area,
    float vMin, float vSpan, bool healSeams,
    int mbMode, float mbFactor, bool blendAlpha, bool clearFbo0)
{
    static const float quad[] = {
        -1,-1,0, 0,0, -1,1,0, 0,1, 1,-1,0, 1,0,
        1,-1,0, 1,0, 1,1,0, 1,1, -1,1,0, 0,1,
    };
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (clearFbo0) {
        glViewport(0, 0, 960, 544);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glViewport(vx, vy, vw, vh);
    glUseProgram(sNativeSceneProgram);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    if (blendAlpha) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    EnsurePresentationUniforms();
    if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
    if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, srcW, srcH);
    if (sPresLocOut >= 0) glUniform2f(sPresLocOut, (float)vw, (float)vh);
    if (sPresLocArea >= 0) glUniform1f(sPresLocArea, area ? 1.0f : 0.0f);
    if (sPresLocVMin >= 0) glUniform1f(sPresLocVMin, vMin);
    if (sPresLocVSpan >= 0) glUniform1f(sPresLocVSpan, vSpan);
    if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, healSeams ? 1.0f : 0.0f);
    if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)mbMode);
    if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, mbFactor);
    if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, blendAlpha ? 1.0f : 0.0f);
    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad + 3);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (blendAlpha) glDisable(GL_BLEND);
}

static void PresentDirect3D(GLuint g3Tex, bool topHalf, unsigned g3W, unsigned g3HalfH,
    bool wide, int mbMode, float mbFactor)
{
    if (wide) {
        PresentQuadWithProgram(g3Tex, (float)g3W, (float)g3HalfH,
            0, 0, 960, 544, sNativeAreaScaling,
            topHalf ? 0.5f : 0.0f, 0.5f, true, mbMode, mbFactor, false, false);
    } else {
        PresentQuadWithProgram(g3Tex, (float)g3W, (float)g3HalfH,
            VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y,
            VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height, sNativeAreaScaling,
            topHalf ? 0.5f : 0.0f, 0.5f, true, mbMode, mbFactor, false, true);
    }
}

static void PresentNativeUIOverlay()
{
    PresentQuadWithProgram(sNativeSceneTexture, 256.0f, 192.0f,
        VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y,
        VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height, sNativeAreaScaling,
        0.0f, 1.0f, false, 0, 0.0f, true, false);
}

static void ClearFbo0WithBackdrop(const float *backdropVec, int mbMode, float mbFactor)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(0, 0, 960, 544);
    float r = backdropVec[0], g = backdropVec[1], b = backdropVec[2];
    float master = mbFactor / 16.0f;
    if (master < 0.0f) master = 0.0f;
    if (master > 1.0f) master = 1.0f;
    if (mbMode == 1) {
        r += (1.0f - r) * master;
        g += (1.0f - g) * master;
        b += (1.0f - b) * master;
    } else if (mbMode == 2) {
        r *= (1.0f - master);
        g *= (1.0f - master);
        b *= (1.0f - master);
    }
    /* Fill the entire 960x544 Vita viewport with the screen's own DS backdrop
     * color so 2D screens never show harsh black 4:3 pillarboxes. */
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

static void PresentEdgeStrip(GLuint tex, float uSample,
    int vx, int vy, int vw, int vh, float vMin, float vSpan, int mbMode, float mbFactor)
{
    const float quad[] = {
        -1,-1,0, uSample,0,  -1,1,0, uSample,1,  1,-1,0, uSample,0,
         1,-1,0, uSample,0,   1,1,0, uSample,1, -1, 1,0, uSample,1,
    };
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(vx, vy, vw, vh);
    glUseProgram(sNativeSceneProgram);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    GLint locTex = glGetUniformLocation(sNativeSceneProgram, "nativeScene");
    GLint locArea = glGetUniformLocation(sNativeSceneProgram, "areaEnabled");
    GLint locVMin = glGetUniformLocation(sNativeSceneProgram, "vMin");
    GLint locVSpan = glGetUniformLocation(sNativeSceneProgram, "vSpan");
    GLint locHeal = glGetUniformLocation(sNativeSceneProgram, "healSeams");
    GLint locMBMode = glGetUniformLocation(sNativeSceneProgram, "masterBrightMode");
    GLint locMBFac = glGetUniformLocation(sNativeSceneProgram, "masterBrightFactor");
    GLint locKeepA = glGetUniformLocation(sNativeSceneProgram, "keepAlpha");
    if (locTex >= 0) glUniform1i(locTex, 0);
    if (locArea >= 0) glUniform1f(locArea, 0.0f);
    if (locVMin >= 0) glUniform1f(locVMin, vMin);
    if (locVSpan >= 0) glUniform1f(locVSpan, vSpan);
    if (locHeal >= 0) glUniform1f(locHeal, 0.0f);
    if (locMBMode >= 0) glUniform1f(locMBMode, (float)mbMode);
    if (locMBFac >= 0) glUniform1f(locMBFac, mbFactor);
    if (locKeepA >= 0) glUniform1f(locKeepA, 0.0f);
    GLint locCap = glGetUniformLocation(sNativeSceneProgram, "edgeCapMode");
    if (locCap >= 0) glUniform1f(locCap, 0.0f);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad + 3);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void PresentSubRectWithProgram(GLuint tex,
    float u0, float u1, float vMin, float vSpan,
    int vx, int vy, int vw, int vh, int mbMode, float mbFactor)
{
    const float quad[] = {
        -1,-1,0, u0,0,  -1,1,0, u0,1,  1,-1,0, u1,0,
         1,-1,0, u1,0,   1,1,0, u1,1, -1,1,0, u0,1,
    };
    glViewport(vx, vy, vw, vh);
    if (sPresLocVMin >= 0) glUniform1f(sPresLocVMin, vMin);
    if (sPresLocVSpan >= 0) glUniform1f(sPresLocVSpan, vSpan);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad + 3);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void PresentBattleBgWings(GLuint bg3Tex, float stageVMin, float stageVSpan, int mbMode, float mbFactor)
{
    /* Single state-bind for all 6 wing bands — zero redundant glGetUniformLocation / glBindTexture! */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glUseProgram(sNativeSceneProgram);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, bg3Tex);
    EnsurePresentationUniforms();
    if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
    if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, 256.0f, 144.0f);
    if (sPresLocOut >= 0) glUniform2f(sPresLocOut, 96.0f, 240.0f);
    if (sPresLocArea >= 0) glUniform1f(sPresLocArea, 0.0f);
    if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, 0.0f);
    if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)mbMode);
    if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, mbFactor);
    if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 0.0f);
    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);

    /* Seamless 1-texel horizontal edge extension:
     * Left wing extends exact left-edge scanlines (u=0.004); right wing extends exact right-edge scanlines (u=0.999). */
    PresentSubRectWithProgram(bg3Tex, 0.004f, 0.004f, stageVMin, stageVSpan,   0, 124, 108, 420, mbMode, mbFactor);
    PresentSubRectWithProgram(bg3Tex, 0.999f, 0.999f, stageVMin, stageVSpan, 852, 124, 108, 420, mbMode, mbFactor);
}

static void PresentObjHealthbarCaps(GLuint objTex, float stageVMin, float stageVSpan, int mbMode, float mbFactor)
{
    static const float quad[] = {
        -1,-1,0, 0,0, -1,1,0, 0,1, 1,-1,0, 1,0,
         1,-1,0, 1,0,  1,1,0, 1,1, -1,1,0, 0,1,
    };
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glUseProgram(sNativeSceneProgram);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, objTex);
    EnsurePresentationUniforms();
    if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
    if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, 256.0f, 144.0f);
    if (sPresLocArea >= 0) glUniform1f(sPresLocArea, 0.0f);
    if (sPresLocVMin >= 0) glUniform1f(sPresLocVMin, stageVMin);
    if (sPresLocVSpan >= 0) glUniform1f(sPresLocVSpan, stageVSpan);
    if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, 0.0f);
    if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)mbMode);
    if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, mbFactor);
    if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 1.0f);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), quad + 3);
    /* Exact 10px official Platinum end-caps flush with center stage (1px overlap eliminates VitaGL odd-width seam) */
    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 1.0f);
    glViewport(97, 124, 11, 420);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 2.0f);
    glViewport(853, 124, 10, 420);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
    glDisable(GL_BLEND);
}

static void PresentDirect2DLayer(GLuint tex, bool topHalf, int mbMode, float mbFactor)
{
    PresentQuadWithProgram(tex, 256.0f, 192.0f,
        VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y,
        VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height, false,
        topHalf ? 0.5f : 0.0f, 0.5f, false, mbMode, mbFactor, true, false);
}

static void PresentNativeScene(bool nearestProbe=false, bool wide=false)
{
    const bool useWide = wide && !nearestProbe && sNativeSceneWideTexture != 0;
    if (useWide) {
        PresentQuadWithProgram(sNativeSceneWideTexture, 340.0f, 192.0f,
            0, 0, 960, 544, sNativeAreaScaling && !nearestProbe,
            0.0f, 1.0f, false, 0, 0.0f, false, false);
    } else {
        /* Pure black side margins for 4:3 screens so fade-to-black transitions
         * never show bright grey bars or bevel lines. */
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        PresentQuadWithProgram(sNativeSceneTexture, 256.0f, 192.0f,
            VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y,
            VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height, sNativeAreaScaling && !nearestProbe,
            0.0f, 1.0f, false, 0, 0.0f, false, false);
    }
}

static void ProbeNativeComposition()
{
    // Probe only the final color copy. Game composition is checked separately
    // against the original shader; no game assets are used in this canary.
    std::vector<unsigned char> source(256*192*4);
    for (unsigned y=0; y<192; ++y) for (unsigned x=0; x<256; ++x) {
        unsigned o=(y*256+x)*4;
        source[o]=x; source[o+1]=y; source[o+2]=(x^y)&255; source[o+3]=255;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,sNativeSceneTexture);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,source.data());
    PresentNativeScene(true);
    glFinish();
    std::vector<unsigned char> output(960*544*4);
    glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
    SDL_Delay(2);
    glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
    unsigned mismatches=0, samples=0;
    for (unsigned y=0; y<540; ++y) for (unsigned x=0; x<720; ++x) {
        // Exact source-boundary ties can be rounded either way by a sampler.
        // Check every other pixel against the expected nearest DS texel.
        unsigned xn=(2*x+1)*256, yn=(2*y+1)*192;
        if (xn%1440==0 || yn%1080==0) continue;
        unsigned so=((yn/1080)*256+xn/1440)*4;
        unsigned dest=((y+2)*960+x+120)*4;
        bool bad=false;
        for (unsigned c=0; c<4; ++c)
            if (std::abs(int(source[so+c])-int(output[dest+c]))>1) bad=true;
        mismatches+=bad; ++samples;
    }
    unsigned error=glGetError();
    FILE *report=fopen("native-composition-probe.json","w");
    if (report) {
        fprintf(report,"{\"samples\":%u,\"mismatches\":%u,\"glError\":%u}\n",samples,mismatches,error);
        fclose(report);
    }
    fprintf(stderr,"[native composition] copy probe %u/%u mismatches, GL=%u\n",mismatches,samples,error);
    if (mismatches || error) Vitanum_Fatal("Native composition copy probe failed");
    if(sNativeAreaScaling) {
        PresentNativeScene();glFinish();
        glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,output.data());SDL_Delay(2);
        glReadPixels(0,0,960,544,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
        mismatches=0;samples=0;
        for(unsigned y=0;y<540;++y)for(unsigned x=0;x<720;++x) {
            VitanumPresentationAxis ax,ay;
            Vitanum_PresentationAxis(256,720,x,&ax);Vitanum_PresentationAxis(192,540,y,&ay);
            unsigned dst=((y+2)*960+x+120)*4;bool bad=false;
            for(unsigned c=0;c<4;++c) {
                auto channel=Vitanum_PresentationChannel(ax,ay,
                    source[(ay.first*256+ax.first)*4+c],source[(ay.first*256+ax.second)*4+c],
                    source[(ay.second*256+ax.first)*4+c],source[(ay.second*256+ax.second)*4+c]);
                if(std::abs(int(channel)-int(output[dst+c]))>1)bad=true;
            }
            mismatches+=bad;++samples;
        }
        error=glGetError();report=fopen("area-scaling-probe.json","w");
        if(report){fprintf(report,"{\"samples\":%u,\"mismatches\":%u,\"glError\":%u}\n",samples,mismatches,error);fclose(report);}
        fprintf(stderr,"[area scaling] probe %u/%u mismatches, GL=%u\n",mismatches,samples,error);
        if(mismatches || error)Vitanum_Fatal("Area scaling probe failed");
    }
}

static void InitializeNativeComposition()
{
    FILE *flag=fopen("native-composition.enabled","rb");
    bool native=true;if(flag)fclose(flag);
    flag=fopen("native-area-scaling.enabled","rb");
    sNativeAreaScaling=flag!=nullptr;if(flag)fclose(flag);
    if (!native && !sNativeAreaScaling) return;
    GLuint vertex=glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fragment=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    const char *vs="void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, out float4 p : POSITION, out float2 uv : TEXCOORD0) { p=float4(position.xy,0,1); uv=texCoord; }";
    const char *fs=SIM::PresentationFragmentShader;
    sNativeSceneProgram=glCreateProgram();
    if (!CompileNativeShader(vertex,vs) || !CompileNativeShader(fragment,fs)
        || !LinkNativeProgram(sNativeSceneProgram,vertex,fragment))
        Vitanum_Fatal("Native composition copy shader failed");
    glDeleteShader(vertex); glDeleteShader(fragment);
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1,&sNativeSceneTexture);
    glBindTexture(GL_TEXTURE_2D,sNativeSceneTexture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,256,192,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1,&sNativeSceneFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER,sNativeSceneFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sNativeSceneTexture,0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        Vitanum_Fatal("Native composition framebuffer incomplete");
    if (FILE *probe = fopen("native-composition-probe.enabled", "rb")) {
        fclose(probe);
        ProbeNativeComposition();
    }
    sNativeComposition=true;
    Vitanum_Log(sNativeAreaScaling ? "QA area scaling ON: original 256x192 color to fixed center"
        : "native composition ON: 256x192, then nearest color upscale to fixed center");
}
