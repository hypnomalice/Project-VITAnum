/* Native presentation around the unchanged original raster and geometry code. */
#include "view.h"
#include "auto_suite.h"
#include "bag_controls.h"
#include <algorithm>
#include <array>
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
static std::atomic<bool> sMiningScreenActive{false};
static std::atomic<bool> sPoffinScreenActive{false};
static std::atomic<unsigned> sScratchScreen{0};
static std::atomic<unsigned> sCapsuleScreen{0};
static std::atomic<unsigned> sDressScreen{0};
static unsigned sDressTopObjects;
static std::atomic<bool> sCapsuleDrag{false};
static std::atomic<int> sPCStorageScreen{0};
static std::atomic<bool> sPCDialActive{false};
static std::atomic<bool> sPCWideOverlayActive{false};
static std::atomic<bool> sPoffinPromptActive{false};
static std::atomic<unsigned> sMiningShake{0x8080u};
static std::atomic<bool> sBagScreenActive{false};
static std::atomic<bool> sShopScreenActive{false};
static std::atomic<unsigned> sMenuScreens{0};
static std::atomic<bool> sMenuContextChanged{false};
static std::atomic<const void *> sFieldCamera{nullptr};
static std::atomic<bool> sUndergroundCamera{false};
static std::atomic<const void *> sActiveCameraPtr{nullptr};
static VitanumPoketchState sPoketchOverlay={};
static std::atomic<bool> sPoketchAvailable{false};
static bool sPoketchRaster;
static u64 sPoketchRasterTicks,sPoketchMaxRasterTicks;static u32 sPoketchDraws,sPoketchReuses;
extern "C" void G2SIM_ReuseRaster(void);
extern "C" int Vitanum_DevRoomUIActive(void);
extern "C" const uint32_t *Vitanum_DevRoomUIPixels(unsigned *revision);
static std::atomic<int> sHmCutInActive{0};
extern "C" void Vitanum_SetHmCutInActive(int active)
{
    sHmCutInActive.store(active ? 1 : 0);
}

extern "C" int Vitanum_GetActiveDialoguePortrait(
    const uint32_t **spriteRgbaOut,
    const uint32_t **shadowRgbaOut,
    int *sideOut,
    unsigned *revOut,
    float *alphaOut,
    float *slidePxOut,
    int *drawWOut,
    int *drawHOut,
    int *tuckPxOut,
    int *sideMarginOut);
extern "C" int gVitanumWeatherParticleCount;

static void FastBlitTexturedTriangles(GLuint tex, int vx, int vy, int vw, int vh,
    const float *vertices, GLsizei vertexCount, bool blendAlpha, GLuint framebuffer, float opacity);

static void DrawOverworldDialoguePortrait(int mbMode, float mbFactor)
{
    const uint32_t *spritePx = NULL;
    const uint32_t *shadowPx = NULL;
    int side = 0;
    unsigned rev = 0;
    float alpha = 0.0f;
    float slidePx = 0.0f;
    int pw = 226, ph = 188, tuckPx = 8, sideMargin = 6;
    if (!Vitanum_GetActiveDialoguePortrait(&spritePx, &shadowPx, &side, &rev, &alpha, &slidePx,
            &pw, &ph, &tuckPx, &sideMargin)) {
        return;
    }
    if (!spritePx || !shadowPx || alpha <= 0.01f) return;

    float mbVis = 1.0f;
    if (mbMode != 0 && mbFactor > 0.0f) {
        mbVis = 1.0f - (mbFactor / 16.0f);
        if (mbVis < 0.0f) mbVis = 0.0f;
    }
    float drawAlpha = alpha * mbVis;
    if (drawAlpha <= 0.01f) return;

    static GLuint sVpSpriteTex = 0;
    static GLuint sVpShadowTex = 0;
    static unsigned sVpUploadedRev = 0;

    glActiveTexture(GL_TEXTURE0);
    if (!sVpSpriteTex) {
        glGenTextures(1, &sVpSpriteTex);
        glBindTexture(GL_TEXTURE_2D, sVpSpriteTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 96, 80, 0, GL_RGBA, GL_UNSIGNED_BYTE, spritePx);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glGenTextures(1, &sVpShadowTex);
        glBindTexture(GL_TEXTURE_2D, sVpShadowTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 104, 88, 0, GL_RGBA, GL_UNSIGNED_BYTE, shadowPx);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        sVpUploadedRev = rev;
    } else if (sVpUploadedRev != rev) {
        glBindTexture(GL_TEXTURE_2D, sVpSpriteTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 96, 80, GL_RGBA, GL_UNSIGNED_BYTE, spritePx);
        glBindTexture(GL_TEXTURE_2D, sVpShadowTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 104, 88, GL_RGBA, GL_UNSIGNED_BYTE, shadowPx);
        sVpUploadedRev = rev;
    }

    /* Style 1 Clean Bust: universal 96x80 bottom-aligned sprite tucked cleanly behind
     * BG3 dialogue box top rim (y_top_down = 412 -> GL y = 132 -> py = 132 - tuckPx).
     * Mirrors horizontally on LEFT so the speaker always faces inward. */
    const int py = 132 - tuckPx;
    const bool isLeft = (side == 1);
    const int slideInt = (int)(slidePx + 0.5f);
    const int px = isLeft ? (124 + sideMargin - slideInt) : (836 - pw - sideMargin + slideInt);
    const float u0 = isLeft ? 1.0f : 0.0f;
    const float u1 = isLeft ? 0.0f : 1.0f;
    const float quad[] = {
        -1,-1,0, u0,1.0f,  -1,1,0, u0,0.0f,  1,-1,0, u1,1.0f,
         1,-1,0, u1,1.0f,  -1,1,0, u0,0.0f,  1, 1,0, u1,0.0f
    };

    /* Pass 1: Soft GL_LINEAR drop shadow (104x88 = 4 sprite-px pad around 96x80) */
    const int padX = (pw * 4 + 48) / 96;
    const int padY = (ph * 4 + 40) / 80;
    const int sx = px - padX + (isLeft ? -3 : 3);
    const int sy = py - padY - 3;
    FastBlitTexturedTriangles(sVpShadowTex, sx, sy, pw + padX * 2, ph + padY * 2, quad, 6, true, 0, drawAlpha);

    /* Pass 2: Crisp GL_NEAREST portrait */
    FastBlitTexturedTriangles(sVpSpriteTex, px, py, pw, ph, quad, 6, true, 0, drawAlpha);
}
static bool sPresentationRasterPrepared;
static void BeginPresentationRaster(){if(sPresentationRasterPrepared)G2SIM_ReuseRaster();else{G2SIM_BeginRaster();sPresentationRasterPrepared=true;}}
static void EnsurePoketchRasterCache();

static int sWideMenuRaster=-1;static GLuint sWideMenuTextures[2][3],sWideMenuFbos[2][3];static unsigned sWideMenuSlot;
static void EnsureWideMenuTargets();
static bool sFocusChatArrows;
static int sScratchSettledSlot = -1;
static unsigned sScratchSettledState;
static bool sPoketchOpenPending;
static GLuint sPoketchTextures[3],sPoketchFramebuffers[3];static unsigned sPoketchSlot;
#include "ds_focus_state.inc"

