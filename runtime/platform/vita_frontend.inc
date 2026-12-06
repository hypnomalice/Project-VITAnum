/* Native presentation around the unchanged original raster and geometry code. */
#include "view.h"
#include "g3_trace_api.h"
#include "menu_controls.h"
#include "battle_controls.h"
#include "first_run_settings.h"

static std::atomic<int> sScreenOverride{-1};
static std::atomic<bool> sNamingScreenActive{false};
static std::atomic<bool> sFirstRunScreenActive{false};
static std::atomic<bool> sDevMenuScreenActive{false};
static std::atomic<bool> sBattleSubmenuScreenActive{false};
static std::atomic<bool> sBattleActive{false};
static std::atomic<bool> sBagScreenActive{false};
static std::atomic<unsigned> sMenuScreens{0};
static std::atomic<const void *> sFieldCamera{nullptr};
static std::atomic<const void *> sActiveCameraPtr{nullptr};
static bool sWidescreenFileFlag;
static unsigned sG3Width = 256;
static unsigned sG3Height = 384;
extern "C" void Vitanum_ResizeG3PolygonIDs(unsigned framebuffer, unsigned width, unsigned height);
static void EnsureG3TargetWidth(unsigned targetWidth);
extern "C" unsigned Vitanum_G3Width(void) { return sG3Width; }
extern "C" unsigned Vitanum_G3Height(void) { return sG3Height; }
extern "C" int Vitanum_WidescreenEnabled(void) {
    return (sWidescreenFileFlag || Vitanum_QoLEnabled(VITANUM_QOL_WIDESCREEN)) ? 1 : 0;
}
extern "C" void Vitanum_SetFieldCamera(const void *cam) {
    sFieldCamera.store(cam);
    if (!cam) sActiveCameraPtr.store(nullptr);
}
extern "C" void Vitanum_OnCameraActivated(const void *cam) {
    sActiveCameraPtr.store(cam);
}
extern "C" int Vitanum_IsFieldCamera(const void *cam) {
    return (cam != nullptr && cam == sFieldCamera.load()) ? 1 : 0;
}
static char sMissingResource[512];
static u64 sNextFrame;
static u32 sRenderFrame;
static bool sSyncPresentation;
static bool sQANoDisplayWait;

static unsigned DebugFrameSlowdown()
{
    if (!Vitanum_QAEnabled()) return 1;
    static unsigned requested=1, effective=1;
    static u64 lastPoll;
    const u64 now=SDL_GetPerformanceCounter(), frequency=SDL_GetPerformanceFrequency();
    if (!lastPoll || now-lastPoll>=frequency/2) {
        lastPoll=now;
        FILE *file=fopen("render-slowdown.txt","r");
        unsigned value=1;
        if (file) { if(fscanf(file,"%u",&value)!=1)value=1; fclose(file); }
        requested=value>=1 && value<=16 && !(value&(value-1)) ? value : 1;
    }
    // Keep the test launcher responsive while inspecting gameplay slowly.
    unsigned value=sDevMenuScreenActive.load() ? 1 : requested;
    if (value!=effective) {
        effective=value;
        sNextFrame=0;
        fprintf(stderr,"[visual test] slowdown=%u; target %.3f display refreshes/s\n",value,60.0/value);
    }
    return effective;
}

static void RefreshPresentationSync()
{
    if (!Vitanum_QAEnabled()) return;
    if (sRenderFrame != 1 && sRenderFrame % 30) return;
    FILE *flag = fopen("sync-present.enabled", "rb");
    bool enabled = flag != nullptr;
    if (flag) fclose(flag);
    if (enabled != sSyncPresentation) {
        sSyncPresentation = enabled;
        Vitanum_Log(enabled ? "presentation synchronization ON" : "presentation synchronization OFF");
    }
    /* Diagnostic only: retain the 60 Hz CPU pacer while measuring whether
     * the emulated display callback adds a second wait. Never active in a
     * player profile, even if a stray flag is present. */
    flag = Vitanum_QAEnabled() ? fopen("qa-no-display-wait.enabled", "rb") : nullptr;
    enabled = flag != nullptr;
    if (flag) fclose(flag);
    if (enabled != sQANoDisplayWait) {
        sQANoDisplayWait = enabled;
        vglWaitVblankStart(!enabled && s_SIM_config.vsyncEnabled ? GL_TRUE : GL_FALSE);
        Vitanum_Log(enabled ? "QA: display callback wait disabled; CPU pacing retained"
            : "QA: configured display callback wait restored");
    }
}

