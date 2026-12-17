/* Upload only changed CPU battle/menu cards + 960x544 Platinum Battle Dock. */
#include <math.h>
#include "battle_controls.h"
#include "bag_controls.h"
#include "menu_controls.h"
static GLuint sBattleSideTexture,sBattleSideProgram;
static GLuint sBattleDockTextures[3];
static int sBattleDockTexIdx;
static GLuint sBattlePartyTexture;
static GLuint sBattleFloorTexture;
static GLuint sBattleOrbitTextures[3],sBattleOrbitProgram;
static int sBattleOrbitTexIdx;
static GLint sOrbitLocTex=-1;
static unsigned sBattleSideRevision,sBattleDockRevision,sBattlePartyRevision,sBattleFloorRevision,sBattleOrbitRevision;
static unsigned sSideSource;
static void FastBlitBattleQuad(GLuint tex, int vx, int vy, int vw, int vh,
    float u0, float u1, float v0, float v1, bool blendAlpha);

static void EnsureBattleOrbitProgram() {
    if (sBattleOrbitProgram) return;
    GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    /* Single batched draw call for all 4 orbiting cards: pos.xyz, uv.xy, opacity in TEXCOORD1.x!
     * Zero per-card glTexParameteri mutations, zero stack-quad aliasing, zero VitaGL flicker! */
    const char *vertex=
        "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, float alpha : TEXCOORD1,\n"
        "          out float4 p : POSITION, out float2 uv : TEXCOORD0, out float a : TEXCOORD1) {\n"
        "    p = float4(position.xy, 0, 1);\n"
        "    uv = texCoord;\n"
        "    a = alpha;\n"
        "}\n";
    const char *fragment=
        "sampler2D cardTex;\n"
        "float4 main(float2 uv : TEXCOORD0, float a : TEXCOORD1) : COLOR0 {\n"
        "    float4 c = tex2D(cardTex, uv);\n"
        "    return float4(c.rgb, c.a * a);\n"
        "}\n";
    sBattleOrbitProgram=glCreateProgram();
    if (!CompileNativeShader(vs,vertex) || !CompileNativeShader(fs,fragment) || !LinkNativeProgram(sBattleOrbitProgram,vs,fs))
        Vitanum_Fatal("Battle orbit shader failed");
    glDeleteShader(vs);glDeleteShader(fs);
    sOrbitLocTex=glGetUniformLocation(sBattleOrbitProgram,"cardTex");
}

static GLuint sBattleFloorFadeProgram;
static GLint sFloorFadeLocTex=-1;
static int sBattleFloorOrigPeak;

static void EnsureBattleFloorFadeProgram() {
    if (sBattleFloorFadeProgram) return;
    GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    const char *vertex=
        "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, float bright : TEXCOORD1,\n"
        "          out float4 p : POSITION, out float2 uv : TEXCOORD0, out float b : TEXCOORD1) {\n"
        "    p = float4(position.xy, 0, 1);\n"
        "    uv = texCoord;\n"
        "    b = bright;\n"
        "}\n";
    const char *fragment=
        "sampler2D cardTex;\n"
        "float4 main(float2 uv : TEXCOORD0, float b : TEXCOORD1) : COLOR0 {\n"
        "    float4 c = tex2D(cardTex, uv);\n"
        "    return float4(c.rgb * b, c.a);\n"
        "}\n";
    sBattleFloorFadeProgram=glCreateProgram();
    if (!CompileNativeShader(vs,vertex) || !CompileNativeShader(fs,fragment) || !LinkNativeProgram(sBattleFloorFadeProgram,vs,fs))
        Vitanum_Fatal("Battle floor fade shader failed");
    glDeleteShader(vs);glDeleteShader(fs);
    sFloorFadeLocTex=glGetUniformLocation(sBattleFloorFadeProgram,"cardTex");
}

static int SampleBattleBgPalPeak() {
    const u16 *bgPltt = (const u16 *)HW_BG_PLTT;
    int peak = 0;
    /* Terrain_LoadResources loads the live terrain palette at BG palette slot 7 (entries 113..127) */
    for (int i = 1; i < 16; ++i) {
        u16 c = bgPltt[7 * 16 + i];
        int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        if (r > peak) peak = r;
        if (g > peak) peak = g;
        if (b > peak) peak = b;
    }
    return peak;
}

