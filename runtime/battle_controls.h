#ifndef VITANUM_BATTLE_CONTROLS_H
#define VITANUM_BATTLE_CONTROLS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { VITANUM_BATTLE_ACTIONS=1, VITANUM_BATTLE_MOVES=2,
    VITANUM_BATTLE_TARGETS=3, VITANUM_BATTLE_CHOICES=4,
    VITANUM_BATTLE_PAL_PARK=5, VITANUM_BATTLE_STOP=6 };
enum { VITANUM_SIDE_WIDTH=240, VITANUM_SIDE_HEIGHT=544 };
enum { VITANUM_DOCK_WIDTH=960, VITANUM_DOCK_HEIGHT=126 };
typedef struct {
    unsigned mode, allowed, focus, revision, lifetime, groupMask;
    uintptr_t owner;
    int menu;
    int dockMode;
    uint32_t pixels[VITANUM_SIDE_WIDTH*VITANUM_SIDE_HEIGHT];
    uint32_t dockPixels[VITANUM_DOCK_WIDTH*VITANUM_DOCK_HEIGHT];
} VitanumBattleControls;
VitanumBattleControls *Vitanum_BattleControls(void);
void Vitanum_BattleControlsSetDockMode(int enabled);
void Vitanum_BattleControlsClear(void);
void Vitanum_BattleControlsTick(void);
void Vitanum_BattleControlsTouch(int x,int y);
/* Only call Open/Input at the original ready menu input boundary. */
int Vitanum_BattleControlsOpen(unsigned mode,unsigned allowed,uintptr_t owner,int menu);
int Vitanum_BattleControlsInput(unsigned pressed,int canCancelAction);
int Vitanum_BattleCardY(unsigned mode,int cell);
int Vitanum_BattleCardHeight(unsigned mode);
int Vitanum_BattleCardShear(int column,int localX);
int Vitanum_BattleCellIndex(unsigned mode,int cell);
int Vitanum_BattleCellCount(unsigned mode);
int Vitanum_BattleFooterIndex(unsigned mode);
void Vitanum_BattleControlsFocus(int nativeIndex);
#ifdef __cplusplus
}
#endif
#endif