SIM_config_type *SIM_GetConfigPtr() { return &s_SIM_config; }
BOOL SIM_GetScreensSwapped() {
    if (sNamingScreenActive.load() || sFirstRunScreenActive.load() || sDevMenuScreenActive.load()) return TRUE;
    if (sBagScreenActive.load() || sMenuScreens.load()) return FALSE;
    if (sBattleSubmenuScreenActive.load()) return TRUE;
    int overrideValue = sScreenOverride.load();
    return overrideValue < 0 ? s_SIM_config.swapScreens : overrideValue;
}
void SIM_SetScreensSwapped(BOOL swapped) { sScreenOverride.store(!!swapped); }
void Vitanum_SetNamingScreen(int active) {
    if(active)Vitanum_MenuControlsClear(0);
    sNamingScreenActive.store(!!active);
    Vitanum_Log(active ? "naming: original lower-screen keyboard in center" : "naming: restored previous game view");
}
void Vitanum_SetFirstRunScreen(int active) { sFirstRunScreenActive.store(!!active); }
void Vitanum_SetDevMenuScreen(int active) { sDevMenuScreenActive.store(!!active); }
void Vitanum_SetBagScreen(int active) { sBagScreenActive.store(!!active); }
void Vitanum_SetMenuScreen(unsigned kind,int active) {
    if(kind>1)return;
    if(active)sMenuScreens.fetch_or(1u<<kind);
    else sMenuScreens.fetch_and(~(1u<<kind));
}
void Vitanum_SetBattleSubmenuScreen(int active) {
    sBattleSubmenuScreenActive.store(!!active);
    Vitanum_Log(active ? "battle: original submenu focused in center" : "battle: restored original arena view");
}
void Vitanum_SetBattleActive(int active) {
    sBattleActive.store(!!active);
    if (active) Vitanum_BattleControlsSetDockMode(1);
    else Vitanum_BattleControlsClear();
    Vitanum_Log(active ? "battle: 960x544 single-screen layout ON" : "battle: 960x544 single-screen layout OFF");
}
static bool IsBattleSplitFrame() {
    return sBattleActive.load() && !sBattleSubmenuScreenActive.load()
        && !sNamingScreenActive.load() && !sFirstRunScreenActive.load()
        && !sDevMenuScreenActive.load() && !sBagScreenActive.load()
        && sMenuScreens.load() == 0 && !SIM_GetScreensSwapped();
}
u32 SIM_GetInternalResolutionScale() { return 1; }
u32 SIM_GetWindowSizeMode() { return 1; }
u32 SIM_GetSkipIntroMode() { return s_SIM_config.skipIntroMode; }
u32 SIM_GetVsyncEnabled() { return s_SIM_config.vsyncEnabled; }
u32 SIM_GetFrameRateMode() { return SIM_CONFIG_FRAME_RATE_30; }
u32 SIM_GetMonitor() { return 1; }
u32 SIM_GetMonitorCount() { return 1; }
u32 SIM_GetFpsCounterEnabled() { return s_SIM_config.showFps; }
void SIM_RequestSkipIntroMode(u32 mode) {
    s_SIM_config.skipIntroMode = mode <= SIM_CONFIG_SKIP_INTRO_GAME ? mode : SIM_CONFIG_SKIP_INTRO_NONE;
}
void SIM_RequestFpsCounterEnabled(u32 enabled) { s_SIM_config.showFps = !!enabled; }
// Desktop display choices have one valid native value. Keep the configuration
// consistent with the fixed Vita viewport rather than resizing game content.
void SIM_RequestInternalResolutionScale(u32) { s_SIM_config.internalResolutionScale = 1; }
void SIM_RequestWindowSizeMode(u32) { s_SIM_config.windowSizeMode = 1; }
void SIM_RequestMonitor(u32) { s_SIM_config.monitor = 1; }
void SIM_RequestFrameRateMode(u32) { s_SIM_config.frameRateMode = SIM_CONFIG_FRAME_RATE_30; }
void SIM_RequestVsyncEnabled(u32 enabled) {
    s_SIM_config.vsyncEnabled = !!enabled;
    extern uint32_t vsync_interval;
    vsync_interval = (enabled && !sQANoDisplayWait) ? 2u : 0u;
}

