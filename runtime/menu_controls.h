#ifndef VITANUM_MENU_CONTROLS_H
#define VITANUM_MENU_CONTROLS_H
#include <stdint.h>
#include "view.h"
#ifdef __cplusplus
extern "C" {
#endif
enum {VITANUM_MENU_MAX_ACTIONS=14,VITANUM_MENU_PAD=1,VITANUM_MENU_STYLUS=2};
typedef struct {unsigned kind,pad;VitanumTouchPoint target;} VitanumMenuAction;
typedef struct {
    uintptr_t owner;
    unsigned active,lifetime,revision,state,key,count,enabled,retain;
    VitanumMenuAction actions[VITANUM_MENU_MAX_ACTIONS];
    uint32_t pixels[240*544];
} VitanumMenuControls;
VitanumMenuControls *Vitanum_MenuControls(void);
int Vitanum_MenuControlsOpen(uintptr_t owner,unsigned state,unsigned key,unsigned count,
    const VitanumMenuAction *actions,unsigned enabled,unsigned retain);
void Vitanum_MenuControlsClear(uintptr_t owner);
void Vitanum_MenuControlsTick(void);
int Vitanum_MenuControlRect(unsigned cell,VitanumViewport *rect);
unsigned Vitanum_MenuControlsTouch(int x,int y,VitanumTouchPoint *point,int *stylus);
#ifdef __cplusplus
}
#endif
#endif
