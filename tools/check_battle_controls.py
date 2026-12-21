#!/usr/bin/env python3
"""Exercise the actual side-control geometry and input ownership in host C.

These checks cover cross-menu/held-touch hazards, not original battle legality,
graphics, the Vita touch device or an actual battle. Those need target tests.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    cc=os.environ.get('CC') or shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
    if not cc:raise ValueError('Set CC to a host C compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-battle-') as temp:
        p=Path(temp);source=p/'check.c'
        source.write_text(r'''
#include <assert.h>
#include "battle_controls.h"
static void open(unsigned mode,unsigned allowed,int menu) {
    Vitanum_BattleControlsOpen(mode,allowed,1234,menu);
}
static void release(void) { Vitanum_BattleControlsTouch(-1,-1); }
int main(void) {
    VitanumBattleControls *v=Vitanum_BattleControls();
    /* Actual center and gaps never activate a hidden menu. */
    open(1,15,1);
    Vitanum_BattleControlsTouch(480,120);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsTouch(119,120);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsTouch(900,120);assert(Vitanum_BattleControlsInput(0,0)==0);
    Vitanum_BattleControlsClear();open(2,31,11);
    /* A held action tap cannot become a move on the new screen. */
    Vitanum_BattleControlsTouch(900,120);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    /* A pending tap is invalidated by both setup and readiness expiry. */
    Vitanum_BattleControlsTouch(60,120);Vitanum_BattleControlsClear();open(2,31,11);
    assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsTouch(60,120);
    for (int i=0;i<4;++i) Vitanum_BattleControlsTick();
    open(2,31,11);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    /* Exhaust the interior of every skewed card in both layouts. This also
     * catches seams whose rendered coordinates differ from touch geometry. */
    for (unsigned mode=1;mode<=6;++mode) {
        for (int cell=0;cell<Vitanum_BattleCellCount(mode);++cell) {
            int col=cell&1;
            for (int x=0;x<112;++x) for (int y=1;y<Vitanum_BattleCardHeight(mode)-1;y+=13) {
                open(mode,31,mode);
                int py=Vitanum_BattleCardY(mode,cell)+y+Vitanum_BattleCardShear(col,x);
                Vitanum_BattleControlsTouch((col ? 840 : 0)+x+4,py);
                assert(Vitanum_BattleControlsInput(0,0)==Vitanum_BattleCellIndex(mode,cell));release();
            }
        }
    }
    /* First battle allows Fight only; empty move cards cannot fire. */
    open(1,1,5);Vitanum_BattleControlsTouch(60,120);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    assert(Vitanum_BattleControlsInput(1,0)==0);
    open(2,7,11);Vitanum_BattleControlsTouch(900,350);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsFocus(1);Vitanum_BattleControlsInput(0x10,0);assert(v->focus==1);
    assert(Vitanum_BattleControlsInput(1,0)==2);
    Vitanum_BattleControlsInput(0x80,0);assert(v->focus==4);assert(Vitanum_BattleControlsInput(1,0)==0);
    Vitanum_BattleControlsInput(0x40,0);assert(v->focus==1);
    assert(Vitanum_BattleControlsInput(2,0)==0);
    Vitanum_BattleControlsTouch(900,520);assert(Vitanum_BattleControlsInput(0,0)==0);release();
    open(1,1,5);assert(Vitanum_BattleControlsInput(2,1)==-1);
    open(2,1,11);assert(v->focus==4 && Vitanum_BattleControlsInput(1,0)==0);
    open(1,15,1);assert(Vitanum_BattleControlsInput(2,0)==-1);assert(Vitanum_BattleControlsInput(2,1)==3);
    /* Real action layout: Bag/Fight above Run/Pokémon. */
    Vitanum_BattleControlsFocus(0);Vitanum_BattleControlsInput(0x20,0);assert(Vitanum_BattleControlsInput(1,0)==1);
    Vitanum_BattleControlsInput(0x80,0);assert(Vitanum_BattleControlsInput(1,0)==3);
    Vitanum_BattleControlsInput(0x10,0);assert(Vitanum_BattleControlsInput(1,0)==2);
    /* Targets retain native indices and unavailable/fainted slots stay inert. */
    open(VITANUM_BATTLE_TARGETS,18,12);assert(v->focus==1);
    Vitanum_BattleControlsTouch(60,350);assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsTouch(900,120);assert(Vitanum_BattleControlsInput(0,0)==1);release();
    assert(Vitanum_BattleControlsInput(2,0)==4);
    Vitanum_BattleControlsTouch(60,520);assert(Vitanum_BattleControlsInput(0,0)==4);release();
    Vitanum_BattleControlsInput(0x40,0);assert(v->focus==1);
    open(VITANUM_BATTLE_TARGETS,16,12);assert(v->focus==4 && Vitanum_BattleControlsInput(1,0)==4);
    /* Choices are two full-height cards. B chooses native No. */
    open(VITANUM_BATTLE_CHOICES,3,13);
    assert(Vitanum_BattleControlsInput(1,0)==0);
    Vitanum_BattleControlsInput(0x80,0);assert(Vitanum_BattleControlsInput(1,0)==1);
    Vitanum_BattleControlsInput(0x40,0);assert(Vitanum_BattleControlsInput(1,0)==0);
    assert(Vitanum_BattleControlsInput(2,0)==1);
    /* Pal Park's B does not flee; Stop's B does not trigger Stop. */
    open(VITANUM_BATTLE_PAL_PARK,3,9);assert(Vitanum_BattleControlsInput(2,1)==-1);
    Vitanum_BattleControlsInput(0x10,0);assert(Vitanum_BattleControlsInput(1,0)==1);
    open(VITANUM_BATTLE_STOP,1,18);assert(Vitanum_BattleControlsInput(2,1)==-1);
    Vitanum_BattleControlsTouch(900,400);assert(Vitanum_BattleControlsInput(0,0)==0);release();
    Vitanum_BattleControlsClear();assert(!v->mode && !v->lifetime);

    /* Widescreen dock: directions follow the visible bottom row, and every
     * painted card maps back to its original action or move index. */
    Vitanum_BattleControlsSetDockMode(1);
    open(VITANUM_BATTLE_ACTIONS,15,1);
    assert(Vitanum_BattleControlsInput(0x81,0)==1);
    assert(Vitanum_BattleControlsInput(0x11,0)==3);
    assert(Vitanum_BattleControlsInput(0x11,0)==2);
    assert(Vitanum_BattleControlsInput(0x41,0)==0);
    open(VITANUM_BATTLE_ACTIONS,13,1);
    assert(Vitanum_BattleControlsInput(0x81,0)==3);
    for (unsigned mode=VITANUM_BATTLE_ACTIONS;mode<=VITANUM_BATTLE_MOVES;++mode) {
        open(mode,mode==VITANUM_BATTLE_ACTIONS ? 15 : 31,mode);
        Vitanum_BattleControlsTouch(400,450);
        assert(Vitanum_BattleControlsInput(0,0)==-1);release();
        for (int cell=0;cell<4;++cell) {
            VitanumBattleDockRect box=Vitanum_BattleDockCell(mode,cell);
            Vitanum_BattleControlsTouch(box.x+box.w/2,420+box.y+box.h/2);
            assert(Vitanum_BattleControlsInput(0,0)==Vitanum_BattleCellIndex(mode,cell));release();
        }
    }
    assert(Vitanum_BattleControlsInput(2,0)==0);
    /* All card interiors, outer edges, and gaps in the actual 960x124 dock. */
    for (unsigned mode=1; mode<=6; ++mode) {
        open(mode,31,mode);
        int count=Vitanum_BattleCellCount(mode);
        if (mode==VITANUM_BATTLE_STOP) assert(count==1);
        for (int y=0; y<124; ++y) for (int x=0; x<960; ++x) {
            int expected=-1;
            if (mode==VITANUM_BATTLE_TARGETS && x>=832 && x<948 && y>=4 && y<44) expected=4;
            for (int i=0;i<count;++i) {
                VitanumBattleDockRect r=Vitanum_BattleDockCell(mode,i);
                assert(r.x>=0 && r.y>=0 && r.x+r.w<=960 && r.y+r.h<=124);
                if (x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h) {
                    assert(expected==-1);
                    expected=Vitanum_BattleCellIndex(mode,i);
                }
            }
            Vitanum_BattleControlsTouch(x,y+420);
            assert(Vitanum_BattleControlsInput(0,0)==expected);
            release();
        }
    }
    open(VITANUM_BATTLE_ACTIONS,1,1);
    Vitanum_BattleControlsTouch(882,513);
    assert(Vitanum_BattleControlsInput(0,0)==-1);release();
    Vitanum_BattleControlsTouch(872,449);
    assert(Vitanum_BattleControlsInput(0,0)==-1);release();
}
''')
        binary=p/'check'
        subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-I',str(ROOT/'runtime'),str(source),str(ROOT/'runtime/battle_controls.c'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('Battle side geometry, focus, tutorial mask and stale/held-touch checks passed.')

if __name__=='__main__':main()