const char *SIM_GetMissingResourcePath() {
    return sMissingResource[0] ? sMissingResource : nullptr;
}
void SIM_ShowMissingResourceScreen(const char *path) {
    snprintf(sMissingResource, sizeof(sMissingResource), "%s", path);
    Vitanum_Fatal(sMissingResource);
}

static void DrawScreenQuad() {
    /* Both engines retain their original 256x384 texture space. Select the
     * physical top screen without changing its content or aspect ratio. */
    const float low = SIM_GetScreensSwapped() ? 0.0f : 0.5f;
    const float high = low + 0.5f;
    const G3SIM_Vertex_t quad[6] = {
        {-1, -1, 1, 1, 0, low, 1, 1, 1, 1}, {-1, 1, 1, 1, 0, high, 1, 1, 1, 1},
        {1, -1, 1, 1, 1, low, 1, 1, 1, 1}, {1, -1, 1, 1, 1, low, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, high, 1, 1, 1, 1}, {-1, 1, 1, 1, 0, high, 1, 1, 1, 1},
    };
    glBindVertexArray(g2vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, g2vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(G3SIM_Vertex_t), (void *)offsetof(G3SIM_Vertex_t, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(G3SIM_Vertex_t), (void *)offsetof(G3SIM_Vertex_t, s));
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

#include "vita_depth_probe.inc"
#include "vita_depth_texture_probe.inc"
#include "vita_native_composition.inc"
#include "vita_battle_view.inc"

void *SIM_RenderInit(void *) {
    // The return value reports a resolution fallback, not initialization
    // success. Shader and framebuffer status below validate the actual setup.
    vglSetDisplayBufferCount(3);
    vglInitExtended(0, 960, 544, 32 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_TRUE);
    {
        extern uint32_t vsync_interval;
        vsync_interval = 2; /* Native hardware 30 Hz VSync (2 VBlanks per OLED flip) */
    }
    vglSetupRuntimeShaderCompiler(SHARK_OPT_FAST, 0, 0, 0);
    vglSetSemanticBindingMode(VGL_MODE_GLOBAL);
    s_SIM_config.internalResolutionScale = 1;
    if (FILE *wf = fopen("widescreen.enabled", "rb")) {
        fclose(wf);
        sWidescreenFileFlag = true;
        Vitanum_Log("16:9 widescreen 3D overworld ON (widescreen.enabled)");
    }
    bool lowresG3 = false;
    if (FILE *lf = fopen("g3-lowres.enabled", "rb")) {
        fclose(lf);
        lowresG3 = true;
    }
    if (Vitanum_QAEnabled()) {
        FILE *hires = fopen("g3-hires-2x.enabled", "rb");
        if (hires) {
            fclose(hires);
            s_SIM_config.internalResolutionScale = 2;
            Vitanum_Log("QA G3 2x internal resolution ON (512x384)");
        }
        sG3Width = (Vitanum_WidescreenEnabled() ? 512u : 256u) * s_SIM_config.internalResolutionScale;
        sG3Height = 384u * s_SIM_config.internalResolutionScale;
    } else if (lowresG3) {
        sG3Width = Vitanum_WidescreenEnabled() ? 512u : 256u;
        sG3Height = 384u;
    } else {
        // Exact 2x vertical DS resolution (512x384 per screen, 512x768 total):
        // eliminates 1.33x non-integer pixel swimming in motion while keeping
        // crisp pixel-art charm and staying well within the 33.3ms 30Hz budget.
        sG3Width = 512u;
        sG3Height = 768u;
        Vitanum_Log("2x-vertical 3D rendering ON (512x384 per screen, crisp pixel-area scale)");
    }
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!InitializeGraphics()) Vitanum_Fatal("Original game shader initialization failed; see boot.log");
    // The 3D target is revisited across render passes and virtual VBlanks.
    // Preserve occlusion until the game requests its explicit geometry clear.
    vglSetFramebufferStoreLoadMode(g3FrameBuffer, GL_TRUE, GL_TRUE);
    Vitanum_InitializeG3PolygonIDs(g3FrameBuffer, sG3Width, sG3Height);
    RunDepthContractProbe();
    RunDepthTextureProbe();
    InitializeNativeComposition();
    if (sNativeComposition && sG3Width > 256) EnsureNativeWideTarget();
    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glUseProgram(g3shaderProgramID);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    G3SIM_DrawInit();
    Vitanum_RunG3IDProbe(g3FrameBuffer);
    Vitanum_RunG3EdgeProbe();
    Vitanum_RunG3LayerProbe();
    Vitanum_RunG3SamplingProbe();
    Vitanum_RunG3ResolveProbe();
    SIM_Audio_Init(44100);
    Vitanum_Log("graphics and audio initialized");
    return nullptr;
}

void SIM_PreRenderVBlank() {
    /* The game and GL context stay on the same thread. The original desktop
     * presentation semaphores have no worker on Vita. */
    Vitanum_PollInputPreVBlank();
}

extern "C" bool Vitanum_G3TraceNeedsDisplay(void);
extern "C" void Vitanum_G3TraceCompleteDisplay(void);
#include "vita_diagnostics.inc"
#include "vita_profile.inc"
#include "vita_g3_persistence.inc"
extern "C" void Vitanum_G3TraceBeginFrame(unsigned frame);
extern "C" void Vitanum_G3TraceEndFrame(void);
extern "C" void Vitanum_G3TraceCaptureDisplay(unsigned frame);

static bool sLastFrameHadG3Draws;
static bool sNativeSceneValid;
static bool sNativeSceneWasWide;
static bool sFast3DActive;
static bool sFast3DHandled;
static bool sG3NeedsBind;
static bool sG3NeedsClear;

extern "C" void Vitanum_BeginNextFrameG3(void) {
    if (!sG3NeedsBind && !sG3NeedsClear) return;
    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, g3RenderBufferId);
    const unsigned g3HalfH = sG3Height / 2;
    glViewport(0, (s_reg_GX_POWCNT >> 15) ? (GLint)g3HalfH : 0, (GLsizei)sG3Width, (GLsizei)g3HalfH);
    glUseProgram(g3shaderProgramID);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glFrontFace(GL_CW);
    sG3NeedsBind = false;
    if (sG3NeedsClear) {
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | Vitanum_G3PolygonIDClearMask());
        sG3NeedsClear = false;
    }
}

