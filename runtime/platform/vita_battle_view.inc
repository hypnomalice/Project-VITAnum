/* Upload only changed CPU battle/menu cards + 960x544 Platinum Battle Dock. */
#include "battle_controls.h"
#include "bag_controls.h"
#include "menu_controls.h"
static GLuint sBattleSideTexture,sBattleSideProgram;
static GLuint sBattleDockTexture;
static unsigned sBattleSideRevision,sBattleDockRevision;
static unsigned sSideSource;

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

static void DrawBattleDockOverlay(const VitanumBattleControls *view, bool blendAlpha) {
    GLint unit,binding;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
    EnsureBattleUiProgram();
    if (!sBattleDockTexture) {
        glGenTextures(1,&sBattleDockTexture);
        glBindTexture(GL_TEXTURE_2D,sBattleDockTexture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,0,GL_RGBA,GL_UNSIGNED_BYTE,view->dockPixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        sBattleDockRevision=view->revision;
    } else {
        glBindTexture(GL_TEXTURE_2D,sBattleDockTexture);
        if (sBattleDockRevision!=view->revision) {
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,view->dockPixels);
            sBattleDockRevision=view->revision;
        }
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

static void PresentBattleSplitScreen() {
    const VitanumBattleControls *view=Vitanum_BattleControls();
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glBindRenderbuffer(GL_RENDERBUFFER,0);
    glViewport(0,0,960,544);
    glClearColor(0x25/255.0f,0x2C/255.0f,0x28/255.0f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    /* Option A: Full-bleed 960x540 unstretched Battle Stage (256x144 * 3.75x = exact 16:9, 0% stretch!). */
    PresentQuadWithProgram(sNativeSceneTexture,256.0f,144.0f,
        0,4,960,540,sNativeAreaScaling,0.25f,0.75f,false,0,0.0f,false,false);
    /* Overlay Bottom Command Dock (960x122, OpenGL y=0..121 = bottom 422..543). */
    if (!view->mode || !view->lifetime) {
        /* State A: Unstretched 2.25x Platinum dialogue box (576x108) centered on sleek dark dock */
        glEnable(GL_SCISSOR_TEST);
        glScissor(0,0,960,122);
        glClearColor(0x25/255.0f,0x2C/255.0f,0x28/255.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(0,119,960,3);
        glClearColor(0x11/255.0f,0x15/255.0f,0x13/255.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(12,7,936,108);
        glClearColor(0x5A/255.0f,0x48/255.0f,0x34/255.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(15,10,930,102);
        glClearColor(0xF8/255.0f,0xF6/255.0f,0xEE/255.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        /* 256x48 at exact 2.0x = 512x96 (0% stretch!) centered cleanly inside cream box */
        PresentQuadWithProgram(sNativeSceneTexture,256.0f,48.0f,
            224,13,512,96,sNativeAreaScaling,0.0f,0.25f,false,0,0.0f,false,false);
    } else if (view->mode==VITANUM_BATTLE_ACTIONS) {
        /* State B: Left unstretched 1.875x dialogue (480x90) inside cream box + Right 444x102 buttons */
        glEnable(GL_SCISSOR_TEST);
        glScissor(12,10,480,102);
        glClearColor(0xF8/255.0f,0xF6/255.0f,0xEE/255.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        PresentQuadWithProgram(sNativeSceneTexture,256.0f,48.0f,
            12,16,480,90,sNativeAreaScaling,0.0f,0.25f,false,0,0.0f,false,false);
        DrawBattleDockOverlay(view,true);
    } else {
        /* State C / D: 1x4 Move Strip + Live Move Info Bar, or Targets / Choices */
        DrawBattleDockOverlay(view,false);
    }
}

static void DrawBattleColumns() {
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
