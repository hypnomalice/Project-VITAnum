/* Display geometry and input ownership shared by renderer and game adapter. */
#include <stdlib.h>
#include "battle_controls.h"
static VitanumBattleControls sControls;
static VitanumBattleSubmenu sSubmenu;
static int sSubmenuTouchHeld, sSubmenuPendingTouch, sSubmenuTouchX, sSubmenuTouchY;
static int sTouchHeld,sPending=-1;
VitanumBattleControls *Vitanum_BattleControls(void) { return &sControls; }
VitanumBattleSubmenu *Vitanum_BattleSubmenu(void) { return &sSubmenu; }
uint32_t *Vitanum_BattleSubmenuPixels(void) {
    if (!sSubmenu.pixels) {
        sSubmenu.pixels = (uint32_t *)calloc((size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H, sizeof(uint32_t));
    }
    return sSubmenu.pixels;
}
void Vitanum_BattleSubmenuClear(void) {
    sSubmenu.active = VITANUM_SUBMENU_NONE;
    sSubmenuPendingTouch = 0;
}
void Vitanum_BattleSubmenuTouch(int x, int y) {
    int down = (x >= 0 && y >= 0);
    int pressed = down && !sSubmenuTouchHeld;
    sSubmenuTouchHeld = down;
    if (pressed && sSubmenu.active != VITANUM_SUBMENU_NONE) {
        sSubmenuTouchX = x;
        sSubmenuTouchY = y;
        sSubmenuPendingTouch = 1;
    }
}
int Vitanum_BattleSubmenuConsumeTouch(int *outX, int *outY) {
    if (!sSubmenuPendingTouch) return 0;
    sSubmenuPendingTouch = 0;
    if (outX) *outX = sSubmenuTouchX;
    if (outY) *outY = sSubmenuTouchY;
    return 1;
}
void Vitanum_BattleControlsSetDockMode(int enabled) {
    int want=!!enabled;
    if (sControls.dockMode!=want) { sControls.dockMode=want; ++sControls.revision; }
}
void Vitanum_BattleControlsClear(void) {
    sControls.mode=sControls.lifetime=0;
    sPending=-1;
    ++sControls.revision;
    /* Preserve contact across transitions: a held finger is not a new tap. */
}
void Vitanum_BattleControlsTick(void) {
    if (sControls.lifetime && !--sControls.lifetime) Vitanum_BattleControlsClear();
}
int Vitanum_BattleCardY(unsigned mode,int cell) {
    if (mode>=VITANUM_BATTLE_CHOICES) return 12;
    return 12+(cell/2)*(Vitanum_BattleFooterIndex(mode)>=0 ? 236 : 264);
}
int Vitanum_BattleCardHeight(unsigned mode) {
    return mode>=VITANUM_BATTLE_CHOICES ? 520 : Vitanum_BattleFooterIndex(mode)>=0 ? 216 : 248;
}
int Vitanum_BattleCardShear(int column,int x) { return (column ? -1 : 1)*(x-56)*24/112; }
int Vitanum_BattleCellIndex(unsigned mode,int cell) {
    static const int actionsLegacy[]={1,0,3,2};
    static const int actionsDock[]={0,1,2,3};
    static const int targets[]={3,1,0,2,4};
    if (mode==VITANUM_BATTLE_TARGETS) return targets[cell];
    if (mode==VITANUM_BATTLE_STOP) return 0;
    if (mode>=VITANUM_BATTLE_CHOICES) return cell;
    if (mode==VITANUM_BATTLE_MOVES) return cell==4 ? 0 : cell+1;
    return sControls.dockMode ? actionsDock[cell] : actionsLegacy[cell];
}
int Vitanum_BattleCellCount(unsigned mode) { return mode==VITANUM_BATTLE_STOP && sControls.dockMode ? 1 : mode>=VITANUM_BATTLE_CHOICES ? 2 : 4; }
int Vitanum_BattleFooterIndex(unsigned mode) { return mode==VITANUM_BATTLE_MOVES ? 0 : mode==VITANUM_BATTLE_TARGETS ? 4 : -1; }
static int enabled(int cell) {
    int count=Vitanum_BattleCellCount(sControls.mode)+(Vitanum_BattleFooterIndex(sControls.mode)>=0);
    return cell>=0 && cell<count && (sControls.allowed&(1u<<Vitanum_BattleCellIndex(sControls.mode,cell)));
}
int Vitanum_BattleControlsOpen(unsigned mode,unsigned allowed,uintptr_t owner,int menu) {
    int changed=sControls.mode!=mode || sControls.owner!=owner || sControls.menu!=menu || sControls.allowed!=allowed;
    if (changed) {
        sPending=-1;sControls.mode=mode;sControls.allowed=allowed;sControls.owner=owner;sControls.menu=menu;
        sControls.focus=(mode==VITANUM_BATTLE_ACTIONS && !sControls.dockMode) ? 1 : 0;
        int count=Vitanum_BattleCellCount(mode),footer=Vitanum_BattleFooterIndex(mode);
        for (int i=0;!enabled(sControls.focus) && i<count;++i) sControls.focus=(sControls.focus+1)%count;
        if (!enabled(sControls.focus) && footer>=0 && (allowed&(1u<<footer))) sControls.focus=count;
        sControls.groupMask=0;
        ++sControls.revision;
    }
    sControls.lifetime=4;
    return changed;
}
VitanumBattleDockRect Vitanum_BattleDockCell(unsigned mode, int cell) {
    const int count = Vitanum_BattleCellCount(mode);
    if (cell < 0 || cell >= count) return (VitanumBattleDockRect){0,0,0,0};
    if (mode == VITANUM_BATTLE_CHOICES)
        return (VitanumBattleDockRect){556, 4 + cell * 62, 376, 54};
    if (mode == VITANUM_BATTLE_TARGETS || mode == VITANUM_BATTLE_PAL_PARK || mode == VITANUM_BATTLE_STOP) {
        const int w = (840 - 12 * (count - 1)) / count;
        return (VitanumBattleDockRect){58 + cell * (w + 12), 48, w, 52};
    }
    if (mode == VITANUM_BATTLE_ACTIONS) {
        /* Native action indices are Fight, Bag, Pokemon, Run. */
        static const VitanumBattleDockRect actions[] = {
            {532, 2, 278, 57}, {532, 65, 134, 57}, {818, 65, 134, 57}, {675, 65, 134, 57},
        };
        return actions[cell];
    }
    return (VitanumBattleDockRect){532 + (cell % 2) * 213, 2 + (cell / 2) * 63, 207, 57};
}

static void DockTouch(int x,int y) {
    /* Bottom Command Zone occupies y = 420..543 (exact 960x124 1:1 pixels). */
    if (y<420 || y>=544 || x<0 || x>=960) return;
    int dy=y-420;
    int footer=Vitanum_BattleFooterIndex(sControls.mode);
    if (sControls.mode==VITANUM_BATTLE_TARGETS && footer>=0 &&
        (sControls.allowed&(1u<<footer)) && x>=832 && x<948 && dy>=4 && dy<44) {
        sPending=footer; ++sControls.revision;
        return;
    }
    for (int cell=0; cell<Vitanum_BattleCellCount(sControls.mode); ++cell) {
        const VitanumBattleDockRect box = Vitanum_BattleDockCell(sControls.mode, cell);
        if (x>=box.x && x<box.x+box.w && dy>=box.y && dy<box.y+box.h && enabled(cell)) {
            sControls.focus=cell;
            ++sControls.revision;
            sPending=Vitanum_BattleCellIndex(sControls.mode,cell);
            return;
        }
    }
}
void Vitanum_BattleControlsTouch(int x,int y) {
    int down=x>=0 && y>=0;
    int pressed=down && !sTouchHeld;
    sTouchHeld=down;
    if (!pressed || !sControls.lifetime || !sControls.mode) return;
    if (sControls.dockMode) { DockTouch(x,y); return; }
    int column=x>=840 ? 1 : x<120 ? 0 : -1;
    if (column<0) return;
    int local=x-(column ? 840 : 0)-4;
    if (local<0 || local>=112) return;
    int footer=Vitanum_BattleFooterIndex(sControls.mode);
    if (footer>=0 && (sControls.allowed&(1u<<footer)) && y>=492 && y<540) {
        sControls.focus=4;++sControls.revision;sPending=footer;return;
    }
    int v=y-Vitanum_BattleCardShear(column,local);
    for (int row=0;row<Vitanum_BattleCellCount(sControls.mode)/2;++row) {
        int cell=row*2+column,top=Vitanum_BattleCardY(sControls.mode,cell);
        if (v>=top && v<top+Vitanum_BattleCardHeight(sControls.mode) && enabled(cell)) {
            sControls.focus=cell;++sControls.revision;
            sPending=Vitanum_BattleCellIndex(sControls.mode,cell);return;
        }
    }
}
void Vitanum_BattleControlsFocus(int index) {
    for (int cell=0;cell<Vitanum_BattleCellCount(sControls.mode)+(Vitanum_BattleFooterIndex(sControls.mode)>=0);++cell) if (Vitanum_BattleCellIndex(sControls.mode,cell)==index && enabled(cell) && sControls.focus!=(unsigned)cell) {
        sControls.focus=cell;++sControls.revision;return;
    }
}
static int DockInput(unsigned pressed,int canCancelAction) {
    int old=(int)sControls.focus,next=old;
    if (sControls.mode == VITANUM_BATTLE_ACTIONS) {
        static const int bottom[] = {1, 3, 2}; /* Bag, Run, Pokemon */
        if (old == 0) {
            if (pressed & 0x20) { /* LEFT from Fight -> Bag */
                if (enabled(1)) next = 1;
            } else if (pressed & 0x80) { /* DOWN from Fight -> Run (fallback to first enabled bottom button) */
                if (enabled(3)) {
                    next = 3;
                } else {
                    for (int col = 0; col < 3; ++col) {
                        if (enabled(bottom[col])) {
                            next = bottom[col];
                            break;
                        }
                    }
                }
            } else if (pressed & 0x10) { /* RIGHT from Fight -> Pokemon */
                if (enabled(2)) next = 2;
            }
        } else {
            if (pressed & 0x40) {
                next = 0;
            } else if (pressed & (0x20 | 0x10)) {
                const int step = (pressed & 0x20) ? -1 : 1;
                int col = old == 1 ? 0 : old == 3 ? 1 : 2;
                for (col += step; col >= 0 && col < 3; col += step) {
                    if (enabled(bottom[col])) {
                        next = bottom[col];
                        break;
                    }
                }
            }
        }
    } else if (sControls.mode == VITANUM_BATTLE_MOVES) {
        if (pressed&0x20) { /* LEFT */
            int cand = old & ~1;
            if (enabled(cand)) next = cand;
        } else if (pressed&0x10) { /* RIGHT */
            int cand = old | 1;
            if (enabled(cand)) next = cand;
        } else if (pressed&0x40) { /* UP */
            int cand = old & ~2;
            if (enabled(cand)) next = cand;
        } else if (pressed&0x80) { /* DOWN */
            int cand = old | 2;
            if (enabled(cand)) next = cand;
        }
    } else if (sControls.mode==VITANUM_BATTLE_CHOICES) {
        /* Stacked YES / NO: Up/Left selects YES (0), Down/Right selects NO (1) */
        if (pressed&(0x40|0x20)) {
            if (enabled(0)) next = 0;
        } else if (pressed&(0x80|0x10)) {
            if (enabled(1)) next = 1;
        }
    } else {
        int count=Vitanum_BattleCellCount(sControls.mode);
        if (pressed&0x20) {
            for (int step=1;step<=count;++step) {
                int cand=(old+count-step)%count;
                if (enabled(cand)) { next=cand; break; }
            }
        } else if (pressed&0x10) {
            for (int step=1;step<=count;++step) {
                int cand=(old+step)%count;
                if (enabled(cand)) { next=cand; break; }
            }
        }
    }
    if (enabled(next) && next!=old) { sControls.focus=(unsigned)next; ++sControls.revision; }
    if (pressed&2) {
        int footer=Vitanum_BattleFooterIndex(sControls.mode);
        if (footer>=0) return (sControls.allowed&(1u<<footer)) ? footer : -1;
        if (sControls.mode==VITANUM_BATTLE_CHOICES) return (sControls.allowed&2) ? 1 : -1;
        return sControls.mode==VITANUM_BATTLE_ACTIONS && canCancelAction && (sControls.allowed&8) ? 3 : -1;
    }
    if ((pressed&1) && enabled((int)sControls.focus)) return Vitanum_BattleCellIndex(sControls.mode,(int)sControls.focus);
    return -1;
}
int Vitanum_BattleControlsInput(unsigned pressed,int canCancelAction) {
    if (!sControls.mode || !sControls.lifetime) return -1;
    if (sPending>=0) { int result=sPending;sPending=-1;return result; }
    if (sControls.dockMode) return DockInput(pressed,canCancelAction);
    int old=sControls.focus,next=old;
    if (sControls.mode>=VITANUM_BATTLE_CHOICES) {
        if (pressed&(0x40|0x20)) next=0;
        else if (pressed&(0x80|0x10)) next=1;
    } else if (pressed&0x40) next=old==4 ? 2 : old>=2 ? old-2 : old;
    else if (pressed&0x80) next=old<2 ? old+2 : Vitanum_BattleFooterIndex(sControls.mode)>=0 ? 4 : old;
    else if (pressed&0x20) next=old&~1;
    else if (pressed&0x10) next=old|1;
    if (old==4 && (pressed&0x40) && !enabled(next)) {
        static const int above[]={3,1,0};
        for (int i=0;i<3;++i) if (enabled(above[i])) { next=above[i];break; }
    }
    if (!enabled(next) && (pressed&0x80) && Vitanum_BattleFooterIndex(sControls.mode)>=0) next=4;
    if (enabled(next) && next!=old) { sControls.focus=next;++sControls.revision; }
    if (pressed&2) {
        int footer=Vitanum_BattleFooterIndex(sControls.mode);
        if (footer>=0) return (sControls.allowed&(1u<<footer)) ? footer : -1;
        if (sControls.mode==VITANUM_BATTLE_CHOICES) return (sControls.allowed&2) ? 1 : -1;
        return sControls.mode==VITANUM_BATTLE_ACTIONS && canCancelAction && (sControls.allowed&8) ? 3 : -1;
    }
    if ((pressed&1) && enabled(sControls.focus)) return Vitanum_BattleCellIndex(sControls.mode,sControls.focus);
    return -1;
}

/* Compose symmetric double-ended pointed healthboxes (<-- HP [====] -->) directly
 * from each live healthbox's own native pointed end in prio=0 OAM (330x144 RGBA). */
void Vitanum_BattleSetPlayerFloor(const uint32_t *rgba128x64) {
    if (!rgba128x64) { sControls.playerFloorActive=0; return; }
    for (int i=0;i<VITANUM_FLOOR_W*VITANUM_FLOOR_H;++i) sControls.playerFloorPixels[i]=rgba128x64[i];
    sControls.playerFloorActive=1;
    sControls.playerFloorOffsetX=984;
    ++sControls.playerFloorRevision;
}
void Vitanum_BattleSetPlayerFloorOffset(int offsetX) {
    sControls.playerFloorOffsetX = offsetX;
}
void Vitanum_BattleSetPlayerFloorVisible(int visible) {
    sControls.playerFloorActive = visible ? 1 : 0;
}
void Vitanum_BattleSyncHealthbox(int slot,int active,int isPlayer,int x,int y,int halfH) {
    if (slot<0 || slot>=4) return;
    sControls.healthboxes[slot].active=active;
    sControls.healthboxes[slot].isPlayer=isPlayer;
    sControls.healthboxes[slot].x=x;
    sControls.healthboxes[slot].y=y;
    sControls.healthboxes[slot].halfH=halfH;
    if (!active) sControls.healthboxes[slot].prio=0;
}
void Vitanum_BattleSyncHealthboxPrio(int slot,int prio) {
    if (slot<0 || slot>=4) return;
    sControls.healthboxes[slot].prio=(prio>=0 && prio<4) ? prio : 0;
}
void Vitanum_ApplySymmetricHealthboxCapsPrio(uint8_t *wide330x144,int prio) {
    if (!wide330x144 || prio<0 || prio>=4) return;
    uint32_t *px=(uint32_t *)wide330x144;
    for (int k=0;k<4;++k) {
        const VitanumHealthboxInfo *hb=&sControls.healthboxes[k];
        if (!hb->active || hb->prio!=prio) continue;
        int wideCx=hb->x+37;
        int y0=hb->y-hb->halfH;
        int y1=hb->y+hb->halfH;
        if (y0<0) y0=0;
        if (y1>144) y1=144;
        for (int y=y0;y<y1;++y) {
            int rowIdx=143-y;
            uint32_t *row=px+rowIdx*330;
            if (!hb->isPlayer) {
                /* Enemy healthbox: find rightmost opaque pixel of this plate (the pointed tail tip)
                 * and mirror its 15px pointed cap onto the open left edge! */
                int openL=wideCx-58;
                int rightTip=wideCx+64;
                if (openL<15 || openL>=330) continue;
                if (rightTip>=330) rightTip=329;
                /* Only mirror rows where the open left edge actually has plate pixels */
                if ((row[openL]&0xFF000000u)==0) continue;
                for (int d=0;d<15;++d) {
                    int srcX=rightTip-14+d;
                    int dstX=openL-1-d;
                    if (srcX>=0 && srcX<330 && dstX>=0 && dstX<330) {
                        uint32_t c=row[srcX];
                        if (c&0xFF000000u) row[dstX]=c;
                    }
                }
            } else {
                /* Player healthbox: mirror full 20px left end-cap (vertical white/charcoal/olive wall
                 * at wideCx-47 + pointed <-- tail at wideCx-64..50) flush onto the open right edge! */
                int openR=wideCx+63;
                int leftTip=wideCx-64;
                if (openR<2 || openR>=329) continue;
                if (leftTip<0) leftTip=0;
                if ((row[openR]&0xFF000000u)==0 && (row[openR-2]&0xFF000000u)==0) continue;
                for (int d=0;d<20;++d) {
                    int srcX=leftTip+19-d;
                    int dstX=openR-1+d;
                    if (srcX>=0 && srcX<330 && dstX>=0 && dstX<330) {
                        uint32_t c=row[srcX];
                        if (c&0xFF000000u) row[dstX]=c;
                    }
                }
            }
        }
    }
}
void Vitanum_ApplySymmetricHealthboxCaps(uint8_t *prio0Wide330x144) {
    Vitanum_ApplySymmetricHealthboxCapsPrio(prio0Wide330x144, 0);
}
