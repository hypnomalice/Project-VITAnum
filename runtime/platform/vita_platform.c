#include "vita_platform.h"
#include "auto_suite.h"
#include "view.h"
#include "town_map_view.h"
#include "trainer_case_view.h"
#include "arcade_view.h"
#include "dance_view.h"
#include "acting_view.h"
#include "poffin_case_view.h"
#include "underground_radar_view.h"

static int sTownTouchX = -1, sTownTouchY = -1;

int Vitanum_TownMapContact(int *x, int *y)
{
    *x = sTownTouchX;
    *y = sTownTouchY;
    return *x >= 0 && *y >= 0;
}
#include "dev_tools.h"
#include "ds_focus.h"
#include "poketch_overlay.h"
#include "wide_menu.h"
#include "wide_menu_input.h"
#include "battle_controls.h"
#include "bag_controls.h"
#include "menu_controls.h"
#include "field_ui.h"
#include "first_run_settings.h"
#include <nitro.h>
#include <simulator/sim.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

extern TPData s_tpData;
extern void Vitanum_CaptureTouchSample(const TPData *sample);
void Vitanum_ReadGameTouch(TPData *point)
{
    *point = s_tpData;
}

static int sRowanBallTouch;

void Vitanum_SetRowanBallTouch(int active)
{
    if (!!active != sRowanBallTouch)
        Vitanum_Log(active ? "Rowan: central tap opens the Poke Ball" : "Rowan: Poke Ball tap routing ended");
    sRowanBallTouch = !!active;
}

void Vitanum_WaitExtraVBlank(void)
{
    sceDisplayWaitVblankStart();
    ++*((u32 *)HW_VBLANK_COUNT_BUF);
}

void Vitanum_Log(const char *message)
{
    fprintf(stderr, "[vitanum] %s\n", message);
}

void Vitanum_Fatal(const char *message)
{
    fprintf(stderr, "[vitanum] FATAL: %s\n", message);
    fflush(NULL);
    // Do not run SDL atexit cleanup while original SDK workers are alive.
    sceKernelExitProcess(EXIT_FAILURE);
}

#include "vita_freeze_trace.inc"

int Vitanum_PlatformInit(void)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_TIMER | SDL_INIT_AUDIO) != 0) {
        Vitanum_Log(SDL_GetError());
        return 0;
    }
    if (sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG) < 0) return 0;
    if (sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START) < 0) return 0;
    Vitanum_StartFreezeTrace();
    return 1;
}

#include "dev_replay.inc"
#include "qa_input.inc"

static int sInputPolledThisFrame;
static unsigned sPoffinStick = 0x8080u;
static int sCapsuleTouchX = -1, sCapsuleTouchY = -1;

int Vitanum_GetCapsuleDragPoint(int *x, int *y)
{
    *x = sCapsuleTouchX;
    *y = sCapsuleTouchY;
    return *x >= 0 && *y >= 0;
}

int Vitanum_GetPoffinStick(uint16_t *x, uint16_t *y)
{
    const unsigned stick = __atomic_load_n(&sPoffinStick, __ATOMIC_RELAXED);
    VitanumTouchPoint point;
    if (!Vitanum_MapPoffinStick(stick & 255u, stick >> 8, &point))
        return 0;
    *x = point.x;
    *y = point.y;
    return 1;
}

