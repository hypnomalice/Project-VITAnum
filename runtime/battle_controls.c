/* Display geometry and input ownership shared by renderer and game adapter. */
#include "battle_controls.h"
static VitanumBattleControls sControls;
static int sTouchHeld,sPending=-1;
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
    /* Concept B Bottom Command Zone occupies y = 418..543 (exact 960x126 1:1 pixels). */
    if (y<418 || y>=544 || x<0 || x>=960) return;
    int dy=y-418;
    int footer=Vitanum_BattleFooterIndex(sControls.mode);
    if (sControls.mode==VITANUM_BATTLE_ACTIONS) {
        /* Right 2x2 Platinum Command Window: x=580..951, dy=6..119
         * [0: FIGHT (top-left)]    [1: BAG (top-right)]
         * [2: POKEMON (bot-left)]  [3: RUN (bot-right)] */
        if (x>=580 && x<952 && dy>=6 && dy<120) {
            int col=(x>=766) ? 1 : 0;
            int row=(dy>=63) ? 1 : 0;
            int cell=row*2+col;
            if (enabled(cell)) {
                sControls.focus=(unsigned)cell; ++sControls.revision;
                sPending=Vitanum_BattleCellIndex(sControls.mode,cell);
            }
        }
        return;
    }
    if (sControls.mode==VITANUM_BATTLE_MOVES) {
        /* Right info window bottom-right BACK area: x=850..951, dy=6..44 */
        if (footer>=0 && (sControls.allowed&(1u<<footer)) && x>=840 && x<952 && dy>=6 && dy<48) {
            sPending=footer; ++sControls.revision;
            return;
        }
        /* Left 2x2 Platinum Move Window: x=8..623, dy=6..119 */
        if (x>=8 && x<624 && dy>=6 && dy<120) {
            int col=(x>=316) ? 1 : 0;
            int row=(dy>=63) ? 1 : 0;
            int cell=row*2+col;
            if (enabled(cell)) {
                /* Touch safeguard: first tap highlights & shows PP/Type/PWR; second tap confirms! */
                if (sControls.focus==(unsigned)cell) {
                    sPending=Vitanum_BattleCellIndex(sControls.mode,cell);
                } else {
                    sControls.focus=(unsigned)cell;
                    ++sControls.revision;
                }
            }
        }
        return;
    }
    /* Targets / Choices / Pal Park / Stop: horizontal cells inside y=418..543 */
    if (footer>=0 && (sControls.allowed&(1u<<footer)) && x>=832 && x<952 && dy>=6 && dy<48) {
        sPending=footer; ++sControls.revision;
        return;
    }
    int count=Vitanum_BattleCellCount(sControls.mode);
    if (dy>=52 && dy<120 && count>0) {
        int gap=8, w=(944-gap*(count-1))/count;
        for (int i=0;i<count;++i) {
            int bx=8+i*(w+gap);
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
    if (sControls.mode==VITANUM_BATTLE_ACTIONS || sControls.mode==VITANUM_BATTLE_MOVES) {
        /* Natural 2x2 Pokémon RPG grid navigation:
         * [0] [1]
         * [2] [3] */
        if (pressed&0x40) { /* UP */
            int cand=(old>=2) ? (old-2) : old;
            if (enabled(cand)) next=cand;
        } else if (pressed&0x80) { /* DOWN */
            int cand=(old<2) ? (old+2) : old;
            if (enabled(cand)) next=cand;
            else if (old<2 && enabled((old^1)+2)) next=(old^1)+2;
        } else if (pressed&0x20) { /* LEFT */
            int cand=old&~1;
            if (enabled(cand)) next=cand;
        } else if (pressed&0x10) { /* RIGHT */
            int cand=old|1;
            if (enabled(cand)) next=cand;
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
