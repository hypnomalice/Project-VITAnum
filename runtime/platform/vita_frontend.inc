/* Native presentation around the unchanged original raster and geometry code. */
#include "view.h"
#include <psp2/display.h>
#include "g3_trace_api.h"
#include "dev_tools.h"
#include "poketch_overlay.h"
#include "poketch_overlay_state.h"
#include "wide_menu.h"
#include "field_ui.h"
#include "menu_controls.h"
#include "battle_controls.h"
#include "first_run_settings.h"
static void FastBlitBattleQuad(GLuint tex, int vx, int vy, int vw, int vh,
    float u0, float u1, float v0, float v1, bool blendAlpha);
extern "C" void Vitanum_FreezePoint(const char *phase);
extern "C" void Vitanum_FreezeFrameComplete(void);

static std::atomic<int> sScreenOverride{-1};
static std::atomic<bool> sNamingScreenActive{false};
static std::atomic<bool> sFirstRunScreenActive{false};
static std::atomic<bool> sDevMenuScreenActive{false};
static std::atomic<bool> sBattleSubmenuScreenActive{false};
static std::atomic<bool> sBattleActive{false};
static std::atomic<bool> sBagScreenActive{false};
static std::atomic<bool> sShopScreenActive{false};
static std::atomic<unsigned> sMenuScreens{0};
static std::atomic<const void *> sFieldCamera{nullptr};
static std::atomic<const void *> sActiveCameraPtr{nullptr};
static VitanumPoketchState sPoketchOverlay={};
static std::atomic<bool> sPoketchAvailable{false};
static bool sPoketchRaster;
static u64 sPoketchRasterTicks,sPoketchMaxRasterTicks;static u32 sPoketchDraws,sPoketchReuses;
extern "C" void G2SIM_ReuseRaster(void);
static bool sPresentationRasterPrepared;
static void BeginPresentationRaster(){if(sPresentationRasterPrepared)G2SIM_ReuseRaster();else{G2SIM_BeginRaster();sPresentationRasterPrepared=true;}}
static void EnsurePoketchRasterCache();

static int sWideMenuRaster=-1;static GLuint sWideMenuTextures[2][3],sWideMenuFbos[2][3];static unsigned sWideMenuSlot;
static void EnsureWideMenuTargets();
static bool sPoketchOpenPending;
static GLuint sPoketchTextures[3],sPoketchFramebuffers[3];static unsigned sPoketchSlot;
static bool PoketchOverlayContext(){
 return sPoketchAvailable.load() && sFieldCamera.load() && !sBattleActive.load() && !sNamingScreenActive.load() && !sFirstRunScreenActive.load() && !sDevMenuScreenActive.load() && !sBattleSubmenuScreenActive.load() && !sBagScreenActive.load() && !sShopScreenActive.load() && !sMenuScreens.load() && !SIM_GetScreensSwapped() && !Vitanum_DevToolsActive();
}
extern "C" void Vitanum_PoketchOverlayAvailable(int available){sPoketchAvailable.store(!!available);}
extern "C" int Vitanum_PoketchOverlayInput(unsigned buttons,int x,int y,int allow,int *dsX,int *dsY){
 bool context=allow&&PoketchOverlayContext();
 if(allow && Vitanum_DevToolsContext()==1 && (buttons&0x200u) && !(sPoketchOverlay.previous&0x200u) && !(buttons&8u) && !context){if(sPoketchOpenPending)sPoketchOpenPending=false;else if(Vitanum_RequestPoketchGrant())sPoketchOpenPending=true;}
 if(sPoketchOpenPending&&context){sPoketchOverlay.from=0;sPoketchOverlay.open=1;sPoketchOverlay.gate=0;sPoketchOverlay.start=SDL_GetTicks();sPoketchOpenPending=false;}
 return VitanumPoketch_Input(&sPoketchOverlay,buttons,x,y,context,SDL_GetTicks(),dsX,dsY);
}
static void EnsurePoketchTargets();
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
    if (!cam) {sActiveCameraPtr.store(nullptr);sPoketchAvailable.store(false);sPoketchOverlay.open=0;sPoketchOverlay.from=0;sPoketchOverlay.gate=1;}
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