static void DrawBattlePlayerFloor(const VitanumBattleControls *view, int mbMode, float mbFactor) {
    if (!view->playerFloorActive || !view->playerFloorRevision) return;
    if (!sBattleFloorTexture) {
        glGenTextures(1,&sBattleFloorTexture);
        glBindTexture(GL_TEXTURE_2D,sBattleFloorTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,VITANUM_FLOOR_W,VITANUM_FLOOR_H,0,GL_RGBA,GL_UNSIGNED_BYTE,view->playerFloorPixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        sBattleFloorRevision=view->playerFloorRevision;
        sBattleFloorOrigPeak=0;
    } else if (sBattleFloorRevision!=view->playerFloorRevision) {
        glBindTexture(GL_TEXTURE_2D,sBattleFloorTexture);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,VITANUM_FLOOR_W,VITANUM_FLOOR_H,GL_RGBA,GL_UNSIGNED_BYTE,view->playerFloorPixels);
        sBattleFloorRevision=view->playerFloorRevision;
        sBattleFloorOrigPeak=0;
    }
    int curPeak = SampleBattleBgPalPeak();
    if (curPeak > sBattleFloorOrigPeak) sBattleFloorOrigPeak = curPeak;
    float bright = (sBattleFloorOrigPeak > 0) ? ((float)curPeak / (float)sBattleFloorOrigPeak) : 1.0f;
    if (bright > 1.0f) bright = 1.0f;
    /* When battle palette fades to black (battle end / transition), fade the player grass in exact lockstep! */
    if (sBattleFloorOrigPeak > 0 && bright < 0.03f) return;
    /* Complete rounded widescreen player floor oval positioned cleanly below the player battler,
     * scissored above the 124px lower banner so its lower rim tucks behind the UI! */
    glEnable(GL_SCISSOR_TEST);
    glScissor(0,124,960,420);
    int fx = -16 + view->playerFloorOffsetX;
    if (fx < 960 && fx + 616 > 0) {
        if (bright >= 0.97f) {
            FastBlitBattleQuad(sBattleFloorTexture, fx, 44, 616, 136,
                0.0f, 1.0f, 0.0f, 1.0f, true);
        } else {
            EnsureBattleFloorFadeProgram();
            static float sFloorQuad[36];
            const float q[36] = {
                -1,-1,0, 0,0,bright,  -1,1,0, 0,1,bright,  1,-1,0, 1,0,bright,
                 1,-1,0, 1,0,bright,  -1,1,0, 0,1,bright,  1, 1,0, 1,1,bright
            };
            memcpy(sFloorQuad, q, sizeof(q));
            glViewport(fx, 44, 616, 136);
            glUseProgram(sBattleFloorFadeProgram);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sBattleFloorTexture);
            if (sFloorFadeLocTex >= 0) glUniform1i(sFloorFadeLocTex, 0);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), sFloorQuad);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 6*sizeof(float), sFloorQuad+3);
            glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 6*sizeof(float), sFloorQuad+5);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisableVertexAttribArray(2);
            glDisable(GL_BLEND);
            glViewport(0, 0, 960, 544);
        }
    }
    glDisable(GL_SCISSOR_TEST);
}