static bool Vitanum_TryFast3DPresent(BOOL isSub, bool topHalf, bool bg0Is3D, bool needRasterMask,
    u16 bldcnt, bool hasSpecialObj, const int *bgPrio, const bool *bgPlotted, u8 oamDrawnMask,
    const float *backdropVec, int mbMode, float mbFactor)
{
    if (sNativeComposition && !isSub && IsBattleSplitFrame()) {
        /* Concept B Layered 16:9 Battle Stage:
         * - BG3 (sky/field/cave background) expands cleanly to full 960x418.
         * - BG0 (3D Pokemon + floor platforms), BG2, and OBJ (healthbars) stay
         *   100% unstretched 1:1 size (744x418 centered at x=108) in original positions!
         * - Bottom 960x126 renders BG1 (original Platinum dialogue) + Concept B 2x2 windows. */
        const float baseV = topHalf ? 0.5f : 0.0f;
        const float stageVMin = baseV + 0.125f, stageVSpan = 0.375f;
        const float dlgVMin = baseV, dlgVSpan = 0.125f;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0x28 / 255.0f, 0x24 / 255.0f, 0x20 / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        {
            float r = backdropVec[0], g = backdropVec[1], b = backdropVec[2];
            float master = mbFactor / 16.0f;
            if (master < 0.0f) master = 0.0f;
            if (master > 1.0f) master = 1.0f;
            if (mbMode == 1) { r += (1.0f - r) * master; g += (1.0f - g) * master; b += (1.0f - b) * master; }
            else if (mbMode == 2) { r *= (1.0f - master); g *= (1.0f - master); b *= (1.0f - master); }
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, 126, 960, 418);
            glClearColor(r, g, b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glDisable(GL_SCISSOR_TEST);
        }
        for (int prio = 3; prio >= 0; --prio) {
            if (bgPlotted[3] && bgPrio[3] == prio) {
                PresentQuadWithProgram(s_bgTextureId[3], 256.0f, 144.0f,
                    0, 126, 960, 418, false, stageVMin, stageVSpan, false, mbMode, mbFactor, true, false);
            }
            if (bgPlotted[2] && bgPrio[2] == prio) {
                PresentQuadWithProgram(s_bgTextureId[2], 256.0f, 144.0f,
                    108, 126, 744, 418, false, stageVMin, stageVSpan, false, mbMode, mbFactor, true, false);
            }
            if (bg0Is3D && bgPrio[0] == prio) {
                PresentQuadWithProgram(g3RenderTextureId, (float)sG3Width, (float)(sG3Height / 2),
                    108, 126, 744, 418, sNativeAreaScaling, stageVMin, stageVSpan, true, mbMode, mbFactor, true, false);
            } else if (!bg0Is3D && bgPlotted[0] && bgPrio[0] == prio) {
                PresentQuadWithProgram(s_bgTextureId[0], 256.0f, 144.0f,
                    108, 126, 744, 418, false, stageVMin, stageVSpan, false, mbMode, mbFactor, true, false);
            }
            if (oamDrawnMask & (1u << prio)) {
                PresentQuadWithProgram(s_objTextureId[prio], 256.0f, 144.0f,
                    108, 126, 744, 418, false, stageVMin, stageVSpan, false, mbMode, mbFactor, true, false);
            }
        }
        const VitanumBattleControls *view = Vitanum_BattleControls();
        if (!view->mode || !view->lifetime) {
            if (bgPlotted[1]) {
                PresentQuadWithProgram(s_bgTextureId[1], 256.0f, 48.0f,
                    160, 3, 640, 120, false, dlgVMin, dlgVSpan, false, mbMode, mbFactor, true, false);
            }
        } else if (view->mode == VITANUM_BATTLE_ACTIONS) {
            if (bgPlotted[1]) {
                PresentQuadWithProgram(s_bgTextureId[1], 256.0f, 48.0f,
                    12, 10, 560, 105, false, dlgVMin, dlgVSpan, false, mbMode, mbFactor, true, false);
            }
            DrawBattleDockOverlay(view, true);
        } else {
            DrawBattleDockOverlay(view, false);
        }
        sFast3DHandled = true;
        return true;
    }
    const bool wide3D = sFast3DActive && !isSub && bg0Is3D;
    const bool pure2D = !bg0Is3D;
    if (!sNativeComposition || IsBattleSplitFrame() || needRasterMask || ((bldcnt & 0xC0) != 0) || hasSpecialObj || (!wide3D && !pure2D)) {
        if (sNativeComposition) {
            glBindFramebuffer(GL_FRAMEBUFFER, sNativeSceneFramebuffer);
            glViewport(0, 0, 256, 192);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(g2shaderProgramID);
        }
        return false;
    }
    // Direct 1-sampler layered composition in a SINGLE FBO 0 pass:
    // Completely skips the 10-sampler g2_compositor and FBO 1 on 16:9 3D overworld
    // (even with banners/dialogue/Start Menu!) AND on pure 2D screens (Intro/Menus)!
    if (wide3D) {
        PresentDirect3D(g3RenderTextureId, topHalf, sG3Width, sG3Height / 2, true, mbMode, mbFactor);
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 1; --bg) {
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    PresentDirect2DLayer(s_bgTextureId[bg], topHalf, mbMode, mbFactor);
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                PresentDirect2DLayer(s_objTextureId[prio], topHalf, mbMode, mbFactor);
            }
        }
    } else {
        ClearFbo0WithBackdrop(backdropVec, mbMode, mbFactor);
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 0; --bg) {
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    PresentDirect2DLayer(s_bgTextureId[bg], topHalf, mbMode, mbFactor);
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                PresentDirect2DLayer(s_objTextureId[prio], topHalf, mbMode, mbFactor);
            }
        }
    }
    sFast3DHandled = true;
    return true;
}