static bool PoketchOverlayContext(){
 return !Vitanum_FocusedMode() && !sDressScreen.load() && !sCapsuleScreen.load() && !sScratchScreen.load() && !sPCStorageScreen.load() && sPoketchAvailable.load() && sFieldCamera.load() && !sBattleActive.load() && !sNamingScreenActive.load() && !sFirstRunScreenActive.load() && !sDevMenuScreenActive.load() && !sBattleSubmenuScreenActive.load() && !sBagScreenActive.load() && !sShopScreenActive.load() && !sMenuScreens.load() && !SIM_GetScreensSwapped() && !Vitanum_DevToolsActive();
}
extern "C" void Vitanum_PoketchOverlayAvailable(int available){sPoketchAvailable.store(!!available);}
extern "C" int Vitanum_PoketchOverlayInput(unsigned buttons,int x,int y,int allow,int *dsX,int *dsY){
 // Underground uses L for its own radar and must never start the dev Pokétch grant task.
 allow=allow&&!sUndergroundCamera.load();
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
    return 1;
}
// Underground presents the original touch screen, which still carries the main 3D engine.
extern "C" void Vitanum_SetUndergroundCamera(int underground) {
    sUndergroundCamera.store(underground != 0);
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
    if (Vitanum_FocusedMode() || sDressScreen.load() || sCapsuleScreen.load() || sScratchScreen.load() || sPCStorageScreen.load() || sNamingScreenActive.load() || sFirstRunScreenActive.load() || sDevMenuScreenActive.load() || sMenuScreens.load()) return 0;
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
    if (sMiningScreenActive.load() || sPoffinScreenActive.load() || sBattleSubmenuScreenActive.load()) return TRUE;
    int overrideValue = sScreenOverride.load();
    return overrideValue < 0 ? s_SIM_config.swapScreens : overrideValue;
}
static void SyncBattleWideStage();
void SIM_SetScreensSwapped(BOOL swapped) { sScreenOverride.store(!!swapped); SyncBattleWideStage(); }
void Vitanum_SetNamingScreen(int active) {
    if(active)Vitanum_MenuControlsClear(0);
    sNamingScreenActive.store(!!active);
    SyncBattleWideStage();
    Vitanum_Log(active ? "naming: original lower-screen keyboard in center" : "naming: restored previous game view");
}
void Vitanum_SetFirstRunScreen(int active) { sFirstRunScreenActive.store(!!active); SyncBattleWideStage(); }
void Vitanum_SetDevMenuScreen(int active) { sDevMenuScreenActive.store(!!active); SyncBattleWideStage(); }
void Vitanum_SetBagScreen(int active) { sBagScreenActive.store(!!active); SyncBattleWideStage(); }
extern "C" void Vitanum_SetShopScreen(int active) { sShopScreenActive.store(!!active); }
void Vitanum_SetMenuScreen(unsigned kind,int active) {
    if(kind>3)return;
    const unsigned bit = 1u << kind;
    unsigned previous = active ? sMenuScreens.fetch_or(bit) : sMenuScreens.fetch_and(~bit);
    if (!!(previous & bit) != !!active) sMenuContextChanged.store(true);
    SyncBattleWideStage();
}
void Vitanum_SetMiningShake(int x, int y)
{
    // Native scrolling subtracts these offsets from the visible scene.
    x = -x * VITANUM_MINING_WALL_W / VITANUM_MINING_DS_WALL_W;
    y = -y * VITANUM_MINING_HEIGHT / 192;
    sMiningShake.store((unsigned)(x + 128) | ((unsigned)(y + 128) << 8));
}

void Vitanum_GetMiningShake(int *x, int *y)
{
    const unsigned shift = sMiningShake.load();
    *x = (int)(shift & 255) - 128;
    *y = (int)(shift >> 8) - 128;
}

void Vitanum_SetMiningScreen(int active)
{
    Vitanum_SetMiningShake(0, 0);
    if (sMiningScreenActive.exchange(!!active) != !!active)
        sMenuContextChanged.store(true);
}


static bool sBattleArenaPresented;
static unsigned sHeldDockMode;
static int sHeldDockTicks;

void Vitanum_SetBattleSubmenuScreen(int active) {
    if (sBattleSubmenuScreenActive.exchange(!!active) != !!active && sBattleActive.load()) {
        sHeldDockMode = 0;
        sHeldDockTicks = 0;
    }
    SyncBattleWideStage();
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
        sHeldDockMode = 0;
        sHeldDockTicks = 0;
        sMenuScreens.fetch_and(~(1u << 2));
    }
    SyncBattleWideStage();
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

void Vitanum_SetDressScreen(unsigned mode, unsigned used, unsigned total)
{
    sDressScreen.store(mode | ((used & 31u) << 3) | ((total & 31u) << 8));
}

#include "town_map_view.h"
#include "trainer_case_view.h"
#include "arcade_view.h"
#include "dance_view.h"
#include "acting_view.h"
#include "poffin_case_view.h"

static std::atomic<int> sPoffinCaseView{VITANUM_POFFIN_VIEW_OFF};
static bool sPoffinCasePreviewVisible;

void Vitanum_SetPoffinCaseView(int mode)
{
    sPoffinCaseView.store(mode);
}

int Vitanum_PoffinCaseView(void)
{
    return Vitanum_FieldUIAllowed() ? sPoffinCaseView.load() : VITANUM_POFFIN_VIEW_OFF;
}

static std::atomic<bool> sActingActive{false}, sActingRoster{false};
static std::atomic<int> sActingMenu{VITANUM_ACTING_STAGE};

int Vitanum_ActingActive(void)
{
    return sActingActive.load() && Vitanum_FieldUIAllowed();
}

int Vitanum_ActingMenu(void)
{
    return Vitanum_ActingActive() ? sActingMenu.load() : VITANUM_ACTING_STAGE;
}

void Vitanum_SetActingActive(int active)
{
    sActingMenu.store(VITANUM_ACTING_STAGE);
    sActingRoster.store(false);
    sActingActive.store(active != 0);
}

void Vitanum_SetActingMenu(int menu)
{
    sActingMenu.store(menu);
}

void Vitanum_SetActingRoster(int visible)
{
    sActingRoster.store(visible != 0);
}

static std::atomic<bool> sDanceActive{false}, sDanceControls{false};

int Vitanum_DanceActive(void)
{
    return sDanceActive.load() && Vitanum_FieldUIAllowed();
}

int Vitanum_DanceControls(void)
{
    return sDanceControls.load() && Vitanum_DanceActive();
}

void Vitanum_SetDanceActive(int active)
{
    sDanceControls.store(false);
    sDanceActive.store(active != 0);
}

void Vitanum_SetDanceControls(int visible)
{
    sDanceControls.store(visible != 0);
}

int Vitanum_DanceMarkerX(int nativeX)
{
    if (!Vitanum_DanceControls()) return nativeX;
    // Convert the current beat position from the compact timing lane back into
    // the unchanged stage coordinates for the original bouncing marker sprite.
    return ((VITANUM_DANCE_BEAT_X - VITANUM_CENTER_VIEW.x)*256
        + nativeX*VITANUM_DANCE_BEAT_W + VITANUM_CENTER_VIEW.width/2) / VITANUM_CENTER_VIEW.width;
}

static std::atomic<bool> sArcadeActive{false}, sArcadeStopReady{false};

int Vitanum_ArcadeActive(void)
{
    return sArcadeActive.load() && Vitanum_FieldUIAllowed();
}

void Vitanum_SetArcadeActive(int active)
{
    sArcadeStopReady.store(false);
    sArcadeActive.store(active != 0);
}

int Vitanum_ArcadeStopReady(void)
{
    return sArcadeStopReady.load();
}

void Vitanum_SetArcadeStopReady(int ready)
{
    sArcadeStopReady.store(ready != 0);
}

static bool sTrainerCaseActive, sTrainerCaseOpen, sRecordersListOpen;
static u32 sTrainerCaseChanged, sRecordersCaseChanged;

int Vitanum_TrainerCaseActive(void)
{
    return sTrainerCaseActive && Vitanum_FieldUIAllowed();
}

void Vitanum_SetTrainerCaseActive(int active)
{
    sTrainerCaseActive = active != 0;
    sTrainerCaseOpen = false;
    sRecordersListOpen = false;
    sTrainerCaseChanged = SDL_GetTicks() - 201u;
    sRecordersCaseChanged = SDL_GetTicks() - 201u;
}

void Vitanum_SetTrainerCaseOpen(int open)
{
    sTrainerCaseOpen = open != 0;
    if (sTrainerCaseOpen && sRecordersListOpen) {
        sRecordersListOpen = false;
        sRecordersCaseChanged = SDL_GetTicks();
    }
    sTrainerCaseChanged = SDL_GetTicks();
}

int Vitanum_RecordersListOpen(void)
{
    return (sTrainerCaseActive && sRecordersListOpen && Vitanum_CustomEnc_HasRecordersListActive()) ? 1 : 0;
}

