/* Display geometry and input ownership shared by renderer and game adapter. */
#include "battle_controls.h"
static VitanumBattleControls sControls;
static int sTouchHeld,sPending=-1;
static int sLastBottomAction=2;
VitanumBattleControls *Vitanum_BattleControls(void) { return &sControls; }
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
int Vitanum_BattleCellCount(unsigned mode) { return mode>=VITANUM_BATTLE_CHOICES ? 2 : 4; }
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
static void DockTouch(int x,int y) {
    /* Option A Bottom Command Dock occupies y = 422..543 (960x122, mapped to 960x144 canvas). */
    if (y<422 || y>=544 || x<0 || x>=960) return;
    int dy=(y-422)*144/122;
    int footer=Vitanum_BattleFooterIndex(sControls.mode);
    if (sControls.mode==VITANUM_BATTLE_ACTIONS) {
        /* Right cluster: FIGHT (504..947, dy 12..69), BAG/POKEMON/RUN (dy 78..131). */
        if (x>=504 && x<948 && dy>=12 && dy<70 && enabled(0)) {
            sControls.focus=0; ++sControls.revision;
            sPending=Vitanum_BattleCellIndex(sControls.mode,0);
            return;
        }
        if (dy>=78 && dy<132) {
            static const int bx[3]={504,655,806};
            for (int i=0;i<3;++i) {
                if (x>=bx[i] && x<bx[i]+142 && enabled(i+1)) {
                    sControls.focus=(unsigned)(i+1); sLastBottomAction=i+1; ++sControls.revision;
                    sPending=Vitanum_BattleCellIndex(sControls.mode,i+1);
                    return;
                }
            }
        }
        return;
    }
    /* Top-right BACK pill for Moves / Targets: x=832..947, dy=12..59. */
    if (footer>=0 && (sControls.allowed&(1u<<footer)) && x>=832 && x<948 && dy>=12 && dy<60) {
        sPending=footer; ++sControls.revision;
        return;
    }
    if (sControls.mode==VITANUM_BATTLE_MOVES) {
        /* 1x4 Move Strip: 4 equal buttons (228x64, 8px gap) at x=12,248,484,720, dy=68..131. */
        if (dy>=68 && dy<132) {
            for (int i=0;i<4;++i) {
                int bx=12+i*236;
                if (x>=bx && x<bx+228 && enabled(i)) {
                    /* Touch safeguard: first tap highlights & previews; second tap confirms! */
                    if (sControls.focus==(unsigned)i) {
                        sPending=Vitanum_BattleCellIndex(sControls.mode,i);
                    } else {
                        sControls.focus=(unsigned)i;
                        ++sControls.revision;
                    }
                    return;
                }
            }
        }
        return;
    }
    /* Targets / Choices / Pal Park / Stop: horizontal buttons in dy=68..131. */
    int count=Vitanum_BattleCellCount(sControls.mode);
    if (dy>=68 && dy<132 && count>0) {
        int gap=8, w=(936-gap*(count-1))/count;
        for (int i=0;i<count;++i) {
            int bx=12+i*(w+gap);
            if (x>=bx && x<bx+w && enabled(i)) {
                sControls.focus=(unsigned)i; ++sControls.revision;
                sPending=Vitanum_BattleCellIndex(sControls.mode,i);
                return;
            }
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
    if (sControls.mode==VITANUM_BATTLE_ACTIONS) {
        if (pressed&0x80) { /* DOWN: FIGHT -> bottom row (remember last column) */
            if (old==0) {
                int order[3]={sLastBottomAction,2,1};
                for (int i=0;i<3;++i) if (enabled(order[i])) { next=order[i]; break; }
                if (next==old && enabled(3)) next=3;
            }
        } else if (pressed&0x40) { /* UP: bottom row -> FIGHT */
            if (old>=1 && enabled(0)) next=0;
        } else if (pressed&0x20) { /* LEFT */
            if (old==0) {
                if (enabled(1)) next=1;
            } else {
                for (int step=1;step<=3;++step) {
                    int cand=1+((old-1+3-step)%3);
                    if (enabled(cand)) { next=cand; break; }
                }
            }
        } else if (pressed&0x10) { /* RIGHT */
            if (old==0) {
                if (enabled(3)) next=3;
            } else {
                for (int step=1;step<=3;++step) {
                    int cand=1+((old-1+step)%3);
                    if (enabled(cand)) { next=cand; break; }
                }
            }
        }
        if (next>=1 && next<=3) sLastBottomAction=next;
    } else {
        /* 1x4 Move Strip / Targets / Choices: horizontal wrap-around skipping empty slots! */
        int count=Vitanum_BattleCellCount(sControls.mode);
        if (pressed&0x20) { /* LEFT wrap-around */
            for (int step=1;step<=count;++step) {
                int cand=(old+count-step)%count;
                if (enabled(cand)) { next=cand; break; }
            }
        } else if (pressed&0x10) { /* RIGHT wrap-around */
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