static void DrawBattleOrbitCarousel(const VitanumBattleControls *view) {
    if (!view->orbitCardMask) return;
    EnsureBattleOrbitProgram();
    glActiveTexture(GL_TEXTURE0);
    if (!sBattleOrbitTextures[0]) {
        glGenTextures(3,sBattleOrbitTextures);
        for (int k=0;k<3;++k) {
            glBindTexture(GL_TEXTURE_2D,sBattleOrbitTextures[k]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,VITANUM_ORBIT_CARD_W,VITANUM_ORBIT_CARD_H*4,0,
                GL_RGBA,GL_UNSIGNED_BYTE,view->orbitCardPixels);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        sBattleOrbitTexIdx=0;
        sBattleOrbitRevision=view->orbitRevision;
    } else if (sBattleOrbitRevision!=view->orbitRevision) {
        /* 3-slot ring buffer matching vglSetDisplayBufferCount(3): never overwrite in-flight VRAM! */
        sBattleOrbitTexIdx=(sBattleOrbitTexIdx+1)%3;
        glBindTexture(GL_TEXTURE_2D,sBattleOrbitTextures[sBattleOrbitTexIdx]);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,VITANUM_ORBIT_CARD_W,VITANUM_ORBIT_CARD_H*4,
            GL_RGBA,GL_UNSIGNED_BYTE,view->orbitCardPixels);
        sBattleOrbitRevision=view->orbitRevision;
    } else {
        glBindTexture(GL_TEXTURE_2D,sBattleOrbitTextures[sBattleOrbitTexIdx]);
    }

    /* Smooth 260ms smootherstep orbit animation (no frame-0 snap!) */
    static unsigned sLastMode=0, sTargetFocus=0, sAnimStartMs=0;
    static float sStartIdx=0.0f, sCurIdx=0.0f;
    unsigned now=SDL_GetTicks();
    if (view->mode!=sLastMode) {
        sLastMode=view->mode;
        sTargetFocus=view->focus;
        sStartIdx=(float)view->focus;
        sCurIdx=(float)view->focus;
        sAnimStartMs=0;
    } else if (view->focus!=sTargetFocus) {
        sStartIdx=sCurIdx;
        float diff=(float)view->focus - sStartIdx;
        while (diff>2.0f) diff-=4.0f;
        while (diff<-2.0f) diff+=4.0f;
        sTargetFocus=view->focus;
        sStartIdx=(float)view->focus - diff;
        sAnimStartMs=now ? now : 1u;
    }
    float t=1.0f;
    if (sAnimStartMs) {
        t=(now >= sAnimStartMs) ? ((float)(now - sAnimStartMs) / 260.0f) : 0.0f;
        if (t>=1.0f) { t=1.0f; sAnimStartMs=0; }
    }
    float ease=t*t*t*(t*(6.0f*t-15.0f)+10.0f);
    sCurIdx=sStartIdx + ((float)sTargetFocus - sStartIdx)*ease;

    struct OrbitCardDraw { int idx; float d, cx, cy, w, h, opacity; };
    OrbitCardDraw cards[4];
    int count=0;
    const float kHalfPi=1.57079632679f;
    for (int i=0;i<4;++i) {
        if (!(view->orbitCardMask & (1u<<i))) continue;
        float rel=(float)i - sCurIdx;
        float a=rel*kHalfPi + kHalfPi;
        float d=(sinf(a)+1.0f)*0.5f;
        float d2=d*d, d4=d2*d2, d5=d4*d;
        OrbitCardDraw &c=cards[count++];
        c.idx=i; c.d=d;
        c.cx=732.0f + 160.0f*cosf(a);
        c.cy=432.0f + 60.0f*d5;
        c.w=172.0f + 196.0f*d2;
        c.h=48.0f + 48.0f*d2;
        c.opacity=0.46f + 0.54f*d;
    }
    /* Sort back-to-front by depth d */
    for (int i=0;i<count;++i) {
        for (int j=i+1;j<count;++j) {
            if (cards[j].d < cards[i].d) { OrbitCardDraw tmp=cards[i]; cards[i]=cards[j]; cards[j]=tmp; }
        }
    }

    /* Build all 4 quads into one static vertex buffer and emit ONE single glDrawArrays call! */
    static float sOrbitVerts[4 * 6 * 6];
    float *vp = sOrbitVerts;
    for (int i=0;i<count;++i) {
        const OrbitCardDraw &c=cards[i];
        float x0=floorf(c.cx - c.w*0.5f + 0.5f);
        float x1=x0 + floorf(c.w + 0.5f);
        float topY=floorf(c.cy - c.h*0.5f + 0.5f);
        float y1=544.0f - topY;
        float y0=y1 - floorf(c.h + 0.5f);
        float nx0=(x0 / 480.0f) - 1.0f;
        float nx1=(x1 / 480.0f) - 1.0f;
        float ny0=(y0 / 272.0f) - 1.0f;
        float ny1=(y1 / 272.0f) - 1.0f;
        float v0 = c.idx * 0.25f;
        float v1 = v0 + 0.25f;
        float op = c.opacity;
        const float tri[36] = {
            nx0,ny0,0, 0,v1,op,  nx0,ny1,0, 0,v0,op,  nx1,ny0,0, 1,v1,op,
            nx1,ny0,0, 1,v1,op,  nx0,ny1,0, 0,v0,op,  nx1,ny1,0, 1,v0,op
        };
        memcpy(vp, tri, sizeof(tri));
        vp += 36;
    }

    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glViewport(0,0,960,544);
    glUseProgram(sBattleOrbitProgram);
    if (sOrbitLocTex>=0) glUniform1i(sOrbitLocTex,0);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glScissor(516,0,432,124);

    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glEnableVertexAttribArray(2);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),sOrbitVerts);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,6*sizeof(float),sOrbitVerts+3);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,6*sizeof(float),sOrbitVerts+5);
    glDrawArrays(GL_TRIANGLES,0,count*6);
    glDisableVertexAttribArray(2);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
}

