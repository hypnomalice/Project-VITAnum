#include "vita_platform.h"
#include "view.h"
#include <nitro.h>
#include <simulator/sim.h>
#include <psp2/ctrl.h>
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

int Vitanum_PlatformInit(void)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_TIMER | SDL_INIT_AUDIO) != 0) {
        Vitanum_Log(SDL_GetError());
        return 0;
    }
    if (sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG) < 0) return 0;
    if (sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START) < 0) return 0;
    return 1;
}

void Vitanum_PollInput(void)
{
    static u32 previousButtons;
    SceCtrlData controller;
    u32 buttons = 0;
    if (sceCtrlPeekBufferPositive(0, &controller, 1) > 0) {
        const struct { u32 vita, ds; } map[] = {
            {SCE_CTRL_CROSS, PAD_BUTTON_A}, {SCE_CTRL_CIRCLE, PAD_BUTTON_B},
            {SCE_CTRL_TRIANGLE, PAD_BUTTON_X}, {SCE_CTRL_SQUARE, PAD_BUTTON_Y},
            {SCE_CTRL_UP, PAD_KEY_UP}, {SCE_CTRL_DOWN, PAD_KEY_DOWN},
            {SCE_CTRL_LEFT, PAD_KEY_LEFT}, {SCE_CTRL_RIGHT, PAD_KEY_RIGHT},
            {SCE_CTRL_LTRIGGER, PAD_BUTTON_L}, {SCE_CTRL_RTRIGGER, PAD_BUTTON_R},
            {SCE_CTRL_START, PAD_BUTTON_START}, {SCE_CTRL_SELECT, PAD_BUTTON_SELECT},
        };
        for (unsigned int i = 0; i < sizeof(map) / sizeof(map[0]); ++i)
            if (controller.buttons & map[i].vita) buttons |= map[i].ds;
    }
    u32 pressed = buttons & ~previousButtons;
    previousButtons = buttons;
    __atomic_fetch_or(&s_reg_PAD_PRESSED, pressed & 0x0fff, __ATOMIC_RELEASE);
    s_reg_PAD_KEYINPUT = (~buttons) & 0x3ff;
    __atomic_fetch_or(&s_reg_PAD_EXTRA_PRESSED, pressed & PAD_EXTRA_BUTTON_MASK, __ATOMIC_RELEASE);
    s_reg_PAD_EXTRA_KEYINPUT = (~buttons) & PAD_EXTRA_BUTTON_MASK;
    *(vu16 *)HW_BUTTON_XY_BUF = (*(vu16 *)HW_BUTTON_XY_BUF & ~0x0c00) | ((~buttons) & 0x0c00);

    s_tpData.touch = 0;
    s_tpData.validity = TP_VALIDITY_VALID;
    SceTouchData touch;
    VitanumTouchPoint point;
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1) > 0 && touch.reportNum
        && Vitanum_RouteCenterTouch(touch.report[0].x / 2, touch.report[0].y / 2,
            SIM_GetScreensSwapped(), sRowanBallTouch, &point)) {
        s_tpData.x = point.x;
        s_tpData.y = point.y;
        s_tpData.touch = 1;
    }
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