static u32 Vitanum_MapVitaButtons(const SceCtrlData *controller, u32 *stickDirState)
{
    u32 buttons = 0;
    const bool classic = Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS);
    const struct { u32 vita, ds; } map[] = {
        {SCE_CTRL_CROSS, classic ? PAD_BUTTON_B : PAD_BUTTON_A},
        {SCE_CTRL_CIRCLE, classic ? PAD_BUTTON_A : PAD_BUTTON_B},
        {SCE_CTRL_TRIANGLE, PAD_BUTTON_X}, {SCE_CTRL_SQUARE, PAD_BUTTON_Y},
        {SCE_CTRL_UP, PAD_KEY_UP}, {SCE_CTRL_DOWN, PAD_KEY_DOWN},
        {SCE_CTRL_LEFT, PAD_KEY_LEFT}, {SCE_CTRL_RIGHT, PAD_KEY_RIGHT},
        {SCE_CTRL_LTRIGGER, PAD_BUTTON_L}, {SCE_CTRL_RTRIGGER, PAD_BUTTON_R},
        {SCE_CTRL_START, PAD_BUTTON_START}, {SCE_CTRL_SELECT, PAD_BUTTON_SELECT},
    };
    for (unsigned int i = 0; i < sizeof(map) / sizeof(map[0]); ++i)
        if (controller->buttons & map[i].vita) buttons |= map[i].ds;
    /* Clean 4-way dominant-axis left analog stick with hysteresis (engage >= 56,
     * release < 38) so deadzone edge jitter never double-triggers menu moves. */
    const int dx = (int)controller->lx - 128;
    const int dy = (int)controller->ly - 128;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    const int mag = adx >= ady ? adx : ady;
    u32 curStick = stickDirState ? *stickDirState : 0u;
    if (curStick != 0u) {
        if (mag < 38) {
            curStick = 0u;
        } else if (adx >= ady + 12) {
            curStick = (dx < 0) ? PAD_KEY_LEFT : PAD_KEY_RIGHT;
        } else if (ady >= adx + 12) {
            curStick = (dy < 0) ? PAD_KEY_UP : PAD_KEY_DOWN;
        }
    } else if (mag >= 56) {
        if (adx >= ady) {
            curStick = (dx < 0) ? PAD_KEY_LEFT : PAD_KEY_RIGHT;
        } else {
            curStick = (dy < 0) ? PAD_KEY_UP : PAD_KEY_DOWN;
        }
    }
    if (stickDirState) *stickDirState = curStick;
    buttons |= curStick;
    return buttons;
}

static volatile int sDisplayTapRawHeld = 0;
static volatile int sDisplayTapRawEdge = 0;

void Vitanum_SampleDisplayTap(int *outPressed, int *outHeld)
{
    int edge = __atomic_exchange_n(&sDisplayTapRawEdge, 0, __ATOMIC_ACQ_REL);
    int held = __atomic_load_n(&sDisplayTapRawHeld, __ATOMIC_ACQUIRE);
    if (outPressed) *outPressed = edge;
    if (outHeld) *outHeld = held;
}

