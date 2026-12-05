/* Native presentation around the unchanged original raster and geometry code. */
#include "view.h"

static std::atomic<int> sScreenOverride{-1};
static std::atomic<bool> sNamingScreenActive{false};
static std::atomic<bool> sFirstRunScreenActive{false};
static char sMissingResource[512];
static u64 sNextFrame;
static u32 sRenderFrame;

SIM_config_type *SIM_GetConfigPtr() { return &s_SIM_config; }
BOOL SIM_GetScreensSwapped() {
    if (sNamingScreenActive.load() || sFirstRunScreenActive.load()) return TRUE;
    int overrideValue = sScreenOverride.load();
    return overrideValue < 0 ? s_SIM_config.swapScreens : overrideValue;
}
void SIM_SetScreensSwapped(BOOL swapped) { sScreenOverride.store(!!swapped); }
void Vitanum_SetNamingScreen(int active) {
    sNamingScreenActive.store(!!active);
    Vitanum_Log(active ? "naming: original lower-screen keyboard in center" : "naming: restored previous game view");
}
void Vitanum_SetFirstRunScreen(int active) { sFirstRunScreenActive.store(!!active); }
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
    vglWaitVblankStart(enabled ? GL_TRUE : GL_FALSE);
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

void *SIM_RenderInit(void *) {
    // The return value reports a resolution fallback, not initialization
    // success. Shader and framebuffer status below validate the actual setup.
    vglInitExtended(0, 960, 544, 8 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglSetupRuntimeShaderCompiler(SHARK_OPT_FAST, 0, 0, 0);
    vglSetSemanticBindingMode(VGL_MODE_GLOBAL);
    s_SIM_config.internalResolutionScale = 1;
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!InitializeGraphics()) Vitanum_Fatal("Original game shader initialization failed; see boot.log");
    G3SIM_DrawInit();
    SIM_Audio_Init(44100);
    Vitanum_Log("graphics and audio initialized");
    return nullptr;
}

void SIM_PreRenderVBlank() {
    /* The game and GL context stay on the same thread. The original desktop
     * presentation semaphores have no worker on Vita. */
    Vitanum_PollInput();
}

#include "vita_diagnostics.inc"
#include "vita_profile.inc"

void *SIM_Render(void *) {
    ++sRenderFrame;
    RenderProfileBegin();
    G3SIM_DrawItems();
    RenderProfileMark(PROFILE_G3);
    CaptureG3Output();
    RenderProfileMark(PROFILE_CAPTURE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glViewport(0, 0, 960, 544);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glViewport(VITANUM_CENTER_VIEW.x, VITANUM_CENTER_VIEW.y, VITANUM_CENTER_VIEW.width, VITANUM_CENTER_VIEW.height);
    glUseProgram(g2shaderProgramID);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    G2SIM_BeginRaster();
    // Only one physical DS screen occupies the fixed Vita viewport. Rasterize
    // that engine once, avoiding a second full-viewport draw for the hidden
    // screen. Its game logic and registers continue to update normally.
    DrawEngine((s_reg_GX_POWCNT & 0x8000) ? SIM_GetScreensSwapped() : !SIM_GetScreensSwapped());
    G2SIM_EndRaster();
    RenderProfileMark(PROFILE_COMPOSE);
    OS_IRQTable[OS_IE_V_BLANK - 1]();
    s_HW_INTR_CHECK_BUF |= 1;
    ++*((u32 *)HW_VBLANK_COUNT_BUF);
    RenderProfileMark(PROFILE_IRQ);
    CaptureBootFrame();
    RenderProfileMark(PROFILE_CAPTURE);

    const u64 frequency = SDL_GetPerformanceFrequency();
    const u64 now = SDL_GetPerformanceCounter();
    if (!sNextFrame || now > sNextFrame + frequency / 10) sNextFrame = now;
    sNextFrame += frequency / 60;
    while (SDL_GetPerformanceCounter() < sNextFrame) SDL_Delay(1);
    RenderProfileMark(PROFILE_PACE);
    vglSwapBuffers(GL_FALSE);
    RenderProfileMark(PROFILE_SWAP);
    static bool firstPresent = true;
    if (firstPresent) {
        Vitanum_Log("first original game frame submitted to the display queue");
        firstPresent = false;
    }
    s_numG3DrawsThisFrame = 0;
    s_curPolygonAttr.alpha = 1.0f;

    glBindFramebuffer(GL_FRAMEBUFFER, g3FrameBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, g3RenderBufferId);
    glViewport(0, (s_reg_GX_POWCNT >> 15) ? 192 : 0, 256, 192);
    glUseProgram(g3shaderProgramID);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    glFrontFace(GL_CW);
    RenderProfileMark(PROFILE_RESTORE);
    RenderProfileEnd();
    return nullptr;
}

void SIM_PostRenderVBlank() {
    if (G3SIM_SwapBuffersCalledThisFrame()) {
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        G3SIM_ResetSwapBuffersCall();
    }
    s_reg_GX_VCOUNT = 0;
}
