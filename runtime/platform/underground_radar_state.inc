#include "underground_radar_view.h"

static VitanumPoketchState sUndergroundRadar;
static std::atomic<bool> sUndergroundRadarReady{false}, sUndergroundRadarPulse{false};
static bool sUndergroundRadarRaster;

static bool UndergroundRadarContext()
{
    const bool mainOnTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    return sNativeComposition && Vitanum_WidescreenEnabled() && sUndergroundCamera.load()
        && sUndergroundRadarReady.load() && mainOnTop != (SIM_GetScreensSwapped() != FALSE)
        && !Vitanum_FocusedMode() && !sMenuScreens.load() && !sDevMenuScreenActive.load() && !sBattleSubmenuScreenActive.load()
        && !sBagScreenActive.load() && !sMiningScreenActive.load() && !Vitanum_DevToolsActive();
}

void Vitanum_SetUndergroundRadarReady(int ready)
{
    sUndergroundRadarReady.store(ready != 0);
    if (!ready) sUndergroundRadarPulse.store(false);
}

int Vitanum_TakeUndergroundRadarPulse()
{
    return sUndergroundRadarPulse.exchange(false);
}

static int UndergroundRadarTop(float progress)
{
    return VITANUM_RADAR_Y + int((1.0f - progress)*(544 - VITANUM_RADAR_Y + 12) + 0.5f);
}

int Vitanum_UndergroundRadarInput(unsigned buttons, int x, int y, int allow, int *captureTouch)
{
    auto &state = sUndergroundRadar;
    const u32 now = SDL_GetTicks();
    const bool context = allow && UndergroundRadarContext();
    const unsigned pressed = buttons & ~state.previous;
    state.previous = buttons;
    float value = VitanumPoketch_Value(&state, now);
    if (!context) {
        state.open = 0;
        state.from = 0;
        state.start = now;
        value = 0;
    } else if ((pressed & 0x200u) && !(buttons & 8u)) {
        state.from = value;
        state.open ^= 1;
        state.start = now;
    }

    if (x < 0 || y < 0) {
        state.touchDown = 0;
        state.touchEligible = 0;
    } else if (!state.touchDown) {
        state.touchDown = 1;
        const int top = UndergroundRadarTop(value);
        state.touchEligible = context && value > 0 && x >= VITANUM_RADAR_X
            && x < VITANUM_RADAR_X + VITANUM_RADAR_W && y >= top && y < top + VITANUM_RADAR_H;
        if (state.touchEligible && state.open && value >= 1.0f) sUndergroundRadarPulse.store(true);
    }
    *captureTouch = state.touchEligible;
    return context;
}