static void Vitanum_UpdateDisplayTap(int active)
{
    static int sPrevTapActive = 0;
    if (active && !sPrevTapActive) {
        __atomic_store_n(&sDisplayTapRawEdge, 1, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&sDisplayTapRawHeld, active ? 1 : 0, __ATOMIC_RELEASE);
    sPrevTapActive = active ? 1 : 0;
}

void Vitanum_PollInput(void)
{
    static VitanumTouchContact contact;
    static VitanumPCContact pcContact;
    sInputPolledThisFrame = 1;
    Vitanum_BattleControlsTick();
    Vitanum_BagControlsTick();
    Vitanum_MenuControlsTick();
    static u32 previousButtons;
    static u32 sStickDirState;
    static u64 sLastCtrlTimeStamp;
    static int sHasCtrlTimeStamp;
    SceCtrlData samples[4];
    u32 buttons = 0;
    u32 briefTapButtons = 0;
    int latestIdx = 0;
    int count = sceCtrlPeekBufferPositive(0, samples, 4);
    if (count > 0) {
        /* Pick the newest hardware sample by timeStamp (independent of ring order)
         * and ONLY inspect strictly newer intermediate samples for brief taps.
         * Never re-read an already-processed stale sample on consecutive polls,
         * which previously manufactured phantom presses on button release. */
        u64 maxTs = samples[0].timeStamp;
        for (int i = 1; i < count; ++i) {
            if (samples[i].timeStamp >= maxTs) {
                maxTs = samples[i].timeStamp;
                latestIdx = i;
            }
        }
        if (sHasCtrlTimeStamp) {
            /* Collect strictly newer intermediate samples in chronological order
             * without mutating hysteresis state for already-seen samples. */
            u32 scanStick = sStickDirState;
            for (int pass = 0; pass < count; ++pass) {
                int best = -1;
                u64 bestTs = 0;
                for (int i = 0; i < count; ++i) {
                    if (samples[i].timeStamp <= sLastCtrlTimeStamp) continue;
                    if (best < 0 || samples[i].timeStamp < bestTs) {
                        best = i;
                        bestTs = samples[i].timeStamp;
                    }
                }
                if (best < 0) break;
                u32 mapped = Vitanum_MapVitaButtons(&samples[best], &scanStick);
                if (best != latestIdx) {
                    briefTapButtons |= mapped;
                }
                sLastCtrlTimeStamp = bestTs;
            }
            sStickDirState = scanStick;
            buttons = Vitanum_MapVitaButtons(&samples[latestIdx], &sStickDirState);
        } else {
            sHasCtrlTimeStamp = 1;
            sLastCtrlTimeStamp = maxTs;
            buttons = Vitanum_MapVitaButtons(&samples[latestIdx], &sStickDirState);
        }
    }
    buttons = QAButtons(Vitanum_ReplayButtons(buttons));
    if (Vitanum_AutoTestEnabled()) briefTapButtons = 0;
    const unsigned stick = Vitanum_AutoTestEnabled() ? Vitanum_AutoSuiteStick()
        : count > 0 && !sQAOwnsInput ? samples[latestIdx].rx | ((unsigned)samples[latestIdx].ry << 8) : 0x8080u;
    __atomic_store_n(&sPoffinStick, stick, __ATOMIC_RELAXED);
    /* A chord must exist in one physical sample, never be manufactured by
     * OR-ing an old Start sample with a newer R-only sample. (R+Start = 0x108) */
    unsigned devButtons=buttons;
    if(Vitanum_DevToolsActive())devButtons|=briefTapButtons&~0x108u;
    if((briefTapButtons&0x108u)==0x108u)devButtons|=0x108u;
    s_tpData.touch=0;s_tpData.validity=TP_VALIDITY_VALID;
    SceTouchData touch;VitanumTouchPoint point;int x=-1,y=-1;
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&touch,1)>0&&touch.reportNum){x=touch.report[0].x/2;y=touch.report[0].y/2;}
    if(sQAOwnsInput){x=sQATouchActive&&sQADisplayTouch?sQAX:-1;y=sQATouchActive&&sQADisplayTouch?sQAY:-1;}
    int devOwns=Vitanum_DevToolsInput(devButtons),poketchX=-1,poketchY=-1;
    int poketchOwns=Vitanum_PoketchOverlayInput(buttons,x,y,!devOwns,&poketchX,&poketchY);
    int radarTouch = 0;
    const int radarOwnsL = Vitanum_UndergroundRadarInput(buttons, x, y, !devOwns && !poketchOwns, &radarTouch);
    if(devOwns){
        Vitanum_UpdateDisplayTap(0);
        VitanumTouchPoint ignored;Vitanum_RouteDisplayContact(&contact,-1,-1,SIM_GetScreensSwapped(),sRowanBallTouch,&ignored);
        __atomic_store_n(&s_reg_PAD_PRESSED,0,__ATOMIC_RELEASE);__atomic_store_n(&s_reg_PAD_EXTRA_PRESSED,0,__ATOMIC_RELEASE);
        Vitanum_CaptureTouchSample(&s_tpData);
        s_reg_PAD_KEYINPUT=0x3ff;s_reg_PAD_EXTRA_KEYINPUT=PAD_EXTRA_BUTTON_MASK;*(vu16 *)HW_BUTTON_XY_BUF|=0x0c00;previousButtons=0;return;
    }
    if(poketchOwns){
        /* The watch owns its screen contact, not the player's movement/run
         * buttons. Only L is consumed by this overlay. Menus/tasks still
         * dismiss it through the original field context checks. */
        if(poketchX>=0){s_tpData.x=poketchX;s_tpData.y=poketchY;s_tpData.touch=1;}
        VitanumTouchPoint ignored;Vitanum_RouteDisplayContact(&contact,-1,-1,SIM_GetScreensSwapped(),sRowanBallTouch,&ignored);
        x=-1;y=-1;buttons&=~PAD_BUTTON_L;briefTapButtons&=~PAD_BUTTON_L;
    }
    if(Vitanum_DevToolsContext()==1){buttons&=~PAD_BUTTON_L;briefTapButtons&=~PAD_BUTTON_L;}
    unsigned focusButtons = buttons, focusBrief = briefTapButtons;
    const int focusedTouch = Vitanum_FocusInput(&focusButtons, &focusBrief, x, y, &point);
    buttons = focusButtons;
    briefTapButtons = focusBrief;
    if (focusedTouch) {
        if (focusedTouch == 2) {
            s_tpData.x = point.x;
            s_tpData.y = point.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static bool townWasActive, touchWasHeld, townWaitRelease;
    const bool townActive = Vitanum_TownMapMode() != 0;
    const bool townTouching = x >= 0 && y >= 0;
    if (!townTouching) townWaitRelease = false;
    else if (touchWasHeld && townWasActive != townActive) townWaitRelease = true;
    townWasActive = townActive;
    touchWasHeld = townTouching;
    sTownTouchX = sTownTouchY = -1;
    if (townActive) {
        if (!townWaitRelease && townTouching && x < 960 && y < 544) {
            sTownTouchX = x;
            sTownTouchY = y;
            s_tpData.x = x * 256 / 960;
            s_tpData.y = y * 192 / 544;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static bool trainerWasActive, trainerHeld;
    static unsigned trainerContact, trainerPrevButtons;
    const bool trainerActive = Vitanum_TrainerCaseActive() != 0;
    const bool trainerTouch = x >= 0 && y >= 0;
    if (!trainerTouch || trainerWasActive != trainerActive) trainerContact = 0;
    if (!trainerActive) trainerPrevButtons = buttons;
    if (trainerActive) {
        const unsigned trEdge = buttons & ~trainerPrevButtons;
        trainerPrevButtons = buttons;
        const bool hasExtraCase = Vitanum_CustomEnc_HasExtraCaseActive() != 0;
        const bool extraOpen = Vitanum_ExtraCaseOpen() != 0;
        if (hasExtraCase && (trEdge & (PAD_BUTTON_L | PAD_BUTTON_Y))) {
            Vitanum_SetExtraCaseOpen(!extraOpen);
            buttons &= ~(PAD_BUTTON_L | PAD_BUTTON_Y);
            briefTapButtons &= ~(PAD_BUTTON_L | PAD_BUTTON_Y);
        } else if (extraOpen && (trEdge & (PAD_BUTTON_B | PAD_BUTTON_A))) {
            Vitanum_SetExtraCaseOpen(0);
            buttons &= ~(PAD_BUTTON_B | PAD_BUTTON_A);
            briefTapButtons &= ~(PAD_BUTTON_B | PAD_BUTTON_A);
        } else if (extraOpen) {
            buttons &= ~(PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_X | PAD_BUTTON_Y | PAD_BUTTON_L);
            briefTapButtons &= ~(PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_X | PAD_BUTTON_Y | PAD_BUTTON_L);
        }
        if (trainerTouch && !trainerHeld) {
            if (hasExtraCase && x >= 8 && x < 120 && y >= 204 && y < 326) {
                Vitanum_SetExtraCaseOpen(!extraOpen);
                trainerContact = 3;
            } else if (extraOpen && x >= 842 && y >= 204 && y < 326) {
                Vitanum_SetExtraCaseOpen(0);
                trainerContact = 1;
            } else if (extraOpen && !(x >= 224 && x < 736 && y >= 84 && y < 530)) {
                Vitanum_SetExtraCaseOpen(0);
                trainerContact = 3;
            } else if (extraOpen) {
                trainerContact = 3;
            } else if (x >= 842 && y >= 204 && y < 326) trainerContact = 1;
            else if (Vitanum_TrainerCaseTouchReady() && x >= VITANUM_CASE_X && y >= VITANUM_CASE_Y
                && x < VITANUM_CASE_X + VITANUM_CASE_DS_W*VITANUM_CASE_SCALE
                && y < VITANUM_CASE_Y + VITANUM_CASE_VISIBLE_TRAY*VITANUM_CASE_SCALE) trainerContact = 2;
        }
        if (trainerContact == 1) {
            s_tpData.x = 136;
            s_tpData.y = 168;
            s_tpData.touch = 1;
        } else if (trainerContact == 2 && Vitanum_TrainerCaseTouchReady()
            && x >= VITANUM_CASE_X && y >= VITANUM_CASE_Y
            && x < VITANUM_CASE_X + VITANUM_CASE_DS_W*VITANUM_CASE_SCALE
            && y < VITANUM_CASE_Y + VITANUM_CASE_VISIBLE_TRAY*VITANUM_CASE_SCALE) {
            s_tpData.x = (x - VITANUM_CASE_X)/VITANUM_CASE_SCALE;
            s_tpData.y = (y - VITANUM_CASE_Y)/VITANUM_CASE_SCALE;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    trainerWasActive = trainerActive;
    trainerHeld = trainerTouch;
    if (radarTouch) x = y = -1;
    if (radarOwnsL) {
        buttons &= ~PAD_BUTTON_L;
        briefTapButtons &= ~PAD_BUTTON_L;
    }
    static bool arcadeHeld, arcadeCaptured, arcadeStopContact;
    const bool arcadeTouch = x >= 0 && y >= 0;
    const bool arcadeActive = Vitanum_ArcadeActive();
    if (!arcadeTouch) {
        arcadeCaptured = false;
        arcadeStopContact = false;
    } else if (!arcadeHeld && arcadeActive) {
        const int dx = x - VITANUM_ARCADE_STOP_X;
        const int dy = y - VITANUM_ARCADE_STOP_Y;
        const int radius = VITANUM_ARCADE_STOP_SIZE / 2;
        arcadeCaptured = true;
        arcadeStopContact = Vitanum_ArcadeStopReady() && dx*dx + dy*dy <= radius*radius;
    }
    arcadeHeld = arcadeTouch;
    if (arcadeActive || arcadeCaptured) {
        if (arcadeActive && arcadeStopContact && Vitanum_ArcadeStopReady()) {
            s_tpData.x = 128;
            s_tpData.y = 96;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static bool poffinCaseHeld, poffinCaseCaptured, poffinFilterContact;
    const int poffinCaseView = Vitanum_PoffinCaseView();
    const bool poffinCaseTouch = x >= 0 && y >= 0;
    int filterX = 0, filterY = 0;
    const bool onPoffinFilters = poffinCaseView == VITANUM_POFFIN_VIEW_CASE
        && Vitanum_MapPoffinFilters(x, y, &filterX, &filterY);
    if (!poffinCaseTouch) {
        poffinCaseCaptured = false;
        poffinFilterContact = false;
    } else if (!poffinCaseHeld && poffinCaseView) {
        poffinCaseCaptured = true;
        poffinFilterContact = onPoffinFilters;
    } else if (poffinCaseView != VITANUM_POFFIN_VIEW_CASE) {
        poffinFilterContact = false;
    }
    poffinCaseHeld = poffinCaseTouch;
    if (poffinCaseView || poffinCaseCaptured) {
        if (poffinFilterContact) {
            // Keep the native contact held across gaps, so sliding back cannot register a new press.
            s_tpData.x = filterX;
            s_tpData.y = filterY;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static bool actingHeld, actingCaptured;
    static int actingControl = -1, actingContactMenu = VITANUM_ACTING_STAGE;
    const bool actingTouch = x >= 0 && y >= 0;
    const bool actingActive = Vitanum_ActingActive();
    const int actingMenu = Vitanum_ActingMenu();
    const VitanumActingControl *actingControls = actingMenu == VITANUM_ACTING_MOVES ? VITANUM_ACTING_MOVE_CARDS
        : actingMenu == VITANUM_ACTING_JUDGES ? VITANUM_ACTING_JUDGE_CARDS : NULL;
    if (!actingTouch) {
        actingCaptured = false;
        actingControl = -1;
    } else if (!actingHeld && actingActive) {
        actingCaptured = true;
        actingContactMenu = actingMenu;
        actingControl = actingControls ? Vitanum_ActingControlAt(actingControls, x, y) : -1;
    } else if (actingContactMenu != actingMenu) {
        actingControl = -1;
    }
    actingHeld = actingTouch;
    if (actingActive || actingCaptured) {
        if (actingControls && actingControl >= 0) {
            s_tpData.x = actingControls[actingControl].touchX;
            s_tpData.y = actingControls[actingControl].touchY;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static bool danceHeld, danceCaptured;
    static int dancePad = -1;
    const bool danceTouch = x >= 0 && y >= 0;
    const bool danceActive = Vitanum_DanceActive();
    const bool danceControls = Vitanum_DanceControls();
    if (!danceTouch) danceCaptured = false;
    if (!danceTouch || !danceControls) dancePad = -1;
    if (danceTouch && !danceHeld && danceActive) {
        danceCaptured = true;
        if (danceControls && y >= VITANUM_DANCE_PAD_Y - VITANUM_DANCE_PAD_SIZE/2
            && y < VITANUM_DANCE_PAD_Y + VITANUM_DANCE_PAD_SIZE/2) {
            for (int i = 0; i < VITANUM_DANCE_PAD_COUNT; ++i) {
                const int dx = x - VITANUM_DANCE_PADS[i].x;
                if (dx >= -VITANUM_DANCE_PAD_SIZE/2 && dx < VITANUM_DANCE_PAD_SIZE/2) {
                    dancePad = i;
                    break;
                }
            }
        }
    }
    danceHeld = danceTouch;
    if (danceActive || danceCaptured) {
        if (danceControls && dancePad >= 0) {
            s_tpData.x = VITANUM_DANCE_PADS[dancePad].touchX;
            s_tpData.y = VITANUM_DANCE_PADS[dancePad].touchY;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    const unsigned dressMode = Vitanum_DressMode();
    static bool dressHeld, dressBlocked;
    static unsigned lastDressMode;
    const bool dressContact = x >= 0 && y >= 0;
    if (!dressContact) dressBlocked = false;
    else if (dressHeld && lastDressMode != dressMode) dressBlocked = true;
    dressHeld = dressContact;
    lastDressMode = dressMode;
    if (dressMode) {
        if (!dressBlocked && Vitanum_MapDressTouch(dressMode, x, y, &point)) {
            s_tpData.x = point.x;
            s_tpData.y = point.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    const unsigned capsuleMode = Vitanum_CapsuleMode();
    static unsigned previousCapsuleMode;
    static bool capsuleTouchBlocked;
    static bool wasTouchingCapsule;
    const bool touchingCapsule = x >= 0 && y >= 0;
    if (!touchingCapsule)
        capsuleTouchBlocked = false;
    else if (capsuleMode == VITANUM_CAPSULE_TEST || (wasTouchingCapsule && capsuleMode != previousCapsuleMode))
        capsuleTouchBlocked = true;
    wasTouchingCapsule = touchingCapsule;
    previousCapsuleMode = capsuleMode;
    sCapsuleTouchX = sCapsuleTouchY = -1;
    if (capsuleMode) {
        if (!capsuleTouchBlocked && Vitanum_MapCapsuleTouch(capsuleMode, Vitanum_CapsuleDragging(), x, y, &point)) {
            sCapsuleTouchX = x;
            sCapsuleTouchY = y;
            s_tpData.x = point.x;
            s_tpData.y = point.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    const unsigned scratchMode = Vitanum_ScratchMode();
    static unsigned scratchContactMode;
    if (scratchMode) {
        if (x < 0 || y < 0) {
            scratchContactMode = 0;
        } else {
            if (!scratchContactMode) scratchContactMode = scratchMode;
            if (scratchContactMode == scratchMode && Vitanum_MapScratchTouch(scratchMode, x, y, &point)) {
                s_tpData.x = point.x;
                s_tpData.y = point.y;
                s_tpData.touch = 1;
            }
        }
        x = y = -1;
    } else {
        scratchContactMode = 0;
    }
    const int pcMode = Vitanum_PCStorageMode();
    if (pcMode) {
        if (Vitanum_RoutePCContact(&pcContact, x, y, pcMode == 2,
                Vitanum_PCDialActive(), &point)) {
            s_tpData.x = point.x;
            s_tpData.y = point.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    } else {
        pcContact = (VitanumPCContact){0};
    }
    const bool poffinPrompt = Vitanum_PoffinPromptActive();
    if (poffinPrompt) {
        if (Vitanum_RouteDisplayContact(&contact, x, y, true, false, &point)
                && Vitanum_MapPoffinPrompt(x, y, &point)) {
            s_tpData.x = point.x;
            s_tpData.y = point.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    const int mining = Vitanum_MiningLayoutActive();
    if (mining) {
        VitanumTouchPoint miningPoint;
        int shakeX, shakeY;
        Vitanum_GetMiningShake(&shakeX, &shakeY);
        const bool touching = x >= 0 && y >= 0;
        if (Vitanum_RouteMiningContact(&contact,
                touching ? x - shakeX : -1, touching ? y - shakeY : -1, &miningPoint)) {
            s_tpData.x = miningPoint.x;
            s_tpData.y = miningPoint.y;
            s_tpData.touch = 1;
        }
        x = y = -1;
    }
    static VitanumWideContact wideContact;int wideSlot=-1;
    const VitanumWideMenu *wideMenu=Vitanum_WideMenu();
    static int wasDexTouch, dexTouchRegion, dexPanelChordHeld;
    int touching = x >= 0 && y >= 0;
    const unsigned dexPanelChord = PAD_BUTTON_L | PAD_BUTTON_R;
    const int dexPanelPressed = (buttons & dexPanelChord) == dexPanelChord
        || (briefTapButtons & dexPanelChord) == dexPanelChord;
    if (wideMenu->kind == 2 && !wideMenu->custom) {
        if (dexPanelPressed) {
            if (!dexPanelChordHeld) Vitanum_WideDexTogglePanel();
            buttons &= ~dexPanelChord;
            briefTapButtons &= ~dexPanelChord;
            dexTouchRegion = 0;
        }
        int wx = x * 408 / 960, wy = y * 232 / 544;
        if (touching && !wasDexTouch) {
            dexTouchRegion = 0;
            if (wx >= 76 && wx < 332)
                dexTouchRegion = wy >= 192 ? 1 : (wideMenu->page ? 2 : 0);
        }
        if (touching && wx >= 76 && wx < 332 &&
            ((dexTouchRegion == 1 && wy >= 192) || (dexTouchRegion == 2 && wy < 192))) {
            s_tpData.x = wx - 76;
            s_tpData.y = dexTouchRegion == 1 ? wy - 192 : wy;
            s_tpData.touch = 1;
        }
        x = y = -1;
    } else {
        dexTouchRegion = 0;
    }
    wasDexTouch = touching;
    dexPanelChordHeld = dexPanelPressed;
    if(VitanumWide_Contact(&wideContact,wideMenu,x,y,&wideSlot)){
        if(wideSlot>=0){const VitanumWideTab *t=&wideMenu->tabs[wideSlot];s_tpData.x=wideMenu->kind==1?Vitanum_MenuControls()->actions[wideSlot].target.x:t->sx;s_tpData.y=wideMenu->kind==1?Vitanum_MenuControls()->actions[wideSlot].target.y:t->sy;s_tpData.touch=1;}
        x=-1;y=-1;
    }
    if(Vitanum_FieldUITouch(x,y)){x=-1;y=-1;}
    const VitanumMenuControls *menu=Vitanum_MenuControls();
    const int menuOwns=menu->active && menu->lifetime;
    if(menuOwns)Vitanum_BattleControlsClear();
    const VitanumBattleSubmenu *bsub=Vitanum_BattleSubmenu();
    const int bsubOwns=(bsub->active != VITANUM_SUBMENU_NONE);
    Vitanum_BattleSubmenuTouch(x,y);
    Vitanum_BattleControlsTouch(x,y);
    VitanumTouchPoint centerPoint;
    int centerTouch=(mining || poffinPrompt || bsubOwns) ? 0 : Vitanum_RouteDisplayContact(&contact,x,y,
        SIM_GetScreensSwapped(),sRowanBallTouch,&centerPoint);
    int bagStylus=0;
    unsigned bagButtons=Vitanum_BagControlsTouch(x,y,&point,&bagStylus);
    VitanumTouchPoint menuPoint;int menuStylus=0;
    unsigned menuButtons=Vitanum_MenuControlsTouch(x,y,&menuPoint,&menuStylus);
    if(menuOwns){Vitanum_BagControlsCancelAction();bagButtons=0;bagStylus=0;}
    buttons|=menuOwns?menuButtons:bagButtons;
    if(menuStylus && menuOwns)point=menuPoint;
    else if(centerTouch && !bagStylus)point=centerPoint;
    if (bagStylus || (menuOwns && menuStylus) || centerTouch) {
        s_tpData.x = point.x;
        s_tpData.y = point.y;
        s_tpData.touch = 1;
    }
    const VitanumBattleControls *bctl = Vitanum_BattleControls();
    const int battleCtlOwns = (bctl != NULL && bctl->mode != 0 && bctl->lifetime != 0);
    const int dialogueTapActive = (x >= 0 && y >= 0) && !menuOwns && !bsubOwns && !battleCtlOwns
        && !bagStylus && !bagButtons && !s_tpData.touch;
    Vitanum_UpdateDisplayTap(dialogueTapActive);
    QATouch();
    Vitanum_CaptureTouchSample(&s_tpData);
    u32 pressed = (buttons | briefTapButtons) & ~previousButtons;
    previousButtons = buttons;
    __atomic_fetch_or(&s_reg_PAD_PRESSED, pressed & 0x0fff, __ATOMIC_RELEASE);
    s_reg_PAD_KEYINPUT = (~buttons) & 0x3ff;
    __atomic_fetch_or(&s_reg_PAD_EXTRA_PRESSED, pressed & PAD_EXTRA_BUTTON_MASK, __ATOMIC_RELEASE);
    s_reg_PAD_EXTRA_KEYINPUT = (~buttons) & PAD_EXTRA_BUTTON_MASK;
    *(vu16 *)HW_BUTTON_XY_BUF = (*(vu16 *)HW_BUTTON_XY_BUF & ~0x0c00) | ((~buttons) & 0x0c00);
}

void Vitanum_PollInputPreVBlank(void)
{
    if (!sInputPolledThisFrame) {
        Vitanum_PollInput();
    }
    sInputPolledThisFrame = 0;
}

void SIM_debugBreak(void) { Vitanum_Fatal("Original game assertion failed"); }
void SIM_handleAssertionFailure(const char *file, unsigned int line, const char *expression)
{
    fprintf(stderr, "[assert] %s:%u: %s\n", file, line, expression);
    SIM_debugBreak();
}
void SIM_handleAssertionFailureMsg(const char *file, unsigned int line, const char *format, ...)
{
    fprintf(stderr, "[assert] %s:%u: ", file, line);
    va_list arguments;
    va_start(arguments, format);
    vfprintf(stderr, format, arguments);
    va_end(arguments);
    fputc('\n', stderr);
    SIM_debugBreak();
}