void Vitanum_SetRecordersListOpen(int open)
{
    const bool next = (open != 0 && Vitanum_CustomEnc_HasRecordersListActive());
    if (next != sRecordersListOpen) {
        sRecordersListOpen = next;
        sRecordersCaseChanged = SDL_GetTicks();
    }
}

int Vitanum_TrainerCaseTouchReady(void)
{
    return sTrainerCaseOpen && SDL_GetTicks() - sTrainerCaseChanged >= 200u;
}

unsigned Vitanum_TownMapMode()
{
    return Vitanum_FieldUIAllowed() ? Vitanum_TownMapFrame()->state : 0;
}

unsigned Vitanum_DressMode()
{
    return Vitanum_FieldUIAllowed() ? sDressScreen.load() & 7u : 0;
}

void Vitanum_SetCapsuleScreen(unsigned mode, unsigned fade)
{
    sCapsuleScreen.store(mode | (fade << 2));
}

unsigned Vitanum_CapsuleMode()
{
    return Vitanum_FieldUIAllowed() ? sCapsuleScreen.load() & 3u : 0;
}

void Vitanum_SetCapsuleDrag(int dragging)
{
    sCapsuleDrag.store(dragging != 0);
}

int Vitanum_CapsuleDragging()
{
    return sCapsuleDrag.load();
}

void Vitanum_SetScratchScreen(unsigned mode, unsigned color, unsigned card, int prompt, int moving)
{
    const unsigned state = (mode & 3u) | ((color & 3u) << 2) | ((card & 3u) << 4)
        | (prompt ? VITANUM_SCRATCH_PICK_PROMPT : 0u) | (moving ? VITANUM_SCRATCH_CARD_MOVING : 0u);
    sScratchScreen.store(mode ? state : 0u);
}

unsigned Vitanum_ScratchMode()
{
    return Vitanum_FieldUIAllowed() ? sScratchScreen.load() & 3u : 0;
}

void Vitanum_SetPCStorageScreen(int mode)
{
    sPCDialActive.store(false);
    sPCWideOverlayActive.store(false);
    sPCStorageScreen.store(mode);
}

extern "C" void Vitanum_SetPCWideOverlayActive(int active)
{
    sPCWideOverlayActive.store(!!active);
}

void Vitanum_SetPCDialActive(int active)
{
    sPCDialActive.store(!!active);
}

int Vitanum_PCStorageMode()
{
    return Vitanum_FieldUIAllowed() ? sPCStorageScreen.load() : 0;
}

int Vitanum_PCDialActive()
{
    return sPCDialActive.load();
}

int Vitanum_MiningLayoutActive(void)
{
    return sMiningScreenActive.load() && Vitanum_FieldUIAllowed();
}

void Vitanum_SetPoffinScreen(int active)
{
    if (!active)
        sPoffinPromptActive.store(false);
    sPoffinScreenActive.store(!!active);
}

void Vitanum_SetPoffinPrompt(int active)
{
    sPoffinPromptActive.store(!!active);
}

static bool PoffinLayoutActive()
{
    return sPoffinScreenActive.load() && Vitanum_FieldUIAllowed();
}

int Vitanum_PoffinPromptActive(void)
{
    return sPoffinPromptActive.load() && PoffinLayoutActive();
}

extern "C" const uint32_t *Vitanum_MiningStonePixels(unsigned *revision);
extern "C" const uint32_t *Vitanum_MiningToolsPixels(unsigned *revision);
extern "C" const uint32_t *Vitanum_MiningTextPixels(unsigned *revision);

static void UpdateMiningTexture(GLuint &texture, unsigned &uploaded, int w, int h,
    const uint32_t *pixels, unsigned revision)
{
    if (texture && uploaded == revision) return;
    glActiveTexture(GL_TEXTURE0);
    if (!texture) {
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, texture);
        uint32_t *destination = (uint32_t *)vglGetTexDataPointer(GL_TEXTURE_2D);
        if (destination) memcpy(destination, pixels, (size_t)w * h * sizeof(*pixels));
        else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    }
    uploaded = revision;
}

// Clip an offset viewport at the LCD edge and crop its texture by the same amount.
static void BlitMiningRect(GLuint texture, int x, int y, int width, int height,
    float u0, float u1, float v0, float v1, bool blend = false)
{
    const int left = x < 0 ? 0 : x;
    const int bottom = y < 0 ? 0 : y;
    const int right = x + width > 960 ? 960 : x + width;
    const int top = y + height > VITANUM_MINING_HEIGHT ? VITANUM_MINING_HEIGHT : y + height;
    if (right <= left || top <= bottom) return;
    FastBlitBattleQuad(texture, left, bottom, right - left, top - bottom,
        u0 + (u1 - u0) * (left - x) / width, u0 + (u1 - u0) * (right - x) / width,
        v0 + (v1 - v0) * (bottom - y) / height, v0 + (v1 - v0) * (top - y) / height, blend);
}

static void PresentMiningScreen()
{
    constexpr int left = VITANUM_MINING_WALL_X;
    constexpr int right = left + VITANUM_MINING_WALL_W;
    constexpr int height = VITANUM_MINING_HEIGHT;
    constexpr int tools = VITANUM_MINING_TOOLS_W;
    constexpr float split = VITANUM_MINING_DS_WALL_W / 256.0f;
    constexpr float stoneColumn = 46.5f / VITANUM_MINING_DS_TOOLS_W;
    constexpr float seamColumn = 1.5f / VITANUM_MINING_DS_TOOLS_W;
    constexpr float stoneTop = 1.0f - 40.0f / 192.0f;
    constexpr int stoneTopHeight = height * 40 / 192;
    static GLuint stoneTexture = 0, textTextures[3] = {}, toolTextures[3] = {};
    static unsigned toolRevisions[3] = {}, toolSlot = 0;
    static unsigned stoneRevision = 0, textRevisions[3] = {};
    static unsigned textSlot = 0;
    unsigned revision;
    const uint32_t *stone = Vitanum_MiningStonePixels(&revision);
    UpdateMiningTexture(stoneTexture, stoneRevision, VITANUM_MINING_DS_TOOLS_W, 192, stone, revision);

    int dx, dy;
    Vitanum_GetMiningShake(&dx, &dy);
    // Display coordinates are top-down. The GL viewport is bottom-up.
    dy = -dy;
    if (dx || dy) {
        constexpr float fillRow = 0.5f;
        FastBlitBattleQuad(stoneTexture, 0, 0, 960, height,
            stoneColumn, stoneColumn, fillRow, fillRow, false);
    }
    BlitMiningRect(stoneTexture, dx, dy, left, height,
        stoneColumn, stoneColumn, 0, 1);
    BlitMiningRect(stoneTexture, right + tools + dx, dy, 960 - right - tools, height,
        stoneColumn, stoneColumn, 0, 1);
    BlitMiningRect(stoneTexture, left - tools + dx, height - stoneTopHeight + dy,
        tools, stoneTopHeight, 1, 0, stoneTop, 1);
    BlitMiningRect(stoneTexture, left - 4 + dx, dy, 4, height - stoneTopHeight,
        seamColumn, seamColumn, 0, stoneTop);

    BlitMiningRect(sNativeSceneTexture, left + dx, dy, VITANUM_MINING_WALL_W, height,
        0, split, 0, 1);
    BlitMiningRect(sNativeSceneTexture, right + dx, dy, tools, height,
        split, 1, 0, 1);

    const uint32_t *toolPixels = Vitanum_MiningToolsPixels(&revision);
    if (!toolTextures[toolSlot] || toolRevisions[toolSlot] != revision)
        toolSlot = (toolSlot + 1) % 3;
    GLuint &toolTexture = toolTextures[toolSlot];
    UpdateMiningTexture(toolTexture, toolRevisions[toolSlot],
        VITANUM_MINING_DS_TOOLS_W, 192, toolPixels, revision);
    if ((s_reg_G2_BLDCNT & 0xc2u) != 0xc2u || (s_reg_G2_BLDY & 31u) < 16u)
        BlitMiningRect(toolTexture, right + dx, dy, tools, height, 0, 1, 0, 1, true);

    // Native text sits above the wall and tools at matching DS coordinates.
    // Its upload is separate so the rock brightness and shake cannot hide it.
    if (const uint32_t *text = Vitanum_MiningTextPixels(&revision)) {
        constexpr int textHeight = height * VITANUM_MINING_DS_TEXT_H / 192;
        if (!textTextures[textSlot] || textRevisions[textSlot] != revision)
            textSlot = (textSlot + 1) % 3;
        GLuint &textTexture = textTextures[textSlot];
        UpdateMiningTexture(textTexture, textRevisions[textSlot], 256, VITANUM_MINING_DS_TEXT_H, text, revision);
        constexpr int textWidth = VITANUM_MINING_WALL_W + VITANUM_MINING_TOOLS_W;
        FastBlitBattleQuad(textTexture, (960 - textWidth) / 2, 0, textWidth, textHeight,
            0, 1, 0, 1, true);
    }
}