static void EnsureBattleUiProgram() {
    if (sBattleSideProgram) return;
    GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    const char *vertex="void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, out float4 p : POSITION, out float2 uv : TEXCOORD0) { p=float4(position.xy,0,1); uv=texCoord; }";
    const char *fragment="sampler2D sideTexture; float4 main(float2 uv : TEXCOORD0) : COLOR0 { return tex2D(sideTexture,uv); }";
    sBattleSideProgram=glCreateProgram();
    if (!CompileNativeShader(vs,vertex) || !CompileNativeShader(fs,fragment) || !LinkNativeProgram(sBattleSideProgram,vs,fs))
        Vitanum_Fatal("Battle UI shader failed");
    glDeleteShader(vs);glDeleteShader(fs);
}

static GLuint EnsureOpacityBlitProgram()
{
    static GLuint program;
    if (program) return program;
    const char *vertex = "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, out float4 p : POSITION, out float2 uv : TEXCOORD0) { p=float4(position.xy,0,1); uv=texCoord; }";
    const char *fragment = "sampler2D sideTexture; float opacity; float4 main(float2 uv : TEXCOORD0) : COLOR0 { float4 c=tex2D(sideTexture,uv); c.a*=opacity; return c; }";
    GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    program = glCreateProgram();
    if (!CompileNativeShader(vs, vertex) || !CompileNativeShader(fs, fragment) || !LinkNativeProgram(program, vs, fs))
        Vitanum_Fatal("Layer opacity shader failed");
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

/* Ultra-fast 1-fetch SGX543 blit (ZERO discard, ZERO branches, 100% GPU occupancy!)
 * Replaces the heavy 106-line presentation_vita.glsl uber-shader across all 6-8 battle layers! */
static void FastBlitTexturedTriangles(GLuint tex, int vx, int vy, int vw, int vh,
    const float *vertices, GLsizei vertexCount, bool blendAlpha, GLuint framebuffer = 0, float opacity = 1.0f)
{
    EnsureBattleUiProgram();
    static GLint sFastLocTex = -2;
    if (sFastLocTex == -2) sFastLocTex = glGetUniformLocation(sBattleSideProgram, "sideTexture");
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(vx, vy, vw, vh);
    if (opacity < 1.0f) {
        const GLuint program = EnsureOpacityBlitProgram();
        static const GLint textureLocation = glGetUniformLocation(program, "sideTexture");
        static const GLint opacityLocation = glGetUniformLocation(program, "opacity");
        glUseProgram(program);
        glUniform1i(textureLocation, 0);
        glUniform1f(opacityLocation, opacity);
    } else {
        glUseProgram(sBattleSideProgram);
        if (sFastLocTex >= 0) glUniform1i(sFastLocTex, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    if (blendAlpha) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
    else { glDisable(GL_BLEND); }
    glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), vertices);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), vertices + 3);
    glDrawArrays(GL_TRIANGLES, 0, vertexCount);
    if (blendAlpha) glDisable(GL_BLEND);
}

static void FastBlitBattleQuad(GLuint tex, int vx, int vy, int vw, int vh,
    float u0, float u1, float v0, float v1, bool blendAlpha)
{
    const float quad[] = {
        -1,-1,0, u0,v0,  -1,1,0, u0,v1,  1,-1,0, u1,v0,
         1,-1,0, u1,v0,  -1,1,0, u0,v1,  1, 1,0, u1,v1
    };
    FastBlitTexturedTriangles(tex, vx, vy, vw, vh, quad, 6, blendAlpha);
}

static GLuint sBattleSubmenuTextures[3];
static int sBattleSubmenuTexIdx;
static unsigned sBattleSubmenuRevision;