static bool IsWidescreenFrame() {
    if (!Vitanum_WidescreenEnabled()) return false;
    const void *fieldCam = sFieldCamera.load();
    if (!fieldCam || sActiveCameraPtr.load() != fieldCam) return false;
    if (sNamingScreenActive.load() || sFirstRunScreenActive.load() || sDevMenuScreenActive.load()
        || sBattleSubmenuScreenActive.load() || sBagScreenActive.load() || sMenuScreens.load() != 0)
        return false;
    if (SIM_GetScreensSwapped()) return false;
    // Main engine BG0 must be in 3D mode.
    if ((s_reg_GX_DISPCNT & 8) == 0) return false;
    return true;
}

static void EnsureG3TargetWidth(unsigned targetWidth) {
    if (targetWidth == sG3Width) return;
    const unsigned scale = s_SIM_config.internalResolutionScale ? s_SIM_config.internalResolutionScale : 1;
    const unsigned w = targetWidth * scale;
    const unsigned h = 384 * scale;
    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g3RenderTextureId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g3RenderTextureId, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, g3RenderBufferId);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g3RenderBufferId);
    Vitanum_ResizeG3PolygonIDs(g3FrameBuffer, w, h);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | Vitanum_G3PolygonIDClearMask());
    sG3Width = targetWidth;
    if (sNativeComposition && targetWidth > 256) EnsureNativeWideTarget();
    fprintf(stderr, "[widescreen] resized G3 target to %ux%u\n", w, h);
}