#include "vita_battle_view.inc"
#include "vita_poffin_view.inc"

static GLuint sSolidFadeProgram;static GLint sSolidFadeColor=-1;
static void EnsureSolidFadeProgram(){
 if(sSolidFadeProgram)return;
 GLuint vs=glCreateShader(GL_CG_VERTEX_SHADER_EXT),fs=glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
 const char *vsrc="void main(float3 pos : POSITION, out float4 p : POSITION) { p = float4(pos.xy, 0, 1); }";
 const char *fsrc="uniform float4 fadeCol; float4 main() : COLOR0 { return fadeCol; }";
 sSolidFadeProgram=glCreateProgram();CompileNativeShader(vs,vsrc);CompileNativeShader(fs,fsrc);LinkNativeProgram(sSolidFadeProgram,vs,fs);glDeleteShader(vs);glDeleteShader(fs);sSolidFadeColor=glGetUniformLocation(sSolidFadeProgram,"fadeCol");
}

#include "boot_screen.inc"

void *SIM_RenderInit(void *) {
    EnsureBootVitaGLInitialized();
    s_SIM_config.internalResolutionScale = 1;
    /* Permanent 16:9 widescreen: always enabled for Project VITAnum */
    sWidescreenFileFlag = true;
    Vitanum_Log("16:9 widescreen 3D overworld ON (permanent default)");
    bool lowresG3 = Vitanum_AutoTestEnabled();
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
    Vitanum_BootScreen_Update(sBootIsFirstRun ? 88 : 58, "Warming display shaders...", nullptr);
    if (!InitializeGraphics()) Vitanum_Fatal("Original game shader initialization failed; see boot.log");
    Vitanum_BootScreen_Update(sBootIsFirstRun ? 93 : 78, "Preparing graphics buffers...", nullptr);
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
    Vitanum_BootScreen_Update(97, "Starting audio engine...", nullptr);
    SIM_Audio_Init(44100);
    Vitanum_BootScreen_Update(100, "Starting Pok\xE9mon Platinum...", nullptr);
    Vitanum_BootScreen_Shutdown();
    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glUseProgram(g3shaderProgramID);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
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
static bool Vitanum_IsFast3DActive() { return sFast3DActive; }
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
static int sG3DrawnBattleWide = 0;
static void SyncBattleWideStage() {
    g_vitanumBattleWideStage = (sNativeComposition && IsBattleSplitFrame()) ? 1 : 0;
}

static void DrawNativeMenuFade();
#include "vita_pc_storage.inc"

static void DrawNativeScreenTint(float color, float alpha, GLuint framebuffer, int width, int height);

static void DrawScratchRaster(bool isSub, bool topHalf, const int *priority,
    const bool *plotted, unsigned objects, const float *backdrop);

static void DrawCapsuleRaster(bool isSub, bool topHalf, bool bg0Is3D,
    const int *priority, const bool *plotted, unsigned objects, const float *backdrop, bool transparent = false, float bg1Opacity = 1.0f);

#include "underground_radar_state.inc"
#include "auto_view.inc"

static bool Vitanum_TryFast3DPresent(BOOL isSub, bool topHalf, bool bg0Is3D, bool needRasterMask,
    u16 bldcnt, bool hasSpecialObj, const int *bgPrio, const bool *bgPlotted, u8 oamDrawnMask,
    const float *backdropVec, int mbMode, float mbFactor)
{
    if (sUndergroundRadarRaster && isSub) {
        DrawCapsuleRaster(isSub, topHalf, false, bgPrio, bgPlotted, oamDrawnMask, backdropVec);
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_PoffinCaseView()) {
        const bool feeding = Vitanum_PoffinCaseView() == VITANUM_POFFIN_VIEW_FEED;
        const bool controls[] = {bgPlotted[0], false, false, false};
        const bool noBackground[] = {false, false, false, false};
        if (!isSub) {
            sPoffinCasePreviewVisible = !feeding && (oamDrawnMask & (1u << 1));
        }
        const bool *layers = feeding ? noBackground : (isSub ? controls : bgPlotted);
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, layers,
            oamDrawnMask, backdropVec, feeding || isSub);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_ActingActive()) {
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, bgPlotted, oamDrawnMask, backdropVec);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_DanceActive()) {
        // Sub BG0 owns the animated button caps and OBJ owns their native text.
        // Leave out BG2, which is the separate DS checkerboard.
        const bool pads[] = {bgPlotted[0], false, false, false};
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, isSub ? pads : bgPlotted,
            oamDrawnMask, backdropVec, isSub);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_ArcadeActive()) {
        const bool noBackground[] = {false, false, false, false};
        DrawCapsuleRaster(isSub, topHalf, false, bgPrio, isSub ? noBackground : bgPlotted,
            oamDrawnMask, backdropVec, isSub);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_TrainerCaseActive()) {
        const bool blank[] = {false, false, false, false};
        const float transparent[] = {0.0f, 0.0f, 0.0f};
        DrawCapsuleRaster(isSub, topHalf, false, bgPrio, isSub ? bgPlotted : blank,
            oamDrawnMask, isSub ? backdropVec : transparent, !isSub);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_TownMapMode()) {
        // The panel owns all text. Capture only live map layers and the overview's sprites.
        const bool mapLayers[] = {false, false, bgPlotted[2], bgPlotted[3]};
        DrawCapsuleRaster(isSub, topHalf, false, bgPrio, mapLayers, isSub ? 0 : oamDrawnMask, backdropVec);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && (Vitanum_CapsuleMode() || Vitanum_DressMode())) {
        if (Vitanum_DressMode() && topHalf) sDressTopObjects = oamDrawnMask;
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, bgPlotted, oamDrawnMask, backdropVec);
        sFast3DHandled = true;
        return true;
    }
    if (const int pcMode = Vitanum_PCStorageMode()) {
        DrawPCStorageEngine(isSub, topHalf, bg0Is3D, bgPrio, bgPlotted, oamDrawnMask, pcMode);
        sFast3DHandled = true;
        return true;
    }
    if (sWideMenuRaster >= 0 && Vitanum_ScratchMode()) {
        DrawScratchRaster(isSub, topHalf, bgPrio, bgPlotted, oamDrawnMask, backdropVec);
        sFast3DHandled = true;
        return true;
    }
    if (sFocusRaster) {
        const int focus = Vitanum_FocusedMode();
        if (isSub && focus == VITANUM_FOCUS_CHAT) sFocusChatArrows = (oamDrawnMask & 1u) != 0;
        const bool berryBlend = !isSub && focus == VITANUM_FOCUS_BERRY && (bldcnt & 0xc2u) == 0x42u;
        const float berryOpacity = berryBlend ? std::min(s_reg_G2_BLDALPHA & 31u, 16u) / 16.0f : 1.0f;
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, bgPlotted,
            oamDrawnMask, backdropVec, false, berryOpacity);
        const unsigned brightness = isSub ? s_reg_GXS_DB_MASTER_BRIGHT : s_reg_GX_MASTER_BRIGHT;
        unsigned fade = brightness >> 14, amount = brightness & 31u;
        const unsigned blend = (bldcnt >> 6) & 3u;
        const bool rowanButtons = isSub && Vitanum_FocusedMode() == VITANUM_FOCUS_ROWAN && (bldcnt & 4u);
        if (!fade && ((bldcnt & 63u) == 63u || rowanButtons) && (blend == 2u || blend == 3u)) {
            fade = blend == 2 ? 1 : 2;
            amount = (isSub ? s_reg_G2S_DB_BLDY : s_reg_G2_BLDY) & 31u;
        }
        if ((fade == 1 || fade == 2) && amount) {
            DrawNativeScreenTint(fade == 1 ? 1.0f : 0.0f, std::min(amount, 16u) / 16.0f,
                sWideMenuFbos[sWideMenuRaster][sWideMenuSlot], 256, 192);
            glUseProgram(g2shaderProgramID);
        }
        sFast3DHandled = true;
        return true;
    }
    const VitanumWideMenu *wideMenu = Vitanum_WideMenu();
    if (sWideMenuRaster >= 0 && (wideMenu->kind == 1 || wideMenu->kind == 2)) {
        DrawCapsuleRaster(isSub, topHalf, bg0Is3D, bgPrio, bgPlotted, oamDrawnMask, backdropVec);
        sFast3DHandled = true;
        return true;
    }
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
            for (int s = 0; s < 512; ++s) bg2Sig = (bg2Sig * 33u) ^ map32[s];
            for (int s = 0; s < 4096; s += 4) bg2Sig = (bg2Sig * 33u) ^ chr32[s];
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
            const bool dockLive = (view->mode && view->lifetime) || sHeldDockTicks > 0;
            glClearColor(dockLive ? (0x0E / 255.0f) : 0.0f, dockLive ? (0x11 / 255.0f) : 0.0f, dockLive ? (0x14 / 255.0f) : 0.0f, 1.0f);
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
                /* Full 960x420 3D battle layer with 1-tap hardware sharp-bilinear (crisp
                 * pixel art on battle sprites with zero non-integer shimmer!).
                 * Guard against presenting a stale 4:3 Pokedex/submenu G3 frame stretched across 960px! */
                if (sG3DrawnBattleWide) {
                    PresentQuadWithProgram(g3RenderTextureId, (float)sG3Width, (float)(sG3Height / 2) * (stageVSpan * 2.0f),
                        0, 124, 960, 420, 2,
                        stageVMin, stageVSpan, false, 0, 0.0f, true, false);
                } else {
                    PresentQuadWithProgram(g3RenderTextureId, (float)sG3Width, (float)(sG3Height / 2) * (stageVSpan * 2.0f),
                        107, 124, 746, 420, 2,
                        stageVMin, stageVSpan, false, 0, 0.0f, true, false);
                }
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
            /* Center the live BG1 dialogue box cleanly in the 960x124 banner when the
             * command dock is closed (no empty black right half!). */
            if (bgPlotted[1]) {
                FastBlitBattleQuad(s_bgTextureId[1], 180, 10, 600, 104,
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
        sBattleArenaPresented = bgPlotted[3] && (wideOamDrawn || s_numG3DrawsThisFrame > 0);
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
    const bool box3D = !isSub && !wide3D && bg0Is3D;
    const bool pure2D = !bg0Is3D;
    /* Handle pure fullscreen brightness fade (G2_SetBlendBrightness, bldMode 2 or 3) right inside
     * the 3D fast path so building exit/entry fades NEVER stretch the area title card! Also handle
     * simple BG2 haze/fog alpha-blending (e.g. Spear Pillar) and 3D BG0 alpha-blending (e.g. Champion
     * / Elite Four VS cut-ins) natively in DS priority order with 1-sampler passes. */
    const unsigned bldMode = (bldcnt >> 6) & 3u;
    const unsigned bldFirst = bldcnt & 0x3Fu;
    u16 bldy = s_reg_G2_BLDY & 0x1Fu;
    if (bldy > 16u) bldy = 16u;
    const bool simpleBrightFade = (wide3D || box3D) && (bldMode == 2u || bldMode == 3u)
        && (bldy == 0u || mbMode == 0 || (mbMode == 2 && mbFactor >= 16.0f));
    const bool simpleBg2Alpha = wide3D && (bldMode == 1u) && (bldFirst == 0x04u);
    const bool simple3DAlpha = (wide3D || box3D) && (bldMode == 1u) && (bldFirst == 0x01u);
    const bool bldHandled = (bldMode == 0u) || simpleBrightFade || simpleBg2Alpha || simple3DAlpha;
    const int planeBrightMode = (simpleBrightFade && bldy > 0u && mbMode == 0)
        ? ((bldMode == 2u) ? 1 : 2)
        : 0;
    const float planeBrightFactor = (planeBrightMode != 0) ? (float)bldy : 0.0f;
    auto planeMode = [&](unsigned mask) -> int {
        return (planeBrightMode != 0 && (bldFirst & mask) != 0) ? planeBrightMode : mbMode;
    };
    auto planeFactor = [&](unsigned mask) -> float {
        return (planeBrightMode != 0 && (bldFirst & mask) != 0) ? planeBrightFactor : mbFactor;
    };
    if (Vitanum_MiningLayoutActive() || PoffinLayoutActive() || !sNativeComposition || IsBattleSplitFrame() || (!wide3D && (sMenuScreens.load() & (1u << 2))) || needRasterMask || !bldHandled || hasSpecialObj || (!wide3D && !box3D && !pure2D)) {
        if (sNativeComposition) {
            const bool useWideFallback = wide3D && !PoffinLayoutActive() && sNativeSceneWideFramebuffer != 0;
            sNativeFallbackWide = useWideFallback;
            glBindFramebuffer(GL_FRAMEBUFFER, useWideFallback ? sNativeSceneWideFramebuffer : sNativeSceneFramebuffer);
            glViewport(0, 0, useWideFallback ? 340 : 256, 192);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(g2shaderProgramID);
            GLint wideLoc = glGetUniformLocation(g2shaderProgramID, "widescreenMode");
            if (wideLoc != -1) glUniform1f(wideLoc, useWideFallback ? (sHmCutInActive.load() ? 2.0f : 1.0f) : 0.0f);
        }
        return false;
    }
    // Direct 1-sampler layered composition in a SINGLE FBO 0 pass:
    // Completely skips the 10-sampler g2_compositor and FBO 1 on 16:9 3D overworld
    // (including Spear Pillar / weather haze + dialogue!), 4:3 3D cut-ins (VS mugshots!),
    // AND pure 2D screens (Intro/Menus)!
    if ((mbMode == 2 && mbFactor >= 16.0f)
        || (planeBrightMode == 2 && planeBrightFactor >= 16.0f && bldFirst == 0x3Fu)) {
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
        float bg2Alpha = 1.0f;
        if (simpleBg2Alpha) {
            unsigned eva = s_reg_G2_BLDALPHA & 0x1Fu;
            if (eva > 16u) eva = 16u;
            bg2Alpha = (float)eva / 16.0f;
        }
        bool hasBehind3D = (planeMode(0x01u) != planeMode(0x20u)) || (planeFactor(0x01u) != planeFactor(0x20u));
        for (int bg = 1; bg <= 3; ++bg) {
            if (bgPlotted[bg] && bgPrio[bg] > bgPrio[0]) hasBehind3D = true;
        }
        for (int p = bgPrio[0] + 1; p <= 3; ++p) {
            if (oamDrawnMask & (1u << p)) hasBehind3D = true;
        }
        const bool opaqueBg2Behind3D = hasBehind3D && bgPlotted[2] && bgPrio[2] > bgPrio[0]
            && bg2Alpha >= 0.99f && !bgPlotted[1] && !bgPlotted[3] && !(oamDrawnMask & 0xCu);
        if (hasBehind3D) {
            if (!opaqueBg2Behind3D) {
                ClearFbo0WithBackdrop(backdropVec, planeMode(0x20u), planeFactor(0x20u));
            }
        } else {
            PresentDirect3D(g3RenderTextureId, topHalf, sG3Width, sG3Height / 2, true, planeMode(0x01u), planeFactor(0x01u));
        }
        /* Extend the official Mart panel from its clean outermost columns.
         * x=5 crosses the white item-icon inset. Keep the full 192-row UV
         * mapping and center Y/height, scissoring to native rows 141..191,
         * including the complete native border, so wing and center scanlines match. */
        if (sShopScreenActive.load() && bgPlotted[1]) {
            const float vMin = topHalf ? 0.5f : 0.0f;
            const int panelHeight = (VITANUM_CENTER_VIEW.height * 51 + 96) / 192;
            const int right = VITANUM_CENTER_VIEW.x + VITANUM_CENTER_VIEW.width;
            const int bg1Mode = planeMode(0x02u);
            const float bg1Fac = planeFactor(0x02u);
            if (bg1Mode == 0 || bg1Fac <= 0.0f) {
                const float v0 = vMin + 0.5f / 384.0f;
                const float v1 = vMin + 0.5f - 0.5f / 384.0f;
                glEnable(GL_SCISSOR_TEST);
                glScissor(0, VITANUM_CENTER_VIEW.y, 960, panelHeight);
                FastBlitBattleQuad(s_bgTextureId[1], 0, VITANUM_CENTER_VIEW.y,
                    VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.height,
                    0.5f / 256.0f, 0.5f / 256.0f, v0, v1, true);
                FastBlitBattleQuad(s_bgTextureId[1], right, VITANUM_CENTER_VIEW.y,
                    960 - right, VITANUM_CENTER_VIEW.height,
                    255.5f / 256.0f, 255.5f / 256.0f, v0, v1, true);
                glDisable(GL_SCISSOR_TEST);
            } else {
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
                if (sPresLocMBMode >= 0) glUniform1f(sPresLocMBMode, (float)bg1Mode);
                if (sPresLocMBFac >= 0) glUniform1f(sPresLocMBFac, bg1Fac);
                if (sPresLocKeepA >= 0) glUniform1f(sPresLocKeepA, 1.0f);
                if (sPresLocEdgeCap >= 0) glUniform1f(sPresLocEdgeCap, 0.0f);
                glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
                glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2);
                glEnable(GL_SCISSOR_TEST);
                glScissor(0, VITANUM_CENTER_VIEW.y, 960, panelHeight);
                PresentSubRectWithProgram(s_bgTextureId[1], 0.5f / 256.0f, 0.5f / 256.0f,
                    vMin, 0.5f, 0, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.x,
                    VITANUM_CENTER_VIEW.height, bg1Mode, bg1Fac);
                PresentSubRectWithProgram(s_bgTextureId[1], 255.5f / 256.0f, 255.5f / 256.0f,
                    vMin, 0.5f, right, VITANUM_CENTER_VIEW.y, 960 - right,
                    VITANUM_CENTER_VIEW.height, bg1Mode, bg1Fac);
                glDisable(GL_SCISSOR_TEST);
                glDisable(GL_BLEND);
            }
        }
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 0; --bg) {
                if (bg == 0) {
                    if (hasBehind3D && bgPrio[0] == prio) {
                        PresentDirect3DLayer(g3RenderTextureId, topHalf, sG3Width, sG3Height / 2, true, planeMode(0x01u), planeFactor(0x01u), true);
                    }
                    continue;
                }
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    const unsigned bgMask = 1u << bg;
                    const int bgM = planeMode(bgMask);
                    const float bgF = planeFactor(bgMask);
                    /* BG2 on the 3D overworld holds full-screen weather (Blizzard, Sandstorm,
                     * Spear Pillar haze, Flash darkness cutout) and encounter wipes — present full 960x544.
                     * Keep BG1/BG3 unstretched for UI & banners. */
                    if (bg == 2 && !sShopScreenActive.load()) {
                        if (simpleBg2Alpha) {
                            PresentDirect2DLayerWideAlpha(s_bgTextureId[bg], topHalf, bgM, bgF, bg2Alpha);
                        } else {
                            PresentDirect2DLayerWide(s_bgTextureId[bg], topHalf, bgM, bgF);
                        }
                    } else {
                        if (bg == 3 && !sShopScreenActive.load() && !Vitanum_DevToolsActive() && !Vitanum_DevRoomUIActive()) {
                            DrawOverworldDialoguePortrait(bgM, bgF);
                        }
                        PresentDirect2DLayer(s_bgTextureId[bg], topHalf, bgM, bgF);
                    }
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                const int objM = planeMode(0x10u);
                const float objF = planeFactor(0x10u);
                if (prio == 1 && !sShopScreenActive.load() && gVitanumWeatherParticleCount > 0) {
                    PresentDirect2DLayerWideTiled(s_objTextureId[prio], topHalf, objM, objF);
                } else {
                    PresentDirect2DLayer(s_objTextureId[prio], topHalf, objM, objF);
                }
            }
        }
        /* Zero-cost visual feedback for overworld poison tick (Field_DoPoisonEffect
         * sets HBlank G3X_SetHOffset; keeping it in the fast path avoids 10-sampler
         * g2_compositor fallback & 256x192 CPU raster mask hitches every 4 steps). */
        if ((s_reg_G2_BG0OFS & 0x1FFu) != 0 && !(planeMode(0x01u) == 2 && planeFactor(0x01u) >= 12.0f)) {
            EnsureSolidFadeProgram();
            static const float pq[] = { -1,-1,0, -1,1,0, 1,-1,0, 1,-1,0, -1,1,0, 1,1,0 };
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, 960, 544);
            glUseProgram(sSolidFadeProgram);
            if (sSolidFadeColor >= 0) glUniform4f(sSolidFadeColor, 0.55f, 0.08f, 0.75f, 0.14f);
            glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glBindVertexArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
            glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), pq);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisable(GL_BLEND);
        }
    } else if (box3D) {
        /* 4:3 3D scenes (Champion / Elite Four / Gym Leader VS cut-ins, 3D overlays):
         * pure black pillarboxes outside the 4:3 viewport, master-brightened DS backdrop inside,
         * and exact DS priority-ordered composition for 3D BG0, 2D BGs, and OAM layers! */
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        {
            const int bdM = planeMode(0x20u);
            const float bdF = planeFactor(0x20u);
            float r = backdropVec[0], g = backdropVec[1], b = backdropVec[2];
            float master = bdF / 16.0f;
            if (master < 0.0f) master = 0.0f;
            if (master > 1.0f) master = 1.0f;
            if (bdM == 1) {
                r += (1.0f - r) * master;
                g += (1.0f - g) * master;
                b += (1.0f - b) * master;
            } else if (bdM == 2) {
                r *= (1.0f - master);
                g *= (1.0f - master);
                b *= (1.0f - master);
            }
            if (r > 0.001f || g > 0.001f || b > 0.001f) {
                glEnable(GL_SCISSOR_TEST);
                glScissor(VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y,
                    VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height);
                glClearColor(r, g, b, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
                glDisable(GL_SCISSOR_TEST);
            }
        }
        for (int prio = 3; prio >= 0; --prio) {
            for (int bg = 3; bg >= 0; --bg) {
                if (bg == 0) {
                    if (bgPrio[0] == prio) {
                        PresentDirect3DLayer(g3RenderTextureId, topHalf, sG3Width, sG3Height / 2, false, planeMode(0x01u), planeFactor(0x01u), true);
                    }
                    continue;
                }
                if (bgPlotted[bg] && bgPrio[bg] == prio) {
                    const unsigned bgMask = 1u << bg;
                    PresentDirect2DLayer(s_bgTextureId[bg], topHalf, planeMode(bgMask), planeFactor(bgMask));
                }
            }
            if (oamDrawnMask & (1u << prio)) {
                PresentDirect2DLayer(s_objTextureId[prio], topHalf, planeMode(0x10u), planeFactor(0x10u));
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
    if (!Vitanum_WidescreenEnabled() || Vitanum_FocusedMode() || Vitanum_PoffinCaseView() || Vitanum_ActingActive() || Vitanum_DanceActive() || Vitanum_ArcadeActive() || Vitanum_TrainerCaseActive() || Vitanum_TownMapMode() || Vitanum_DressMode() || Vitanum_CapsuleMode() || Vitanum_PCStorageMode() || Vitanum_ScratchMode()) return false;
    const void *fieldCam = sFieldCamera.load();
    if (!fieldCam || sActiveCameraPtr.load() != fieldCam) return false;
    if (sNamingScreenActive.load() || sFirstRunScreenActive.load() || sDevMenuScreenActive.load()
        || sBattleSubmenuScreenActive.load() || sBagScreenActive.load() || sMenuScreens.load() != 0)
        return false;
    const bool swapped = SIM_GetScreensSwapped() != FALSE;
    const bool mainOnTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    if (swapped && !(sUndergroundCamera.load() && mainOnTop != swapped)) return false;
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
#include "vita_scratch_stage.inc"
#include "ds_focus_present.inc"
#include "vita_capsule_view.inc"
#include "vita_dress_up_view.inc"
#include "vita_town_map_view.inc"
#include "vita_trainer_case_view.inc"
#include "vita_arcade_view.inc"
#include "vita_dance_view.inc"
#include "vita_acting_view.inc"
#include "vita_poffin_case_view.inc"
#include "vita_underground_radar.inc"
#include "vita_press_start.inc"

static void DrawFpsCounterOverlay() {
    static u64 sFpsWindowStart = 0;
    static u32 sFpsFrameCount = 0;
    static int sFpsDisplayed = -1;
    static int sFpsDrawnValue = -2;
    static GLuint sFpsTex = 0;
    static u32 sFpsPixels[64 * 16];

    const u64 now = SDL_GetPerformanceCounter();
    const u64 freq = SDL_GetPerformanceFrequency();
    if (!sFpsWindowStart) sFpsWindowStart = now;
    ++sFpsFrameCount;
    const u64 elapsed = now - sFpsWindowStart;
    if (elapsed >= freq / 2u) {
        sFpsDisplayed = (int)((sFpsFrameCount * freq + elapsed / 2u) / elapsed);
        if (sFpsDisplayed > 999) sFpsDisplayed = 999;
        sFpsFrameCount = 0;
        sFpsWindowStart = now;
    }
    if (!SIM_GetFpsCounterEnabled()) return;

    const int val = (sFpsDisplayed >= 0) ? sFpsDisplayed : 0;
    if (!sFpsTex || sFpsDrawnValue != val) {
        sFpsDrawnValue = val;
        /* Crisp 5x7 bitmap font for '0'..'9', 'F', 'P', 'S', ' ' */
        static const u8 kDigits[13][7] = {
            {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, /* 0 */
            {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
            {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, /* 2 */
            {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E}, /* 3 */
            {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, /* 4 */
            {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, /* 5 */
            {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, /* 6 */
            {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, /* 7 */
            {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 8 */
            {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, /* 9 */
            {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
            {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
            {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* S */
        };
        /* Fill dark rounded pill background (RGBA8) */
        const u32 bg = 0xC810141Au;
        const u32 border = 0xD8506070u;
        const u32 fg = (val >= 28) ? 0xFF68F088u : (val >= 20 ? 0xFF4CE0FFu : 0xFF5C5CFFu);
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 64; ++x) {
                const bool corner = (y == 0 || y == 15) && (x == 0 || x == 63);
                const bool edge = (y == 0 || y == 15 || x == 0 || x == 63);
                sFpsPixels[y * 64 + x] = corner ? 0u : (edge ? border : bg);
            }
        }
        char buf[12];
        snprintf(buf, sizeof(buf), "%d FPS", val);
        int totalW = 0;
        for (const char *c = buf; *c; ++c) totalW += (*c == ' ') ? 4 : 6;
        if (totalW > 0) totalW -= 1;
        int penX = (64 - totalW) / 2;
        if (penX < 3) penX = 3;
        for (const char *c = buf; *c && penX + 5 < 62; ++c) {
            int gi = -1;
            if (*c >= '0' && *c <= '9') gi = *c - '0';
            else if (*c == 'F') gi = 10;
            else if (*c == 'P') gi = 11;
            else if (*c == 'S') gi = 12;
            if (gi >= 0) {
                for (int r = 0; r < 7; ++r) {
                    const u8 bits = kDigits[gi][r];
                    const int py = 4 + r;
                    for (int col = 0; col < 5; ++col) {
                        if (bits & (0x10u >> col)) {
                            sFpsPixels[(py + 1) * 64 + penX + col + 1] = 0xFF06080Au;
                            sFpsPixels[py * 64 + penX + col] = fg;
                        }
                    }
                }
            }
            penX += (*c == ' ') ? 4 : 6;
        }
        glActiveTexture(GL_TEXTURE0);
        if (!sFpsTex) {
            glGenTextures(1, &sFpsTex);
            glBindTexture(GL_TEXTURE_2D, sFpsTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, sFpsPixels);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        } else {
            glBindTexture(GL_TEXTURE_2D, sFpsTex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 64, 16, GL_RGBA, GL_UNSIGNED_BYTE, sFpsPixels);
        }
    }
    /* Crisp 2x top-right HUD pill (128x32 at x=820, y=502 in GL Y-up space). */
    FastBlitBattleQuad(sFpsTex, 820, 502, 128, 32, 0.0f, 1.0f, 1.0f, 0.0f, true);
}

void *SIM_Render(void *) {
    Vitanum_FreezePoint("render-begin");
    const int vcountAtRenderStart = sceDisplayGetVcount();
    ++sRenderFrame;
    sPresentationRasterPrepared=false;
    RefreshPresentationSync();
    RenderProfileBegin();
    Vitanum_BeginNextFrameG3();
    if (Vitanum_WidescreenEnabled() && sG3Width < 512) EnsureG3TargetWidth(512);
    const bool wide = IsWidescreenFrame();
    const bool useNativeComp = sNativeComposition;
    if (!Vitanum_ScratchMode()) sScratchSettledSlot = -1;
    Vitanum_FreezePoint("render-g3");
    G3SIM_DrawItems();
    if (s_numG3DrawsThisFrame > 0) {
        sG3DrawnBattleWide = g_vitanumBattleWideStage;
    }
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
    if (!sPressStartActive.load()) ReleasePressStartTexture();
    if (sPressStartActive.load()) {
        sNativeSceneValid = false;
        sLastFrameHadG3Draws = false;
        PresentPressStart();
    } else if (!Vitanum_FieldUIActive()) {
    if (!useNativeComp) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glViewport(0, 0, 960, 544);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    if (sMenuContextChanged.exchange(false)) {
        sNativeSceneValid = false;
        sLastFrameHadG3Draws = false;
    }
    if (useNativeComp && !Vitanum_FocusedMode() && !Vitanum_PoffinCaseView() && !Vitanum_ActingActive() && !Vitanum_DanceActive() && !Vitanum_ArcadeActive() && !Vitanum_TrainerCaseActive() && !Vitanum_TownMapMode() && !Vitanum_DressMode() && !Vitanum_CapsuleMode() && !Vitanum_ScratchMode() && !Vitanum_PCStorageMode() && !Vitanum_MiningLayoutActive() && !PoffinLayoutActive() && !Vitanum_WideMenu()->kind && !IsBattleSplitFrame() && sLastFrameHadG3Draws && sNativeSceneValid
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
        /* Only the native battle handoff waits for the destination to be composed.
         * Keep the existing fade for dev-room and original-screen applications. */
        static bool sWasSubmenu = false;
        static int sFadePhase = 0; /* 0=idle, 1=hold-black-until-ready, 2=fade-in */
        static int sHoldFrames = 0;
        static u32 sFadeInStartMs = 0;
        const bool curSubmenu = sBattleSubmenuScreenActive.load();
        const bool nativeBattle = useNativeComp && sBattleActive.load();
        static bool sBattleFade = false;
        bool submenuPresented = false;
        sBattleArenaPresented = false;
        if (sBattleFade && !nativeBattle) {
            sBattleFade = false;
            sFadePhase = 0;
            sWasSubmenu = curSubmenu;
        }
        if (sWasSubmenu != curSubmenu) {
            sWasSubmenu = curSubmenu;
            sBattleFade = nativeBattle;
            sFadePhase = 1;
            sHoldFrames = 0;
        }
        if (sFadePhase == 1 && !sBattleFade) {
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
                submenuPresented = true;
                sFast3DHandled = true;
            } else {
                BeginPresentationRaster();
                /* Always update g_vitanumBattleWideStage BEFORE DrawEngine so switching to Sub (Bag/Party) never gets stuck returning early! */
                g_vitanumBattleWideStage = (useNativeComp && IsBattleSplitFrame()) ? 1 : 0;
                // Only one physical DS screen occupies the fixed Vita viewport. Rasterize
                // that engine once, avoiding a second full-viewport draw for the hidden
                // screen. Its game logic and registers continue to update normally.
                if (const int poffinCase = Vitanum_PoffinCaseView()) {
                    g_vitanumBattleWideStage = 0;
                    PresentPoffinCaseView(poffinCase);
                } else if (Vitanum_ActingActive()) {
                    g_vitanumBattleWideStage = 0;
                    PresentActing();
                } else if (Vitanum_DanceActive()) {
                    g_vitanumBattleWideStage = 0;
                    PresentDance();
                } else if (Vitanum_ArcadeActive()) {
                    g_vitanumBattleWideStage = 0;
                    PresentBattleArcade();
                } else if (Vitanum_TrainerCaseActive()) {
                    g_vitanumBattleWideStage = 0;
                    PresentTrainerCase();
                } else if (Vitanum_TownMapMode()) {
                    g_vitanumBattleWideStage = 0;
                    PresentTownMap(*Vitanum_TownMapFrame());
                } else if (Vitanum_DressMode()) {
                    g_vitanumBattleWideStage = 0;
                    PresentDressScreen(sDressScreen.load());
                } else if (const unsigned capsuleMode = Vitanum_CapsuleMode()) {
                    g_vitanumBattleWideStage = 0;
                    PresentCapsuleScreen(capsuleMode);
                } else if (Vitanum_ScratchMode()) {
                    g_vitanumBattleWideStage = 0;
                    PresentScratchScreen(sScratchScreen.load());
                } else if (Vitanum_PCStorageMode()) {
                    g_vitanumBattleWideStage = 0;
                    DrawEngine(FALSE);
                    DrawEngine(TRUE);
                } else if(Vitanum_WideMenu()->kind){
                    const VitanumWideMenu *wm = Vitanum_WideMenu();
                    g_vitanumBattleWideStage=0;EnsureWideMenuTargets();sWideMenuSlot=(sWideMenuSlot+1)%3;
                    if (wm->kind == 2 && !wm->custom) {
                        /* Pokedex entry: only rasterize main engine when page==0 (main body shown); sub is always needed for body/footer */
                        if (!wm->page) { sWideMenuRaster=0; DrawEngine(FALSE); }
                        sWideMenuRaster=1; DrawEngine(TRUE);
                    } else {
                        sWideMenuRaster=0; DrawEngine(FALSE);
                    }
                    sWideMenuRaster=-1;}
                else if (Vitanum_MiningLayoutActive()) DrawEngine(FALSE);
                else if (const int focusMode = Vitanum_FocusedMode()) {
                    g_vitanumBattleWideStage = 0;
                    PresentFocusedApplication(focusMode);
                }
                else DrawEngine((s_reg_GX_POWCNT & 0x8000) ? SIM_GetScreensSwapped() : !SIM_GetScreensSwapped());
                G2SIM_EndRaster();
            }
        }
        if (sFadePhase == 2 && !sBattleFade) {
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
                if (Vitanum_MiningLayoutActive()) PresentMiningScreen();
                else if (PoffinLayoutActive()) PresentPoffinScreen();
                else if (IsBattleSplitFrame()) PresentBattleSplitScreen();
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
        if (sBattleFade) {
            if (sFadePhase == 1) {
                const bool ready = curSubmenu ? submenuPresented : sBattleArenaPresented;
                /* Original-screen cases such as the catching tutorial have no wide
                 * submenu canvas. Keep a bounded fallback for those paths. */
                if (++sHoldFrames >= 15 || ready) {
                    sFadePhase = 2;
                    sFadeInStartMs = SDL_GetTicks();
                    if (Vitanum_QAEnabled()) {
                        fprintf(stderr, "[battle fade] %s %s after %d frames\n",
                            curSubmenu ? "submenu" : "arena", ready ? "ready" : "fallback", sHoldFrames);
                    }
                }
            }
            if (sFadePhase == 1) {
                DrawNativeScreenTint(0.0f, 1.0f, 0, 960, 544);
            } else if (sFadePhase == 2) {
                const u32 elapsed = SDL_GetTicks() - sFadeInStartMs;
                constexpr u32 fadeMs = 200;
                if (elapsed >= fadeMs) {
                    sFadePhase = 0;
                    sBattleFade = false;
                } else {
                    const float remaining = 1.0f - (float)elapsed / fadeMs;
                    DrawNativeScreenTint(0.0f, remaining * remaining, 0, 960, 544);
                }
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
        unsigned master=s_reg_GX_MASTER_BRIGHT,mode=(master>>14)&3;
        float fadeAmount=(float)((master&31)>16?16:(master&31));
        if(!mode){
            unsigned bld=s_reg_G2_BLDCNT,bmode=(bld>>6)&3;
            if((bld&0x39u)==0x39u&&(bmode==2||bmode==3)){
                mode=bmode==2?1:2;
                unsigned amt=s_reg_G2_BLDY&31;
                fadeAmount=(float)(amt>16?16:amt);
            }
        }
        if(!mode){
            float winColor=0.0f,winAlpha=0.0f;
            if(Vitanum_GetWindowFade(&winColor,&winAlpha)){
                mode=(winColor>0.5f)?1u:2u;
                fadeAmount=winAlpha*16.0f;
            }
        }
        /* The original game owns fade timing (brightness AND window fades like Party/Bag).
         * Apply its current fade once over the ENTIRE widescreen canvas! */
        PresentQuadWithProgram(textures[slot],340,192,0,0,960,544,false,0,1,false,
            mode,fadeAmount,false,true);
    }

    DrawWideMenu();
    DrawUndergroundRadar();
    DrawPoketchOverlay();
    DrawFpsCounterOverlay();

    if (Vitanum_DevRoomUIActive()) {
        unsigned revision=0;
        const uint32_t *pixels=Vitanum_DevRoomUIPixels(&revision);
        static GLuint drTex=0;static unsigned drUploaded=0;
        if (pixels) {
            glActiveTexture(GL_TEXTURE0);
            if (!drTex) {
                glGenTextures(1,&drTex);glBindTexture(GL_TEXTURE_2D,drTex);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,480,272,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                drUploaded=revision;
            } else if (drUploaded!=revision) {
                glBindTexture(GL_TEXTURE_2D,drTex);
                glTexSubImage2D(GL_TEXTURE_2D,0,0,0,480,272,GL_RGBA,GL_UNSIGNED_BYTE,pixels);drUploaded=revision;
            }
            FastBlitBattleQuad(drTex,0,0,960,544,0,1,1,0,false);
        }
    }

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
    /* Wait for hardware VBlank ONLY if VBlank has not already advanced during this
     * SIM_Render() (prevents double-VBlank 50ms/66.7ms stalls when vglSwapBuffers
     * or heavy dual-engine composition already crossed a VBlank boundary). */
    if (s_SIM_config.vsyncEnabled && !sQANoDisplayWait && slowdown == 1) {
        Vitanum_FreezePoint("display-vblank");
        if (RenderProfileEnabled()) sRenderProfile.waitStart = SDL_GetPerformanceCounter();
        if (sceDisplayGetVcount() == vcountAtRenderStart) {
            sceDisplayWaitVblankStart();
        }
        if (RenderProfileEnabled()) sRenderProfile.waitTicks = SDL_GetPerformanceCounter() - sRenderProfile.waitStart;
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
    const int testTiming = Vitanum_DevTestTiming();
    if (testTiming) {
        static u64 previousTestFrame;
        static const double msPerTick = 1000.0 / SDL_GetPerformanceFrequency();
        const u64 now = SDL_GetPerformanceCounter();
        if (testTiming == 2 && previousTestFrame)
            Vitanum_DevTestFrame((now - previousTestFrame) * msPerTick);
        previousTestFrame = now;
    }
    if (Vitanum_AutoTestEnabled()) {
        static u64 previousAutoFrame;
        static const double msPerTick = 1000.0 / SDL_GetPerformanceFrequency();
        const u64 now = SDL_GetPerformanceCounter();
        if (previousAutoFrame) Vitanum_AutoSuiteFrame((now - previousAutoFrame) * msPerTick);
        previousAutoFrame = now;
    }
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