static void DrawBattleSubmenuFullscreen(const VitanumBattleSubmenu *sub) {
    if (!sub || !sub->pixels) return;
    glActiveTexture(GL_TEXTURE0);
    if (!sBattleSubmenuTextures[0]) {
        glGenTextures(3, sBattleSubmenuTextures);
        for (int k = 0; k < 3; ++k) {
            glBindTexture(GL_TEXTURE_2D, sBattleSubmenuTextures[k]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H,
                0, GL_RGBA, GL_UNSIGNED_BYTE, sub->pixels);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        sBattleSubmenuTexIdx = 0;
        sBattleSubmenuRevision = sub->revision;
    } else if (sBattleSubmenuRevision != sub->revision) {
        sBattleSubmenuTexIdx = (sBattleSubmenuTexIdx + 1) % 3;
        glBindTexture(GL_TEXTURE_2D, sBattleSubmenuTextures[sBattleSubmenuTexIdx]);
        if (void *texPtr = vglGetTexDataPointer(GL_TEXTURE_2D)) {
            memcpy(texPtr, sub->pixels, (size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H * 4u);
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H,
                GL_RGBA, GL_UNSIGNED_BYTE, sub->pixels);
        }
        sBattleSubmenuRevision = sub->revision;
    }
    /* Note: v=1 at bottom, v=0 at top because CPU buffer row 0 is top of screen */
    FastBlitBattleQuad(sBattleSubmenuTextures[sBattleSubmenuTexIdx],
        0, 0, 960, 544, 0.0f, 1.0f, 1.0f, 0.0f, false);
}

static void DrawBattleDockOverlay(const VitanumBattleControls *view, bool blendAlpha) {
    GLint unit,binding;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
    EnsureBattleUiProgram();
    if (!sBattleDockTextures[0]) {
        glGenTextures(3,sBattleDockTextures);
        for (int k=0;k<3;++k) {
            glBindTexture(GL_TEXTURE_2D,sBattleDockTextures[k]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,0,GL_RGBA,GL_UNSIGNED_BYTE,view->dockPixels);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
        sBattleDockTexIdx=0;
        sBattleDockRevision=view->revision;
    } else if (sBattleDockRevision!=view->revision) {
        /* 3-slot ring buffer matching vglSetDisplayBufferCount(3): never overwrite in-flight VRAM! */
        sBattleDockTexIdx=(sBattleDockTexIdx+1)%3;
        glBindTexture(GL_TEXTURE_2D,sBattleDockTextures[sBattleDockTexIdx]);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,view->dockPixels);
        sBattleDockRevision=view->revision;
    } else {
        glBindTexture(GL_TEXTURE_2D,sBattleDockTextures[sBattleDockTexIdx]);
    }
    glUseProgram(sBattleSideProgram);
    glUniform1i(glGetUniformLocation(sBattleSideProgram,"sideTexture"),0);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    if (blendAlpha) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
    const float quad[]={
        -1,-1,0, 0,1,  -1,1,0, 0,0,  1,-1,0, 1,1,
         1,-1,0, 1,1,  -1,1,0, 0,0,  1, 1,0, 1,0
    };
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glViewport(0,0,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glDisableVertexAttribArray(2);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,5*sizeof(float),quad);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,5*sizeof(float),quad+3);
    glDrawArrays(GL_TRIANGLES,0,6);
    if (blendAlpha) glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D,binding);glActiveTexture(unit);
    glUseProgram(g2shaderProgramID);
}

static void DrawBattlePartyBar(const VitanumBattleControls *view) {
    if (!view->partyRevision) return;
    GLint unit,binding;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
    EnsureBattleUiProgram();
    if (!sBattlePartyTexture) {
        glGenTextures(1,&sBattlePartyTexture);
        glBindTexture(GL_TEXTURE_2D,sBattlePartyTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,0,GL_RGBA,GL_UNSIGNED_BYTE,view->partyPixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        sBattlePartyRevision=view->partyRevision;
    } else {
        glBindTexture(GL_TEXTURE_2D,sBattlePartyTexture);
        if (sBattlePartyRevision!=view->partyRevision) {
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,GL_RGBA,GL_UNSIGNED_BYTE,view->partyPixels);
            sBattlePartyRevision=view->partyRevision;
        }
    }
    glUseProgram(sBattleSideProgram);
    glUniform1i(glGetUniformLocation(sBattleSideProgram,"sideTexture"),0);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    const float quad[]={
        -1,-1,0, 0,1,  -1,1,0, 0,0,  1,-1,0, 1,1,
         1,-1,0, 1,1,  -1,1,0, 0,0,  1, 1,0, 1,0
    };
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    /* Right beside the 9px capped player's HP bar on the right extended background wing */
    glViewport(868,136,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H);
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glDisableVertexAttribArray(2);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,5*sizeof(float),quad);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,5*sizeof(float),quad+3);
    glDrawArrays(GL_TRIANGLES,0,6);
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D,binding);glActiveTexture(unit);
    glUseProgram(g2shaderProgramID);
}

