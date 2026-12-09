#include "vita_platform.h"
#include "view.h"
#include "dev_tools.h"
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

static u32 Vitanum_MapVitaButtons(const SceCtrlData *controller)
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
    /* Clean 4-way dominant-axis left analog stick support (deadzone +-48). */
    const int dx = (int)controller->lx - 128;
    const int dy = (int)controller->ly - 128;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    if (adx >= 48 || ady >= 48) {
        if (adx >= ady) {
            buttons |= (dx < 0) ? PAD_KEY_LEFT : PAD_KEY_RIGHT;
        } else {
            buttons |= (dy < 0) ? PAD_KEY_UP : PAD_KEY_DOWN;
        }
    }
    return buttons;
}

void Vitanum_PollInput(void)
{
    static VitanumTouchContact contact;
    sInputPolledThisFrame = 1;
    Vitanum_BattleControlsTick();
    Vitanum_BagControlsTick();
    Vitanum_MenuControlsTick();
    static u32 previousButtons;
    SceCtrlData samples[2];
    u32 buttons = 0;
    u32 briefTapButtons = 0;
    int count = sceCtrlPeekBufferPositive(0, samples, 2);
    if (count > 0) {
        /* samples[0] is the latest state for crisp release; also check samples[1]
         * so a brief <16ms tap between 30Hz game ticks is never missed. */
        buttons = Vitanum_MapVitaButtons(&samples[0]);
        if (count > 1) {
            briefTapButtons = Vitanum_MapVitaButtons(&samples[1]);
        }
    }
    buttons = QAButtons(Vitanum_ReplayButtons(buttons));
    /* A chord must exist in one physical sample, never be manufactured by
     * OR-ing an old Start sample with a newer L-only sample. */
    unsigned devButtons=buttons;
    if(Vitanum_DevToolsActive())devButtons|=briefTapButtons&~0x208u;
    if((briefTapButtons&0x208u)==0x208u)devButtons|=0x208u;
    s_tpData.touch=0;s_tpData.validity=TP_VALIDITY_VALID;
    SceTouchData touch;VitanumTouchPoint point;int x=-1,y=-1;
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&touch,1)>0&&touch.reportNum){x=touch.report[0].x/2;y=touch.report[0].y/2;}
    if(sQAOwnsInput){x=sQATouchActive&&sQADisplayTouch?sQAX:-1;y=sQATouchActive&&sQADisplayTouch?sQAY:-1;}
    int devOwns=Vitanum_DevToolsInput(devButtons),poketchX=-1,poketchY=-1;
    int poketchOwns=Vitanum_PoketchOverlayInput(buttons,x,y,!devOwns,&poketchX,&poketchY);
    if(devOwns){
        VitanumTouchPoint ignored;Vitanum_RouteDisplayContact(&contact,-1,-1,SIM_GetScreensSwapped(),sRowanBallTouch,&ignored);
        __atomic_store_n(&s_reg_PAD_PRESSED,0,__ATOMIC_RELEASE);__atomic_store_n(&s_reg_PAD_EXTRA_PRESSED,0,__ATOMIC_RELEASE);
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
    static VitanumWideContact wideContact;int wideSlot=-1;
    const VitanumWideMenu *wideMenu=Vitanum_WideMenu();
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
    int centerTouch=bsubOwns ? 0 : Vitanum_RouteDisplayContact(&contact,x,y,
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
    QATouch();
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
