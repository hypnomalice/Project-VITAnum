#ifndef VITANUM_BAG_CONTROLS_H
#define VITANUM_BAG_CONTROLS_H
#include <stdint.h>
#include "view.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VITANUM_BAG_MAX_POCKETS=8, VITANUM_BAG_UP=8, VITANUM_BAG_DOWN=9,
    VITANUM_BAG_CONFIRM=10, VITANUM_BAG_BACK=11 };
typedef struct {
    uintptr_t owner;
    unsigned active,lifetime,revision,state,pockets,current,allowed,keepPocket;
    VitanumTouchPoint targets[8];
    unsigned validTargets;
    uint32_t pixels[240*544];
} VitanumBagControls;
VitanumBagControls *Vitanum_BagControls(void);
int Vitanum_BagControlsOpen(uintptr_t owner,unsigned state,unsigned pockets,unsigned current,
    unsigned allowed,unsigned keepPocket);
void Vitanum_BagControlsClear(void);
void Vitanum_BagControlsTick(void);
void Vitanum_BagControlsCancelAction(void);
int Vitanum_BagControlCell(unsigned index);
int Vitanum_BagControlAction(unsigned cell);
int Vitanum_BagControlRect(unsigned cell,VitanumViewport *rect);
/* Returns original PAD held bits; a pocket contact instead fills its original
 * verified DS stylus target. Contact ownership persists until physical pen-up. */
unsigned Vitanum_BagControlsTouch(int x,int y,VitanumTouchPoint *point,int *stylus);
#ifdef __cplusplus
}
#endif
#endif
