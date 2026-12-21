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
enum { VITANUM_DOCK_WIDTH=960, VITANUM_DOCK_HEIGHT=124 };
typedef struct {
    int x, y, w, h;
} VitanumBattleDockRect;
VitanumBattleDockRect Vitanum_BattleDockCell(unsigned mode, int cell);
enum { VITANUM_PARTY_BAR_W=32, VITANUM_PARTY_BAR_H=168 };
enum { VITANUM_FLOOR_W=128, VITANUM_FLOOR_H=64 };
enum { VITANUM_ORBIT_CARD_W=368, VITANUM_ORBIT_CARD_H=96 };
typedef struct {
    int active;
    int isPlayer;
    int x;
    int y;
    int halfH;
    int prio;
} VitanumHealthboxInfo;
typedef struct {
    unsigned mode, allowed, focus, revision, lifetime, groupMask;
    uintptr_t owner;
    int menu;
    int dockMode;
    unsigned partyRevision;
    uint8_t partyStatus[6]; /* 0=empty, 1=alive, 2=statused, 3=fainted */
    int playerFloorActive;
    int playerFloorOffsetX;
    unsigned playerFloorRevision;
    VitanumHealthboxInfo healthboxes[4];
    unsigned orbitCardMask; /* bitmask of populated orbit cards (0..3) */
    unsigned orbitRevision; /* only bumps when card graphics change (NOT on focus change!) */
    uint32_t pixels[VITANUM_SIDE_WIDTH*VITANUM_SIDE_HEIGHT];
    uint32_t dockPixels[VITANUM_DOCK_WIDTH*VITANUM_DOCK_HEIGHT];
    uint32_t partyPixels[VITANUM_PARTY_BAR_W*VITANUM_PARTY_BAR_H];
    uint32_t playerFloorPixels[VITANUM_FLOOR_W*VITANUM_FLOOR_H];
    uint32_t orbitCardPixels[4*VITANUM_ORBIT_CARD_W*VITANUM_ORBIT_CARD_H];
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

/* Fullscreen 480x272 widescreen Battle Party & Battle Bag submenu surface (exact 2x GPU upscale to 960x544) */
enum { VITANUM_SUBMENU_NONE=0, VITANUM_SUBMENU_PARTY=1, VITANUM_SUBMENU_BAG=2 };
enum { VITANUM_SUBMENU_W=480, VITANUM_SUBMENU_H=272 };
typedef struct {
    volatile int active;
    volatile unsigned revision;
    uint32_t *pixels;
} VitanumBattleSubmenu;
VitanumBattleSubmenu *Vitanum_BattleSubmenu(void);
uint32_t *Vitanum_BattleSubmenuPixels(void);
void Vitanum_BattleSubmenuClear(void);
void Vitanum_BattleSubmenuTouch(int x,int y);
int Vitanum_BattleSubmenuConsumeTouch(int *outX,int *outY);
#ifdef __cplusplus
}
#endif
#endif
