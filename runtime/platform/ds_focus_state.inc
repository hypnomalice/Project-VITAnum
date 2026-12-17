#include "ds_focus.h"

extern "C" int Vitanum_UndergroundTrapScreen(void);

static const void *sFocusOwner;
static std::atomic<int> sFocusApplication{VITANUM_FOCUS_NONE};
static std::atomic<int> sFocusModal{VITANUM_FOCUS_NONE};
static std::atomic<bool> sFocusDetail{false};
static std::atomic<unsigned> sFocusGeneration{0};
static bool sFocusRaster;

extern "C" void Vitanum_FocusApplication(const void *owner, int mode)
{
    if (sFocusOwner == owner && sFocusApplication.load() == mode) return;
    sFocusOwner = owner;
    sFocusDetail.store(false);
    sFocusApplication.store(mode);
    ++sFocusGeneration;
    sMenuContextChanged.store(true);
}

void Vitanum_FocusModal(int mode, int active)
{
    if (active) sFocusModal.store(mode);
    else if (sFocusModal.load() == mode) sFocusModal.store(VITANUM_FOCUS_NONE);
    else return;
    ++sFocusGeneration;
    sMenuContextChanged.store(true);
}

int Vitanum_FocusedMode(void)
{
    if (!Vitanum_FieldUIAllowed() || sBattleActive.load() || sNamingScreenActive.load()
        || sScratchScreen.load() || sCapsuleScreen.load() || sDressScreen.load() || sPCStorageScreen.load()
        || sBagScreenActive.load() || Vitanum_WideMenu()->kind) return VITANUM_FOCUS_NONE;
    const int modal = sFocusModal.load();
    if (modal) return modal;
    if (sUndergroundCamera.load()) {
        const int trap = Vitanum_UndergroundTrapScreen();
        if (trap) return trap == 2 ? VITANUM_FOCUS_BLOW_TRAP : VITANUM_FOCUS_TRAP;
    }
    return sFocusApplication.load();
}

static bool FocusMapRegion(const VitanumFocusRegion &region, int x, int y, VitanumTouchPoint *point)
{
    const auto &target = region.vita;
    const auto &source = region.original;
    if (x < target.x || x >= target.x + target.width || y < target.y || y >= target.y + target.height)
        return false;
    point->x = source.x + (x - target.x) * source.width / target.width;
    point->y = source.y + (y - target.y) * source.height / target.height;
    return true;
}

int Vitanum_FocusInput(unsigned *buttons, unsigned *brief, int x, int y, VitanumTouchPoint *point)
{
    static bool held, ownsContact, previousChord, rowanPadGate;
    static int pressedMode, previousMode, pressedRegion;
    static unsigned pressedGeneration;
    static bool pressedSub;
    const int mode = Vitanum_FocusedMode();
    const bool mainOnTop = (s_reg_GX_POWCNT & 0x8000u) != 0;
    bool detail = sFocusDetail.load() && Vitanum_FocusHasDetail(mode);
    bool sub = Vitanum_FocusUsesSub(mode, detail, mainOnTop);
    const bool touching = x >= 0 && y >= 0;
    const bool newTouch = touching && !held;
    const unsigned generation = sFocusGeneration.load();
    const bool chord = (*buttons & 0x300u) == 0x300u || (*brief & 0x300u) == 0x300u;
    const bool newChord = chord && !previousChord;
    const bool changedMode = mode != previousMode;
    const bool previousFocused = previousMode != VITANUM_FOCUS_NONE;
    previousChord = chord;
    previousMode = mode;
    held = touching;
    if (!touching) ownsContact = false;

    if (mode != VITANUM_FOCUS_ROWAN && rowanPadGate) {
        if (!(*buttons & 3u)) rowanPadGate = false;
        *buttons &= ~3u;
        *brief &= ~3u;
    }
    if (!mode) return touching && ownsContact ? 1 : 0;
    if (Vitanum_FocusHasDetail(mode)) {
        if (chord) {
            *buttons &= ~0x300u;
            *brief &= ~0x300u;
        }
        if ((newChord && !changedMode) || (newTouch && x >= 840 && x < 952 && y >= 470 && y < 528)) {
            sFocusDetail.store(!detail);
            sMenuContextChanged.store(true);
            if (touching) ownsContact = true;
            pressedRegion = -2;
            return 1;
        }
    }
    // Preserve Rowan's own touch response and yes/no animation for either input method.
    if (mode == VITANUM_FOCUS_ROWAN) {
        const unsigned choices = (*buttons | *brief) & 3u;
        rowanPadGate = choices != 0;
        *buttons &= ~3u;
        *brief &= ~3u;
        if (choices && !touching) {
            point->x = 120;
            point->y = (choices & 2u) ? 120 : 80;
            return 2;
        }
    }
    if (!touching) return 1;
    const VitanumFocusRegion *regions;
    unsigned count = !detail && mode != VITANUM_FOCUS_WOBBUFFET ? Vitanum_FocusRegions(mode, &regions) : 0;
    if (newTouch) {
        pressedMode = mode;
        pressedSub = sub;
        pressedGeneration = generation;
        pressedRegion = -2;
        ownsContact = true;
        for (unsigned i = 0; i < count; ++i) {
            if (FocusMapRegion(regions[i], x, y, point)) {
                pressedRegion = i;
                break;
            }
        }
        const bool nativeTouch = sub == mainOnTop;
        const bool gameplayTouch = mode == VITANUM_FOCUS_BERRY || mode == VITANUM_FOCUS_DECORATION
            || mode == VITANUM_FOCUS_TRAP || mode == VITANUM_FOCUS_BLOW_TRAP;
        if (pressedRegion == -2 && mode != VITANUM_FOCUS_ROWAN && (nativeTouch || gameplayTouch)
            && Vitanum_MapCenterTouch(x, y, point)) pressedRegion = -1;
    } else if (changedMode && !previousFocused) {
        ownsContact = true;
        pressedRegion = -2;
    }
    if (!ownsContact || pressedGeneration != generation || pressedMode != mode || pressedSub != sub) return 1;
    if (pressedRegion == -1 && Vitanum_MapCenterTouch(x, y, point)) return 2;
    if (pressedRegion >= 0 && (unsigned)pressedRegion < count && FocusMapRegion(regions[pressedRegion], x, y, point))
        return 2;
    return 1;
}

extern "C" void Vitanum_FocusRowanPrompt(int active)
{
    Vitanum_FocusModal(VITANUM_FOCUS_ROWAN, active);
}

extern "C" void Vitanum_FocusDecoration(int active)
{
    Vitanum_FocusModal(VITANUM_FOCUS_DECORATION, active);
}