extern "C" int Vitanum_DevToolsContext(void) {
    if (sNamingScreenActive.load() || sFirstRunScreenActive.load() || sDevMenuScreenActive.load() || sMenuScreens.load()) return 0;
    if (sBattleActive.load()) return 2;
    return sFieldCamera.load() && !sBagScreenActive.load() ? 1 : 0;
}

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
extern "C" void Vitanum_SetShopScreen(int active) { sShopScreenActive.store(!!active); }
void Vitanum_SetMenuScreen(unsigned kind,int active) {
    if(kind>3)return;
    if(active)sMenuScreens.fetch_or(1u<<kind);
    else sMenuScreens.fetch_and(~(1u<<kind));
}
void Vitanum_SetBattleSubmenuScreen(int active) {
    sBattleSubmenuScreenActive.store(!!active);
    Vitanum_Log(active ? "battle: original submenu focused in center" : "battle: restored original arena view");
}
extern "C" int Vitanum_IsBattleSubmenuActive(void) {
    return sBattleSubmenuScreenActive.load() ? 1 : 0;
}
static bool sBattleHudShown;
void Vitanum_SetBattleActive(int active) {
    sBattleActive.store(!!active);
    if (!active) {
        Vitanum_ReleaseBagFrameCache();
        sBattleHudShown = false;
        sMenuScreens.fetch_and(~(1u << 2));
    }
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
    vsync_interval = (enabled && !sQANoDisplayWait) ? 1u : 0u;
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
    const float low = sWideMenuRaster>=0 ? (((s_reg_GX_POWCNT>>15)!=sWideMenuRaster)?0.5f:0.0f) : sPoketchRaster ? ((s_reg_GX_POWCNT&0x8000u)?0.0f:0.5f) : (SIM_GetScreensSwapped() ? 0.0f : 0.5f);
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
int Vitanum_FieldUIAllowed(void) { return sNativeComposition && Vitanum_WidescreenEnabled(); }

#include "vita_battle_view.inc"

static GLuint sSolidFadeProgram;static GLint sSolidFadeColor=-1;
static void EnsureSolidFadeProgram(){
 if(sSolidFadeProgram)return;
 GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
 const char *vsrc="void main(float3 pos : POSITION, out float4 p : POSITION) { p = float4(pos.xy, 0, 1); }";
 const char *fsrc="uniform float4 fadeCol; float4 main() : COLOR0 { return fadeCol; }";
 sSolidFadeProgram=glCreateProgram();CompileNativeShader(vs,vsrc);CompileNativeShader(fs,fsrc);LinkNativeProgram(sSolidFadeProgram,vs,fs);glDeleteShader(vs);glDeleteShader(fs);sSolidFadeColor=glGetUniformLocation(sSolidFadeProgram,"fadeCol");
}

void *SIM_RenderInit(void *) {
    vglSetDisplayBufferCount(3);
    vglInitExtended(0, 960, 544, 32 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_TRUE);
    {
        extern uint32_t vsync_interval;
        vsync_interval = 1; /* Exact 60 Hz hardware VSync; main.c handles 30 Hz 2-VBlank phase-lock */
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
    EnsureSolidFadeProgram(); /* Compile once during startup, never in a fade frame. */
    EnsurePoketchTargets();EnsureBattleUiProgram();EnsureWideMenuTargets();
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
static bool sNativeFallbackWide;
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

extern "C" {
extern int g_vitanumBattleWideStage;
extern void G2SIM_RenderBattleWideOAM(u8 oamPrioMask, u8 *dstPrio[4], u8 *outDrawnMask);
extern int G2SIM_RenderBattleWideBG2(u8 *dst330x144);
}

static bool Vitanum_TryFast3DPresent(BOOL isSub, bool topHalf, bool bg0Is3D, bool needRasterMask,
    u16 bldcnt, bool hasSpecialObj, const int *bgPrio, const bool *bgPlotted, u8 oamDrawnMask,
    const float *backdropVec, int mbMode, float mbFactor)
{
    if(sWideMenuRaster>=0){
        g_vitanumBattleWideStage=0;
        glBindFramebuffer(GL_FRAMEBUFFER,sWideMenuFbos[sWideMenuRaster][sWideMenuSlot]);glBindRenderbuffer(GL_RENDERBUFFER,0);glViewport(0,0,256,192);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);glUseProgram(g2shaderProgramID);
        for(const char *name:{"widescreenMode","directAreaScaling","uiOverlayOnly"}){GLint loc=glGetUniformLocation(g2shaderProgramID,name);if(loc>=0)glUniform1f(loc,0.0f);}
        GLint loc=glGetUniformLocation(g2shaderProgramID,"inMasterBrightMode");if(loc>=0)glUniform1i(loc,0);
        if((bldcnt&63)==63&&(((bldcnt>>6)&3)==2||((bldcnt>>6)&3)==3)){loc=glGetUniformLocation(g2shaderProgramID,"bldy");if(loc>=0)glUniform1i(loc,0);}
        sFast3DHandled=true;return false;
    }
    if(sPoketchRaster){
        glBindFramebuffer(GL_FRAMEBUFFER,sPoketchFramebuffers[sPoketchSlot]);glBindRenderbuffer(GL_RENDERBUFFER,0);glViewport(0,0,256,192);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);glUseProgram(g2shaderProgramID);return false;
    }
    const bool battleWide = (sNativeComposition && !isSub && IsBattleSplitFrame());
    g_vitanumBattleWideStage = battleWide ? 1 : 0;
    if (battleWide) {
        /* 16:9 True Widescreen Battle Stage (330x144 virtual DS -> 960x420 Vita, ZERO stretching!)
         * + Complete Rounded Player Floor Oval + Symmetric Double-Ended Healthboxes
         * + Handoff Shared 124px Dark Banner with Left Expanding Dialogue & Right Orbiting Carousel! */
        static u8 sWideOamBuf[4][330 * 144 * 4];
        static u8 sWideBg2Buf[330 * 144 * 4];
        static GLuint sWideOamTex[3][4] = {{0}};
        static int sWideOamSlot[4] = {0, 0, 0, 0};
        static GLuint sWideBg2Tex[3] = {0, 0, 0};
        static int sWideBg2Slot = 0;
        static u16 sLastOamCopy[512];
        static u16 sLastObjPlttCopy[256];
        static VitanumHealthboxInfo sLastHbs[4];
        static u8 sLastWideOamDrawn = 0;
        static bool sWideOamCacheValid = false;
        static u32 sLastBg2Dispcnt = 0, sLastBg2Ofs = 0, sLastBg2VramSig = 0;
        static u16 sLastBg2Cnt = 0;
        static u16 sLastBgPlttCopy[256];
        static int sLastWideBg2Drawn = 0;
        static bool sWideBg2CacheValid = false;

        static u16 sLastVisibleOam[512];
        static u32 sLastObjVramSig = 0;
        /* Compact hash of ONLY enabled Main-engine OAM entries (< y=144) + their referenced VRAM tiles!
         * Ignores hidden/disabled OAM churn so idle battle skips wide OAM completely (0ms!). */
        u16 curVisibleOam[512];
        const u16 *oam16 = (const u16 *)s_HW_OAM;
        const u8 *objVram8 = (const u8 *)s_HW_OBJ_VRAM;
        const u32 objShift = (s_reg_GX_DISPCNT & 0x00000010u) ? ((s_reg_GX_DISPCNT >> 20) & 3u) : 0u;
        const u32 tileStep = 32u << objShift;
        u32 curVramSig = 0;
        static const u8 kOamW[16] = {8,16,8,8, 16,32,8,8, 32,32,16,8, 64,64,32,8};
        static const u8 kOamH[16] = {8,8,16,8, 16,8,32,8, 32,16,32,8, 64,32,64,8};
        for (int o = 0; o < 128; ++o) {
            u16 a0 = oam16[o * 4];
            if ((a0 & 0x0300u) == 0x0200u) {
                curVisibleOam[o * 4] = 0x0200u;
                curVisibleOam[o * 4 + 1] = 0;
                curVisibleOam[o * 4 + 2] = 0;
                curVisibleOam[o * 4 + 3] = 0;
                continue;
            }
            int y0 = (int)(a0 & 0xFFu);
            if (y0 >= 192) y0 -= 256;
            if (y0 >= 144) {
                curVisibleOam[o * 4] = 0x0200u;
                curVisibleOam[o * 4 + 1] = 0;
                curVisibleOam[o * 4 + 2] = 0;
                curVisibleOam[o * 4 + 3] = 0;
                continue;
            }
            u16 a1 = oam16[o * 4 + 1];
            u16 a2 = oam16[o * 4 + 2];
            curVisibleOam[o * 4] = a0;
            curVisibleOam[o * 4 + 1] = a1;
            curVisibleOam[o * 4 + 2] = a2;
            curVisibleOam[o * 4 + 3] = 0;
            u32 sz = ((a0 >> 14) & 3u) | (((a1 >> 14) & 3u) << 2);
            u32 bytes = ((u32)kOamW[sz] * (u32)kOamH[sz]) >> ((a0 & 0x2000u) ? 0u : 1u);
            u32 base = ((u32)(a2 & 0x03FFu) * tileStep) & 0x3FFFCu;
            /* Sample rows across every 32-byte DS tile (including bottom rows 5-7 where the 2px blue EXP bar lives!) */
            for (u32 off = 0; off < bytes && (base + off + 32u) <= 0x40000u; off += 32u) {
                const u32 *tp = (const u32 *)(objVram8 + base + off);
                curVramSig = (curVramSig * 33u) ^ tp[0] ^ tp[2] ^ tp[4] ^ tp[6] ^ tp[7];
            }
        }
        const VitanumBattleControls *view = Vitanum_BattleControls();
        bool oamDirty = !sWideOamCacheValid
            || curVramSig != sLastObjVramSig
            || memcmp(sLastVisibleOam, curVisibleOam, sizeof(sLastVisibleOam)) != 0
            || memcmp(sLastObjPlttCopy, (const void *)s_HW_OBJ_PLTT, sizeof(sLastObjPlttCopy)) != 0
            || memcmp(sLastHbs, view->healthboxes, sizeof(sLastHbs)) != 0;
        u8 wideOamDrawn = sLastWideOamDrawn;
        if (oamDirty) {
            u8 *widePtrs[4] = { sWideOamBuf[0], sWideOamBuf[1], sWideOamBuf[2], sWideOamBuf[3] };
            wideOamDrawn = 0;
            if (oamDrawnMask) G2SIM_RenderBattleWideOAM(oamDrawnMask, widePtrs, &wideOamDrawn);
            memcpy(sLastVisibleOam, curVisibleOam, sizeof(sLastVisibleOam));
            memcpy(sLastObjPlttCopy, (const void *)s_HW_OBJ_PLTT, sizeof(sLastObjPlttCopy));
            memcpy(sLastHbs, view->healthboxes, sizeof(sLastHbs));
            sLastObjVramSig = curVramSig;
            sLastWideOamDrawn = wideOamDrawn;
            sWideOamCacheValid = true;
        }
        int wideBg2Drawn = 0;
        bool bg2Dirty = false;
        bool bg2ObjWnd = false;
        if (bgPlotted[2]) {
            const u32 dispcnt = s_reg_GX_DISPCNT;
            const u16 bg2cnt = s_reg_G2_BG2CNT;
            const u32 bg2ofs = s_reg_G2_BG2OFS;
            const u16 bg2winout = s_reg_G2_WINOUT;
            static u16 sLastBg2Winout = 0;
            bg2ObjWnd = ((dispcnt & 0x8000u) != 0)
                && (((bg2winout >> 8) & 4u) != 0)
                && ((bg2winout & 4u) == 0);
            const u32 mapBase = (((dispcnt & 0x38000000u) >> 11) + ((bg2cnt & 0x1F00u) << 3)) & 0x7FFFFu;
            const u32 charBase = (((dispcnt & 0x07000000u) >> 8) + ((bg2cnt & 0x003Cu) << 12)) & 0x7FFFFu;
            const u32 *map32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + mapBase);
            const u32 *chr32 = (const u32 *)((const u8 *)s_HW_BG_VRAM + charBase);
            u32 bg2Sig = 0;
            for (int s = 0; s < 512; s += 2) bg2Sig = (bg2Sig * 33u) ^ map32[s];
            for (int s = 0; s < 4096; s += 16) bg2Sig = (bg2Sig * 33u) ^ chr32[s];
            bg2Dirty = !sWideBg2CacheValid
                || dispcnt != sLastBg2Dispcnt || bg2cnt != sLastBg2Cnt || bg2ofs != sLastBg2Ofs
                || bg2winout != sLastBg2Winout || (bg2ObjWnd && oamDirty)
                || bg2Sig != sLastBg2VramSig
                || memcmp(sLastBgPlttCopy, (const void *)s_HW_BG_PLTT, sizeof(sLastBgPlttCopy)) != 0;
            if (bg2Dirty) {
                wideBg2Drawn = G2SIM_RenderBattleWideBG2(sWideBg2Buf);
                sLastBg2Dispcnt = dispcnt;
                sLastBg2Cnt = bg2cnt;
                sLastBg2Ofs = bg2ofs;
                sLastBg2Winout = bg2winout;
                sLastBg2VramSig = bg2Sig;
                memcpy(sLastBgPlttCopy, (const void *)s_HW_BG_PLTT, sizeof(sLastBgPlttCopy));
                sLastWideBg2Drawn = wideBg2Drawn;
                sWideBg2CacheValid = true;
            } else {
                wideBg2Drawn = sLastWideBg2Drawn;
            }
        }

        const float baseV = topHalf ? 0.5f : 0.0f;
        const float stageVMin = baseV + 0.125f, stageVSpan = 0.375f;
        const float dlgVMin = baseV, dlgVSpan = 0.125f;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        /* Shared full-width dark banner + stage backdrop (un-faded here; single fullscreen 960x544 fade quad runs LAST!) */
        {
            const bool stageLive = bgPlotted[3] || (view->mode && view->lifetime);
            glClearColor(stageLive ? (0x0E / 255.0f) : 0.0f, stageLive ? (0x11 / 255.0f) : 0.0f, stageLive ? (0x14 / 255.0f) : 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 124, 960, 420);
        glClearColor(backdropVec[0], backdropVec[1], backdropVec[2], 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);

        for (int prio = 3; prio >= 0; --prio) {
            if (bgPlotted[3] && bgPrio[3] == prio) {
                /* 1-fetch SGX543 fast blit for BG3 wings + center stage (5-8x faster than presentation_vita.glsl!) */
                FastBlitBattleQuad(s_bgTextureId[3],   0, 124, 108, 420, 0.004f, 0.004f, stageVMin, stageVMin + stageVSpan, false);
                FastBlitBattleQuad(s_bgTextureId[3], 852, 124, 108, 420, 0.999f, 0.999f, stageVMin, stageVMin + stageVSpan, false);
                FastBlitBattleQuad(s_bgTextureId[3], 107, 124, 746, 420, 0.0f, 1.0f, stageVMin, stageVMin + stageVSpan, false);
                /* Complete rounded widescreen player floor oval (all 24 terrains & day/evening/night palettes!) */
                DrawBattlePlayerFloor(view, 0, 0.0f);
            }
            const u32 bg2Mode = s_reg_GX_DISPCNT & 7u;
            const bool bg2HandledByWide = (bg2Mode == 0u || bg2Mode == 1u || bg2Mode == 3u);
            if (!bg2ObjWnd && bgPlotted[2] && bgPrio[2] == prio && (!bg2HandledByWide || wideBg2Drawn)) {
                /* Honor DS BLDCNT/BLDALPHA so BG2 battle effects fade in & out smoothly instead of popping! */
                const bool bg2AlphaBlend = ((bldcnt & 0x00C0u) == 0x0040u) && ((bldcnt & 0x0004u) != 0);
                u32 eva = s_reg_G2_BLDALPHA & 0x1Fu;
                if (eva > 16u) eva = 16u;
                const float bg2Alpha = bg2AlphaBlend ? ((float)eva / 16.0f) : 1.0f;
                if (bg2Alpha > 0.001f) {
                    GLuint bg2TexToDraw = s_bgTextureId[2];
                    float v0 = stageVMin, v1 = stageVMin + stageVSpan;
                    if (wideBg2Drawn) {
                        glActiveTexture(GL_TEXTURE0);
                        if (!sWideBg2Tex[0]) {
                            glGenTextures(3, sWideBg2Tex);
                            for (int k = 0; k < 3; ++k) {
                                glBindTexture(GL_TEXTURE_2D, sWideBg2Tex[k]);
                                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 330, 144, 0, GL_RGBA, GL_UNSIGNED_BYTE, sWideBg2Buf);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                            }
                            sWideBg2Slot = 0;
                        } else if (bg2Dirty) {
                            sWideBg2Slot = (sWideBg2Slot + 1) % 3;
                            glBindTexture(GL_TEXTURE_2D, sWideBg2Tex[sWideBg2Slot]);
                            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 330, 144, GL_RGBA, GL_UNSIGNED_BYTE, sWideBg2Buf);
                        }
                        bg2TexToDraw = sWideBg2Tex[sWideBg2Slot];
                        v0 = 0.0f; v1 = 1.0f;
                    }
                    if (bg2Alpha >= 0.999f) {
                        FastBlitBattleQuad(bg2TexToDraw, 0, 124, 960, 420, 0.0f, 1.0f, v0, v1, true);
                    } else {
                        EnsureBattleOrbitProgram();
                        static float sBg2Quad[36];
                        const float q[36] = {
                            -1,-1,0, 0,v0,bg2Alpha,  -1,1,0, 0,v1,bg2Alpha,  1,-1,0, 1,v0,bg2Alpha,
                             1,-1,0, 1,v0,bg2Alpha,  -1,1,0, 0,v1,bg2Alpha,  1, 1,0, 1,v1,bg2Alpha
                        };
                        memcpy(sBg2Quad, q, sizeof(q));
                        glBindFramebuffer(GL_FRAMEBUFFER, 0);
                        glViewport(0, 124, 960, 420);
                        glUseProgram(sBattleOrbitProgram);
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, bg2TexToDraw);
                        if (sOrbitLocTex >= 0) glUniform1i(sOrbitLocTex, 0);
                        glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
                        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                        glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
                        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
                        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2Quad);
                        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2Quad + 3);
                        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2Quad + 5);
                        glDrawArrays(GL_TRIANGLES, 0, 6);
                        glDisableVertexAttribArray(2);
                        glDisable(GL_BLEND);
                    }
                }
            }
            if (bg0Is3D && bgPrio[0] == prio) {
                /* Full 960x420 3D battle layer using 1-fetch SGX543 blit (no 4-tap area shader overhead!) */
                FastBlitBattleQuad(g3RenderTextureId, 0, 124, 960, 420,
                    0.0f, 1.0f, stageVMin, stageVMin + stageVSpan, true);
                /* When OBJ_WINDOW masks BG2 onto a Pokemon silhouette (stat buff/debuff arrows),
                 * DS hides BG0 inside OBJ_WINDOW so BG2 blends on top of the Pokemon; composite it right here above BG0! */
                if (bg2ObjWnd && bgPlotted[2] && wideBg2Drawn) {
                    const bool bg2AlphaBlend = ((bldcnt & 0x00C0u) == 0x0040u) && ((bldcnt & 0x0004u) != 0);
                    u32 eva = s_reg_G2_BLDALPHA & 0x1Fu;
                    if (eva > 16u) eva = 16u;
                    const float bg2Alpha = bg2AlphaBlend ? ((float)eva / 16.0f) : 1.0f;
                    if (bg2Alpha > 0.001f) {
                        glActiveTexture(GL_TEXTURE0);
                        if (!sWideBg2Tex[0]) {
                            glGenTextures(3, sWideBg2Tex);
                            for (int k = 0; k < 3; ++k) {
                                glBindTexture(GL_TEXTURE_2D, sWideBg2Tex[k]);
                                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 330, 144, 0, GL_RGBA, GL_UNSIGNED_BYTE, sWideBg2Buf);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                            }
                            sWideBg2Slot = 0;
                        } else if (bg2Dirty) {
                            sWideBg2Slot = (sWideBg2Slot + 1) % 3;
                            glBindTexture(GL_TEXTURE_2D, sWideBg2Tex[sWideBg2Slot]);
                            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 330, 144, GL_RGBA, GL_UNSIGNED_BYTE, sWideBg2Buf);
                        }
                        if (bg2Alpha >= 0.999f) {
                            FastBlitBattleQuad(sWideBg2Tex[sWideBg2Slot], 0, 124, 960, 420, 0.0f, 1.0f, 0.0f, 1.0f, true);
                        } else {
                            EnsureBattleOrbitProgram();
                            static float sBg2MaskQuad[36];
                            const float q[36] = {
                                -1,-1,0, 0,0,bg2Alpha,  -1,1,0, 0,1,bg2Alpha,  1,-1,0, 1,0,bg2Alpha,
                                 1,-1,0, 1,0,bg2Alpha,  -1,1,0, 0,1,bg2Alpha,  1, 1,0, 1,1,bg2Alpha
                            };
                            memcpy(sBg2MaskQuad, q, sizeof(q));
                            glBindFramebuffer(GL_FRAMEBUFFER, 0);
                            glViewport(0, 124, 960, 420);
                            glUseProgram(sBattleOrbitProgram);
                            glActiveTexture(GL_TEXTURE0);
                            glBindTexture(GL_TEXTURE_2D, sWideBg2Tex[sWideBg2Slot]);
                            if (sOrbitLocTex >= 0) glUniform1i(sOrbitLocTex, 0);
                            glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
                            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                            glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
                            glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
                            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2MaskQuad);
                            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2MaskQuad + 3);
                            glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 6 * sizeof(float), sBg2MaskQuad + 5);
                            glDrawArrays(GL_TRIANGLES, 0, 6);
                            glDisableVertexAttribArray(2);
                            glDisable(GL_BLEND);
                        }
                    }
                }
            } else if (!bg0Is3D && bgPlotted[0] && bgPrio[0] == prio) {
                FastBlitBattleQuad(s_bgTextureId[0], 0, 124, 960, 420,
                    0.0f, 1.0f, stageVMin, stageVMin + stageVSpan, true);
            }
            if (wideOamDrawn & (1u << prio)) {
                glActiveTexture(GL_TEXTURE0);
                if (!sWideOamTex[0][prio]) {
                    GLuint tids[3];
                    glGenTextures(3, tids);
                    for (int k = 0; k < 3; ++k) {
                        sWideOamTex[k][prio] = tids[k];
                        glBindTexture(GL_TEXTURE_2D, tids[k]);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 330, 144, 0, GL_RGBA, GL_UNSIGNED_BYTE, sWideOamBuf[prio]);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    }
                    sWideOamSlot[prio] = 0;
                } else if (oamDirty) {
                    sWideOamSlot[prio] = (sWideOamSlot[prio] + 1) % 3;
                    glBindTexture(GL_TEXTURE_2D, sWideOamTex[sWideOamSlot[prio]][prio]);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 330, 144, GL_RGBA, GL_UNSIGNED_BYTE, sWideOamBuf[prio]);
                }
                FastBlitBattleQuad(sWideOamTex[sWideOamSlot[prio]][prio], 0, 124, 960, 420,
                    0.0f, 1.0f, 0.0f, 1.0f, true);
            }
        }
        static unsigned sHeldDockMode = 0;
        static int sHeldDockTicks = 0;
        unsigned effMode = (view->mode && view->lifetime) ? view->mode : 0;
        if (effMode) {
            sBattleHudShown = true;
            sHeldDockMode = effMode;
            sHeldDockTicks = 12;
        } else if (sHeldDockTicks > 0) {
            --sHeldDockTicks;
            effMode = sHeldDockMode;
        } else {
            sHeldDockMode = 0;
        }
        if (!effMode) {
            /* Keep live BG1 dialogue box ALWAYS anchored at x=12 (never teleports between center and left!) */
            if (bgPlotted[1]) {
                FastBlitBattleQuad(s_bgTextureId[1], 12, 14, 512, 96,
                    0.0f, 1.0f, dlgVMin, dlgVMin + dlgVSpan, true);
            }
        } else if (effMode == VITANUM_BATTLE_ACTIONS || effMode == VITANUM_BATTLE_CHOICES) {
            /* Classic Platinum split: REAL live BG1 prompt ("What will X do?" / "Give a nickname...?")
             * stays locked at x=12 + crisp Platinum action / Yes-No buttons on the right! */
            if (bgPlotted[1]) {
                FastBlitBattleQuad(s_bgTextureId[1], 12, 14, 512, 96,
                    0.0f, 1.0f, dlgVMin, dlgVMin + dlgVSpan, true);
            }
            DrawBattleDockOverlay(view, true);
        } else {
            /* Moves (2x2 Platinum move cards + real BG1-framed Move Info) / Targets / Choices */
            DrawBattleDockOverlay(view, true);
        }
        /* Single fullscreen 960x544 fade quad drawn LAST on top of both battle stage & dock
         * so battle<->menu and battle-entry transitions fade uniformly with ZERO y=124 seam! */
        if ((mbMode == 1 || mbMode == 2) && mbFactor > 0.0f) {
            float alpha = mbFactor / 16.0f;
            if (alpha > 1.0f) alpha = 1.0f;
            float fc = (mbMode == 1) ? 1.0f : 0.0f;
            EnsureSolidFadeProgram();
            static const float fq[] = { -1,-1,0, -1,1,0, 1,-1,0, 1,-1,0, -1,1,0, 1,1,0 };
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, 960, 544);
            glUseProgram(sSolidFadeProgram);
            if (sSolidFadeColor >= 0) glUniform4f(sSolidFadeColor, fc, fc, fc, alpha);
            glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
            glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), fq);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisable(GL_BLEND);
        }
        sFast3DHandled = true;
        return true;
    }
    const bool wide3D = sFast3DActive && !isSub && bg0Is3D;
    const bool pure2D = !bg0Is3D;
    /* Handle pure fullscreen brightness fade (G2_SetBlendBrightness, bldMode 2 or 3) right inside
     * the wide3D fast path so building exit/entry fades NEVER stretch the area title card! */
    const unsigned bldMode = (bldcnt >> 6) & 3u;
    const bool simpleBrightFade = wide3D && (bldMode == 2u || bldMode == 3u) && ((bldcnt & 0x01u) != 0);
    if (simpleBrightFade && mbMode == 0) {
        u16 bldy = s_reg_G2_BLDY & 0x1Fu;
        if (bldy > 16u) bldy = 16u;
        mbMode = (bldMode == 2u) ? 1 : 2;
        mbFactor = (float)bldy;
    }
    if (!sNativeComposition || IsBattleSplitFrame() || needRasterMask || ((bldcnt & 0xC0) != 0 && !simpleBrightFade) || hasSpecialObj || (!wide3D && !pure2D)) {
        if (sNativeComposition) {
            const bool useWideFallback = wide3D && sNativeSceneWideFramebuffer != 0;
            sNativeFallbackWide = useWideFallback;
            glBindFramebuffer(GL_FRAMEBUFFER, useWideFallback ? sNativeSceneWideFramebuffer : sNativeSceneFramebuffer);
            glViewport(0, 0, useWideFallback ? 340 : 256, 192);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(g2shaderProgramID);
            GLint wideLoc = glGetUniformLocation(g2shaderProgramID, "widescreenMode");
            if (wideLoc >= 0) glUniform1f(wideLoc, useWideFallback ? 1.0f : 0.0f);
        }
        return false;
    }
    // Direct 1-sampler layered composition in a SINGLE FBO 0 pass:
    // Completely skips the 10-sampler g2_compositor and FBO 1 on 16:9 3D overworld
    // (even with banners/dialogue/Start Menu!) AND on pure 2D screens (Intro/Menus)!
    if (mbMode == 2 && mbFactor >= 16.0f) {
        /* Fully faded to black (e.g. building exit/entry map teardown): clear FBO 0 directly
         * so stale 3D/4:3 frames never flash during camera handoff! */
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        sFast3DHandled = true;
        return true;
    }
    if (wide3D) {
        PresentDirect3D(g3RenderTextureId, topHalf, sG3Width, sG3Height / 2, true, mbMode, mbFactor);
        /* Extend the official Mart panel from its clean outermost columns.
         * x=5 crosses the white item-icon inset. Keep the full 192-row UV
         * mapping and center Y/height, scissoring to native rows 141..191,
         * including the complete native border, so wing and center scanlines match. */
        if (sShopScreenActive.load() && bgPlotted[1]) {
            const float vMin = topHalf ? 0.5f : 0.0f;
            const int panelHeight = (VITANUM_CENTER_VIEW.height * 51 + 96) / 192;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            glUseProgram(sNativeSceneProgram);
            glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_bgTextureId[1]);
            EnsurePresentationUniforms();
            if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
            if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, 256.0f, 192.0f);
            if (sPresLocArea >= 0) glUniform1f(sPresLocArea, 0.0f);
            if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, 0.0f);
            if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)mbMode);
            if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, mbFactor);
            if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 1.0f);
            if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
            glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
            glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2);
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, VITANUM_CENTER_VIEW.y, 960, panelHeight);
            PresentSubRectWithProgram(s_bgTextureId[1], 0.5f / 256.0f, 0.5f / 256.0f,
                vMin, 0.5f, 0, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.x,
                VITANUM_CENTER_VIEW.height, mbMode, mbFactor);
            const int right = VITANUM_CENTER_VIEW.x + VITANUM_CENTER_VIEW.width;
            PresentSubRectWithProgram(s_bgTextureId[1], 255.5f / 256.0f, 255.5f / 256.0f,
                vMin, 0.5f, right, VITANUM_CENTER_VIEW.y, 960 - right,
                VITANUM_CENTER_VIEW.height, mbMode, mbFactor);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_BLEND);
        }
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 1; --bg) {
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    /* Keep BG1/BG2/BG3 unstretched (location banners like Verity Lakefront live on BG3!).
                     * Full-screen encounter wipes with windows/blends use the 16:9 sNativeSceneWideFramebuffer path. */
                    PresentDirect2DLayer(s_bgTextureId[bg], topHalf, mbMode, mbFactor);
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                PresentDirect2DLayer(s_objTextureId[prio], topHalf, mbMode, mbFactor);
            }
        }
    } else {
        ClearFbo0WithBackdrop(backdropVec, mbMode, mbFactor);
        /* Widescreen Naming Screen: extend the pure 1-texel green horizontal-stripe edge (u=0.002 / 0.998)
         * across the full 960x544 screen behind the centered keyboard! */
        if (sNamingScreenActive.load() && bgPlotted[3]) {
            const float vMin = topHalf ? 0.5f : 0.0f;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            glUseProgram(sNativeSceneProgram);
            glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, s_bgTextureId[3]);
            EnsurePresentationUniforms();
            if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
            if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, 256.0f, 192.0f);
            if (sPresLocOut >= 0) glUniform2f(sPresLocOut, 118.0f, 544.0f);
            if (sPresLocArea >= 0) glUniform1f(sPresLocArea, 0.0f);
            if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, 0.0f);
            if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)mbMode);
            if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, mbFactor);
            if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 0.0f);
            if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
            glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
            glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2);
            PresentSubRectWithProgram(s_bgTextureId[3], 0.002f, 0.002f, vMin, 0.5f,   0, 0, 120, 544, mbMode, mbFactor);
            PresentSubRectWithProgram(s_bgTextureId[3], 0.998f, 0.998f, vMin, 0.5f, 840, 0, 120, 544, mbMode, mbFactor);
        }
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 0; --bg) {
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    if (sNamingScreenActive.load()) {
                        PresentQuadWithProgram(s_bgTextureId[bg], 256.0f, 192.0f,
                            117, 0, 726, 544, sNativeAreaScaling,
                            topHalf ? 0.5f : 0.0f, 0.5f, false, mbMode, mbFactor, true, false);
                    } else {
                        PresentDirect2DLayer(s_bgTextureId[bg], topHalf, mbMode, mbFactor);
                    }
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                if (sNamingScreenActive.load()) {
                    PresentQuadWithProgram(s_objTextureId[prio], 256.0f, 192.0f,
                        117, 0, 726, 544, sNativeAreaScaling,
                        topHalf ? 0.5f : 0.0f, 0.5f, false, mbMode, mbFactor, true, false);
                } else {
                    PresentDirect2DLayer(s_objTextureId[prio], topHalf, mbMode, mbFactor);
                }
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

#include "vita_poketch_overlay.inc"
#include "vita_wide_menu.inc"

void *SIM_Render(void *) {
    Vitanum_FreezePoint("render-begin");
    ++sRenderFrame;
    sPresentationRasterPrepared=false;
    RefreshPresentationSync();
    RenderProfileBegin();
    Vitanum_BeginNextFrameG3();
    if (Vitanum_WidescreenEnabled() && sG3Width < 512) EnsureG3TargetWidth(512);
    const bool wide = IsWidescreenFrame();
    const bool useNativeComp = sNativeComposition;
    Vitanum_FreezePoint("render-g3");
    G3SIM_DrawItems();
    CaptureG3Persistence();
    Vitanum_G3TraceEndFrame();
    RenderProfileMark(PROFILE_G3);
    CaptureG3Output();
    RenderProfileMark(PROFILE_CAPTURE);
    Vitanum_FreezePoint("render-compose");
    {
        static u64 sCmdProfStart = 0;
        static u32 sCmdProfFrames = 0;
        static const bool legacyVerboseProfile=FlagFileExists("verbose-profile.enabled");
        if (legacyVerboseProfile) {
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
    /* The field canvas is opaque. Keep original IRQ/tasks below, but do not
     * rasterize and present a second screen whose pixels are fully covered. */
    if (!Vitanum_FieldUIActive()) {
    if (!useNativeComp) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    if (useNativeComp && !Vitanum_WideMenu()->kind && !IsBattleSplitFrame() && sLastFrameHadG3Draws && sNativeSceneValid
        && sNativeSceneWasWide == wide && s_numG3DrawsThisFrame == 0) {
        sLastFrameHadG3Draws = false;
        PresentNativeScene(false, sNativeSceneWasWide);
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
        /* Ready-gated smooth GPU fade transition for Battle <-> Bag / Party:
         * Never reveals the destination screen until 3D + BG3 + UI are actually live,
         * then fades in smoothly over 130 ms across all 960x544 pixels! */
        static bool sWasSubmenu = false;
        static int sFadePhase = 0; /* 0=idle, 1=hold-black-until-ready, 2=fade-in */
        static int sHoldFrames = 0;
        static u32 sFadeInStartMs = 0;
        const bool curSubmenu = sBattleSubmenuScreenActive.load();
        if (sWasSubmenu != curSubmenu) {
            sWasSubmenu = curSubmenu;
            sFadePhase = 1;
            sHoldFrames = 0;
        }
        if (sFadePhase == 1) {
            ++sHoldFrames;
            /* Hold black while entering Submenu (2 frames) or returning to Battle until G3 + dock are ready (up to 15 frames) */
            bool ready = false;
            if (curSubmenu) {
                ready = (sHoldFrames >= 2);
            } else if (IsBattleSplitFrame()) {
                const VitanumBattleControls *bv = Vitanum_BattleControls();
                ready = (sHoldFrames >= 3 && s_numG3DrawsThisFrame > 0 && (bv->mode != 0 || sHoldFrames >= 8))
                     || (sHoldFrames >= 15);
            } else {
                ready = (sHoldFrames >= 4);
            }
            if (!ready) {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, 960, 544);
                glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
                sFast3DHandled = true;
                goto skip_battle_draw;
            }
            sFadePhase = 2;
            sFadeInStartMs = SDL_GetTicks();
        }
        {
            const VitanumBattleSubmenu *bsub = Vitanum_BattleSubmenu();
            if (useNativeComp && curSubmenu && bsub->active != VITANUM_SUBMENU_NONE && bsub->pixels) {
                DrawBattleSubmenuFullscreen(bsub);
                sFast3DHandled = true;
            } else {
                BeginPresentationRaster();
                /* Always update g_vitanumBattleWideStage BEFORE DrawEngine so switching to Sub (Bag/Party) never gets stuck returning early! */
                g_vitanumBattleWideStage = (useNativeComp && IsBattleSplitFrame()) ? 1 : 0;
                // Only one physical DS screen occupies the fixed Vita viewport. Rasterize
                // that engine once, avoiding a second full-viewport draw for the hidden
                // screen. Its game logic and registers continue to update normally.
                if(Vitanum_WideMenu()->kind){g_vitanumBattleWideStage=0;EnsureWideMenuTargets();sWideMenuSlot=(sWideMenuSlot+1)%3;sWideMenuRaster=0;DrawEngine(FALSE);sWideMenuRaster=-1;}
                else DrawEngine((s_reg_GX_POWCNT & 0x8000) ? SIM_GetScreensSwapped() : !SIM_GetScreensSwapped());
                G2SIM_EndRaster();
            }
        }
        if (sFadePhase == 2) {
            u32 elapsed = SDL_GetTicks() - sFadeInStartMs;
            if (elapsed >= 200u) {
                sFadePhase = 0;
            } else {
                float k = 1.0f - ((float)elapsed / 200.0f);
                float alpha = k * k;
                EnsureSolidFadeProgram();
                static const float tfq[] = { -1,-1,0, -1,1,0, 1,-1,0, 1,-1,0, -1,1,0, 1,1,0 };
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, 960, 544);
                glUseProgram(sSolidFadeProgram);
                if (sSolidFadeColor >= 0) glUniform4f(sSolidFadeColor, 0.0f, 0.0f, 0.0f, alpha);
                glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
                glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
                glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), tfq);
                glDrawArrays(GL_TRIANGLES, 0, 6);
                glDisable(GL_BLEND);
            }
        }
        skip_battle_draw:;
        if (useNativeComp) {
            if (sFast3DHandled) {
                sNativeSceneValid = false;
                glUseProgram(g2shaderProgramID);
            } else {
                sNativeSceneValid = true;
                sNativeSceneWasWide = sNativeFallbackWide;
                sNativeFallbackWide = false;
                if (IsBattleSplitFrame()) PresentBattleSplitScreen();
                else if (!sNativeSceneWasWide && (sMenuScreens.load() & (1u << 2))) {
                    /* Preserve the complete native entry. Tile a clean 8x8
                     * region of its live BG3 checker artwork in the wings;
                     * never stretch a composed column containing labels/cards. */
                    PresentQuadWithProgram(sNativeSceneTexture, 256.0f, 192.0f,
                        117, 0, 726, 544, sNativeAreaScaling, 0.0f, 1.0f, false, 0, 0.0f, false, true);
                    static GLuint tileTexture = 0;
                    static uint32_t previousTile[64] = {};
                    uint32_t tile[64];
                    const bool rasterSub = (s_reg_GX_POWCNT & 0x8000) ? SIM_GetScreensSwapped() : !SIM_GetScreensSwapped();
                    const bool topScreen = (s_reg_GX_POWCNT & 0x8000) ? !rasterSub : rasterSub;
                    const u8 *bg = rasterSub ? bg3stex : bg3tex;
                    const size_t base = topScreen ? 192u : 0u;
                    for (int row = 0; row < 8; ++row)
                        memcpy(tile + row * 8, bg + ((base + 152u + row) * 256u + 96u) * 4u, 8u * 4u);
                    /* Raw BG pixels precede DS brightness effects. Apply the
                     * same BG3 color effect and master fade to the tiny tile,
                     * so the wings never stay bright while the entry fades. */
                    const unsigned bld = rasterSub ? s_reg_G2S_DB_BLDCNT : s_reg_G2_BLDCNT;
                    const unsigned bldy = rasterSub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY;
                    const unsigned master = rasterSub ? s_reg_GXS_DB_MASTER_BRIGHT : s_reg_GX_MASTER_BRIGHT;
                    unsigned fadeMode[2] = { (bld & 8u) ? ((bld >> 6) & 3u) : 0u, (master >> 14) & 3u };
                    unsigned fadeValue[2] = { bldy & 31u, master & 31u };
                    for (int pass = 0; pass < 2; ++pass) {
                        const unsigned mode = fadeMode[pass];
                        const unsigned amount = fadeValue[pass] > 16u ? 16u : fadeValue[pass];
                        const bool brighten = pass == 0 ? mode == 2u : mode == 1u;
                        const bool darken = pass == 0 ? mode == 3u : mode == 2u;
                        if (amount && (brighten || darken)) {
                            u8 *rgba = (u8 *)tile;
                            for (int pixel = 0; pixel < 64; ++pixel) for (int channel = 0; channel < 3; ++channel) {
                                const unsigned value = rgba[pixel * 4 + channel];
                                rgba[pixel * 4 + channel] = brighten
                                    ? value + ((255u - value) * amount) / 16u
                                    : (value * (16u - amount)) / 16u;
                            }
                        }
                    }
                    glActiveTexture(GL_TEXTURE0);
                    if (!tileTexture) {
                        glGenTextures(1, &tileTexture);
                        glBindTexture(GL_TEXTURE_2D, tileTexture);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, tile);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
                        memcpy(previousTile, tile, sizeof(tile));
                    } else if (memcmp(previousTile, tile, sizeof(tile))) {
                        glBindTexture(GL_TEXTURE_2D, tileTexture);
                        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 8, 8, GL_RGBA, GL_UNSIGNED_BYTE, tile);
                        memcpy(previousTile, tile, sizeof(tile));
                    }
                    /* Use the same virtual DS pixel grid on both sides. The
                     * full-height mapping preserves the original header and
                     * separator scanlines; the center is never cropped. */
                    const int bodyHeight = (544 * 175 + 96) / 192;
                    glEnable(GL_SCISSOR_TEST);
                    glScissor(0, 0, 960, bodyHeight);
                    FastBlitBattleQuad(tileTexture, 0, 0, 118, 544,
                        (-117.0f * 256.0f / 726.0f - 96.0f) / 8.0f, (256.0f / 726.0f - 96.0f) / 8.0f,
                        -152.0f / 8.0f, (192.0f - 152.0f) / 8.0f, false);
                    FastBlitBattleQuad(tileTexture, 842, 0, 118, 544,
                        (256.0f - 256.0f / 726.0f - 96.0f) / 8.0f, (256.0f + 117.0f * 256.0f / 726.0f - 96.0f) / 8.0f,
                        -152.0f / 8.0f, (192.0f - 152.0f) / 8.0f, false);
                    glScissor(0, bodyHeight, 960, 544 - bodyHeight);
                    FastBlitBattleQuad(sNativeSceneTexture, 0, 0, 118, 544,
                        255.5f / 256.0f, 255.5f / 256.0f, 0, 1, false);
                    FastBlitBattleQuad(sNativeSceneTexture, 842, 0, 118, 544,
                        255.5f / 256.0f, 255.5f / 256.0f, 0, 1, false);
                    glDisable(GL_SCISSOR_TEST);
                } else if (!sNativeSceneWasWide && sNamingScreenActive.load()) {
                    PresentQuadWithProgram(sNativeSceneTexture, 256.0f, 192.0f,
                        117, 0, 726, 544, sNativeAreaScaling, 0.0f, 1.0f, false, 0, 0.0f, false, true);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    glBindRenderbuffer(GL_RENDERBUFFER, 0);
                    glUseProgram(sNativeSceneProgram);
                    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, sNativeSceneTexture);
                    EnsurePresentationUniforms();
                    if (sPresLocTex >= 0) glUniform1i(sPresLocTex, 0);
                    if (sPresLocSrc >= 0) glUniform2f(sPresLocSrc, 256.0f, 192.0f);
                    if (sPresLocOut >= 0) glUniform2f(sPresLocOut, 120.0f, 544.0f);
                    if (sPresLocArea >= 0) glUniform1f(sPresLocArea, 0.0f);
                    if (sPresLocHeal >= 0) glUniform1f(sPresLocHeal, 0.0f);
                    if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, 0.0f);
                    if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, 0.0f);
                    if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 0.0f);
                    if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
                    glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
                    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2);
                    PresentSubRectWithProgram(sNativeSceneTexture, 0.002f, 0.002f, 0.0f, 1.0f,   0, 0, 120, 544, 0, 0.0f);
                    PresentSubRectWithProgram(sNativeSceneTexture, 0.998f, 0.998f, 0.0f, 1.0f, 840, 0, 120, 544, 0, 0.0f);
                } else {
                    PresentNativeScene(false, sNativeSceneWasWide);
                }
                glUseProgram(g2shaderProgramID);
            }
        }
    }
    } else {
        sLastFrameHadG3Draws=false;sNativeSceneValid=false;g_vitanumBattleWideStage=0;
    }
    DrawBattleColumns();
    if (Vitanum_FieldUIActive()) {
        unsigned revision=0;const uint32_t *pixels=Vitanum_FieldUIPixels(&revision);
        static GLuint textures[3]={};static unsigned uploaded=0;static int slot=0;
        glActiveTexture(GL_TEXTURE0);
        if(!textures[0]){
            glGenTextures(3,textures);
            for(int i=0;i<3;++i){
                glBindTexture(GL_TEXTURE_2D,textures[i]);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,340,192,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            }
        }
        if(uploaded!=revision){
            slot=(slot+1)%3;glBindTexture(GL_TEXTURE_2D,textures[slot]);
            uint32_t *dest=(uint32_t *)vglGetTexDataPointer(GL_TEXTURE_2D);
            /* VitaGL stores linear RGBA textures with an 8-pixel row pitch.
             * Logical width 340 therefore occupies 344 pixels per GPU row. */
            constexpr unsigned fieldTexturePitch=(340u+7u)&~7u;
            if(dest)for(int row=0;row<192;++row)memcpy(dest+(191-row)*fieldTexturePitch,pixels+row*340,340u*4u);
            else for(int row=0;row<192;++row)glTexSubImage2D(GL_TEXTURE_2D,0,0,191-row,340,1,GL_RGBA,GL_UNSIGNED_BYTE,pixels+row*340);
            uploaded=revision;
        }
        unsigned master=s_reg_GX_MASTER_BRIGHT,mode=(master>>14)&3,amount=master&31;
        if(!mode){unsigned bld=s_reg_G2_BLDCNT,bmode=(bld>>6)&3;if((bld&63)==63&&(bmode==2||bmode==3)){mode=bmode==2?1:2;amount=s_reg_G2_BLDY&31;}}
        /* The original game owns fade timing. Apply its current registers once
         * over the ENTIRE widescreen canvas, including borders and popup menus. */
        PresentQuadWithProgram(textures[slot],340,192,0,0,960,544,false,0,1,false,
            mode,(float)(amount>16?16:amount),false,true);
    }

    DrawWideMenu();
    DrawPoketchOverlay();

    if (Vitanum_DevToolsActive()) {
        unsigned revision=0;
        const uint32_t *pixels=Vitanum_DevToolsPixels(&revision);
        static GLuint texture=0;static unsigned uploaded=0;
        if (pixels) {
            glActiveTexture(GL_TEXTURE0);
            if (!texture) {
                glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,480,272,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                uploaded=revision;
            } else if (uploaded!=revision) {
                glBindTexture(GL_TEXTURE_2D,texture);
                glTexSubImage2D(GL_TEXTURE_2D,0,0,0,480,272,GL_RGBA,GL_UNSIGNED_BYTE,pixels);uploaded=revision;
            }
            FastBlitBattleQuad(texture,0,0,960,544,0,1,1,0,false);
        }
    }
    Vitanum_G3TraceCaptureDisplay(sRenderFrame);
    CaptureDisplayPhase("before-irq");
    RenderProfileMark(PROFILE_COMPOSE);
    Vitanum_FreezePoint("vblank-callback");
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
    if (!s_SIM_config.vsyncEnabled || sQANoDisplayWait || slowdown != 1) {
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
    Vitanum_FreezePoint("display-present");
    vglSwapBuffers(GL_FALSE);
    /* Wait for exact 1 hardware VBlank (60 Hz) without stalling the GPU pipeline:
     * fixes battle 2x speedup and eliminates 16.7ms/33.3ms VBlank-slip microstutters! */
    if (s_SIM_config.vsyncEnabled && !sQANoDisplayWait && slowdown == 1) {
        Vitanum_FreezePoint("display-vblank");
        sceDisplayWaitVblankStart();
    }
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
    Vitanum_FreezeFrameComplete();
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