static void PresentBattleSplitScreen() {
    const VitanumBattleControls *view=Vitanum_BattleControls();
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glBindRenderbuffer(GL_RENDERBUFFER,0);
    glViewport(0,0,960,544);
    glClearColor(0x1C/255.0f,0x20/255.0f,0x24/255.0f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    /* Seamless 16:9 extended battle wings + crisp unstretched 746x420 center stage above 124px dock */
    PresentBattleBgWings(sNativeSceneTexture,0.25f,0.75f,0,0.0f);
    PresentQuadWithProgram(sNativeSceneTexture,256.0f,144.0f,
        107,124,746,420,sNativeAreaScaling,0.25f,0.75f,false,0,0.0f,false,false);
    if (view->mode && view->lifetime) DrawBattlePartyBar(view);
    /* Matching Platinum Battle Windows in bottom y=0..123 */
    if (!view->mode || !view->lifetime) {
        PresentQuadWithProgram(sNativeSceneTexture,256.0f,48.0f,
            180,6,600,112,sNativeAreaScaling,0.0f,0.25f,false,0,0.0f,true,false);
    } else if (view->mode==VITANUM_BATTLE_ACTIONS) {
        PresentQuadWithProgram(sNativeSceneTexture,256.0f,48.0f,
            12,5,476,114,sNativeAreaScaling,0.0f,0.25f,false,0,0.0f,true,false);
        DrawBattleDockOverlay(view,true);
    } else {
        DrawBattleDockOverlay(view,true);
    }
}

static void DrawBattleColumns() {
    if (Vitanum_FieldUIActive() || Vitanum_WideMenu()->kind) return;
    const VitanumBattleControls *view=Vitanum_BattleControls();
    const VitanumBagControls *bag=Vitanum_BagControls();
    const VitanumMenuControls *menu=Vitanum_MenuControls();
    unsigned source=menu->active && menu->lifetime?3:bag->active && bag->lifetime?1:2;
    /* In 960x544 battle dock mode, PresentBattleSplitScreen handles battle UI. */
    if (source==2 && view->dockMode) return;
    if (source==2 && (!view->mode || !view->lifetime)) return;
    const uint32_t *pixels=source==3?menu->pixels:source==1?bag->pixels:view->pixels;
    unsigned revision=source==3?menu->revision:source==1?bag->revision:view->revision;
    GLint unit,binding;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
    EnsureBattleUiProgram();
    if (!sBattleSideTexture) {
        glGenTextures(1,&sBattleSideTexture);
        glBindTexture(GL_TEXTURE_2D,sBattleSideTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,240,544,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        sBattleSideRevision=revision;sSideSource=source;
    }
    glBindTexture(GL_TEXTURE_2D,sBattleSideTexture);
    if (sBattleSideRevision!=revision || sSideSource!=source) {
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,240,544,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        sBattleSideRevision=revision;sSideSource=source;
    }
    glUseProgram(sBattleSideProgram);
    glUniform1i(glGetUniformLocation(sBattleSideProgram,"sideTexture"),0);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    glBindVertexArray(g2vertexArray);glBindBuffer(GL_ARRAY_BUFFER,g2vertexBuffer);
    for (int column=0;column<2;++column) {
        float u=column*0.5f;
        const float quad[]={-1,-1,0,u,1, -1,1,0,u,0, 1,-1,0,u+.5f,1,
            1,-1,0,u+.5f,1, -1,1,0,u,0, 1,1,0,u+.5f,0};
        glViewport(column ? 840 : 0,0,120,544);
        glBufferData(GL_ARRAY_BUFFER,sizeof(quad),quad,GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,5*sizeof(float),nullptr);
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,5*sizeof(float),(void *)(3*sizeof(float)));
        glDrawArrays(GL_TRIANGLES,0,6);
    }
    glBindTexture(GL_TEXTURE_2D,binding);glActiveTexture(unit);
    glUseProgram(g2shaderProgramID);
    glViewport(VITANUM_CENTER_VIEW.x,VITANUM_CENTER_VIEW.y,VITANUM_CENTER_VIEW.width,VITANUM_CENTER_VIEW.height);
}