void *SIM_Render(void *) {
    ++sRenderFrame;
    RefreshPresentationSync();
    RenderProfileBegin();
    Vitanum_BeginNextFrameG3();
    if (Vitanum_WidescreenEnabled() && sG3Width < 512) EnsureG3TargetWidth(512);
    const bool wide = IsWidescreenFrame();
    const bool useNativeComp = sNativeComposition;
    G3SIM_DrawItems();
    CaptureG3Persistence();
    Vitanum_G3TraceEndFrame();
    RenderProfileMark(PROFILE_G3);
    CaptureG3Output();
    RenderProfileMark(PROFILE_CAPTURE);
    {
        static u64 sCmdProfStart = 0;
        static u32 sCmdProfFrames = 0;
        if (RenderProfileEnabled()) {
            const u64 now = SDL_GetPerformanceCounter();
            const u64 freq = SDL_GetPerformanceFrequency();
            if (!sCmdProfStart) sCmdProfStart = now;
            ++sCmdProfFrames;
            if (now - sCmdProfStart >= freq) {
                const double ms = (double)sProfCmdListTicks * 1000.0 / (double)freq;
                fprintf(stderr, "[cpu-prof] cmdlist_ms=%.2f/frame (%.1f frames/s)\n",
                    ms / (sCmdProfFrames ? (double)sCmdProfFrames : 1.0),
                    (double)sCmdProfFrames * (double)freq / (double)(now - sCmdProfStart));
                sProfCmdListTicks = 0;
                sCmdProfFrames = 0;
                sCmdProfStart = now;
            }
        }
    }
    if (!useNativeComp) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    if (useNativeComp && sLastFrameHadG3Draws && sNativeSceneValid
        && sNativeSceneWasWide == wide && s_numG3DrawsThisFrame == 0) {
        sLastFrameHadG3Draws = false;
        if (IsBattleSplitFrame()) PresentBattleSplitScreen();
        else PresentNativeScene(false, sNativeSceneWasWide);
        glUseProgram(g2shaderProgramID);
    } else {
        sLastFrameHadG3Draws = (s_numG3DrawsThisFrame > 0);
        sFast3DActive = useNativeComp && wide;
        sFast3DHandled = false;
        if (!useNativeComp) {
            sNativeSceneValid = false;
            if (wide) {
                glViewport(0, 0, 960, 544);
            } else {
                glViewport(VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height);
            }
        }
        glUseProgram(g2shaderProgramID);
        {
            static bool checkedDirectArea = false;
            static float directArea = 0.0f;
            if (!checkedDirectArea) {
                checkedDirectArea = true;
                FILE *f = fopen("direct-area-scaling.enabled", "rb");
                if (f) { fclose(f); directArea = 1.0f; Vitanum_Log("direct area scaling ON"); }
            }
            GLint loc = glGetUniformLocation(g2shaderProgramID, "directAreaScaling");
            if (loc >= 0) glUniform1f(loc, useNativeComp ? 0.0f : directArea * (float)s_SIM_config.internalResolutionScale);
            GLint wideLoc = glGetUniformLocation(g2shaderProgramID, "widescreenMode");
            if (wideLoc >= 0) glUniform1f(wideLoc, (!useNativeComp && wide) ? 1.0f : 0.0f);
            GLint uiLoc = glGetUniformLocation(g2shaderProgramID, "uiOverlayOnly");
            if (uiLoc >= 0) glUniform1f(uiLoc, 0.0f);
        }
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        G2SIM_BeginRaster();
        // Only one physical DS screen occupies the fixed Vita viewport. Rasterize
        // that engine once, avoiding a second full-viewport draw for the hidden
        // screen. Its game logic and registers continue to update normally.
        DrawEngine((s_reg_GX_POWCNT & 0x8000) ? SIM_GetScreensSwapped() : !SIM_GetScreensSwapped());
        G2SIM_EndRaster();
        if (useNativeComp) {
            if (sFast3DHandled) {
                sNativeSceneValid = false;
                glUseProgram(g2shaderProgramID);
            } else {
                sNativeSceneValid = true;
                sNativeSceneWasWide = false;
                if (IsBattleSplitFrame()) PresentBattleSplitScreen();
                else PresentNativeScene(false, false);
                glUseProgram(g2shaderProgramID);
            }
        }
    }
    DrawBattleColumns();
    Vitanum_G3TraceCaptureDisplay(sRenderFrame);
    CaptureDisplayPhase("before-irq");
    RenderProfileMark(PROFILE_COMPOSE);
    OS_IRQTable[OS_IE_V_BLANK - 1]();
    s_HW_INTR_CHECK_BUF |= 1;
    ++*((u32 *)HW_VBLANK_COUNT_BUF);
    RenderProfileMark(PROFILE_IRQ);
    if (Vitanum_G3TraceNeedsDisplay()) {
        CaptureDisplayPhase("after-irq");
        FlushTraceFiles();
        Vitanum_G3TraceCompleteDisplay();
    } else CaptureBootFrame();
    RenderProfileMark(PROFILE_CAPTURE);

    const unsigned slowdown = DebugFrameSlowdown();
    if (s_SIM_config.vsyncEnabled && !sQANoDisplayWait && slowdown == 1) {
        // Hardware VBlank in vglSwapBuffers already paces at 59.94 Hz; avoid
        // a competing software sleep that can drift past VBlank and drop frames.
        sNextFrame = 0;
    } else {
        const u64 frequency = SDL_GetPerformanceFrequency();
        const u64 step = frequency * slowdown / 60;
        const u64 now = SDL_GetPerformanceCounter();
        if (!sNextFrame || now > sNextFrame + step * 3) {
            sNextFrame = now + step;
        } else {
            while (SDL_GetPerformanceCounter() < sNextFrame) SDL_Delay(1);
            sNextFrame += step;
        }
    }
    RenderProfileMark(PROFILE_PACE);
    if (sSyncPresentation) glFinish();
    vglSwapBuffers(GL_FALSE);
    RenderProfileMark(PROFILE_SWAP);
    static bool firstPresent = true;
    if (firstPresent) {
        Vitanum_Log("first original game frame submitted to the display queue");
        firstPresent = false;
    }
    s_numG3DrawsThisFrame = 0;
    s_curPolygonAttr.alpha = 1.0f;

    sG3NeedsBind = true;
    Vitanum_G3TraceBeginFrame(sRenderFrame + 1);
    RenderProfileMark(PROFILE_RESTORE);
    RenderProfileEnd();
    return nullptr;
}

void SIM_PostRenderVBlank() {
    if (G3SIM_SwapBuffersCalledThisFrame()) {
        sG3NeedsClear = true;
        Vitanum_G3MetadataClear();
        G3SIM_ResetSwapBuffersCall();
    }
    s_reg_GX_VCOUNT = 0;
}
