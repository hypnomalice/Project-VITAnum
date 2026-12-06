#!/usr/bin/env python3
"""Exercise the actual native-menu contact model, without game data."""
from pathlib import Path
import os, shutil, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include <assert.h>
#include "menu_controls.h"
static VitanumMenuAction actions[14];
static VitanumTouchPoint point;
static int stylus;
static void up(void){assert(!Vitanum_MenuControlsTouch(-1,-1,&point,&stylus) && !stylus);}
static unsigned touch(unsigned i){VitanumViewport r;assert(Vitanum_MenuControlRect(i,&r));return Vitanum_MenuControlsTouch(r.x+60,r.y+r.height/2,&point,&stylus);}
static void open(unsigned owner,unsigned state,unsigned count,unsigned enabled,unsigned retain){Vitanum_MenuControlsOpen(owner,state,0,count,actions,enabled,retain);}
int main(void){
    static const unsigned pads[]={0x40,0x80,0x20,0x10,1,2};
    for(unsigned i=0;i<14;++i)actions[i]=(VitanumMenuAction){VITANUM_MENU_STYLUS,0,{20+i,40+i}};
    for(unsigned n=2;n<=14;++n){
        open(100,1,n,0x3fff,0x3fff);
        for(int column=0;column<2;++column)for(int y=0;y<544;++y){
            unsigned covered=0;
            for(unsigned i=0;i<n;++i){VitanumViewport r;assert(Vitanum_MenuControlRect(i,&r));assert(r.width==120 && r.y>=0 && r.y+r.height<=544);covered+=r.x==(column?840:0) && y>=r.y && y<r.y+r.height;}
            assert(covered==1);
        }
        for(unsigned i=0;i<n;++i){up();assert(!touch(i) && stylus && point.x==20+i && point.y==40+i);}
    }
    // Disabled tabs cannot begin contact; retained tabs survive native animation.
    up();open(100,1,14,1,1);assert(!touch(1) && !stylus);assert(!touch(0) && !stylus);
    up();assert(!touch(0) && stylus);open(100,2,14,0,1);assert(!touch(0) && stylus);
    open(100,3,14,0,0);assert(!touch(0) && !stylus);open(100,1,14,1,1);assert(!touch(0) && !stylus);
    // Dragging away cancels; re-entry and other cards cannot steal that contact.
    up();open(100,1,14,0x3fff,0x3fff);assert(!touch(0) && stylus);assert(!touch(1) && !stylus);assert(!touch(0) && !stylus);
    up();assert(!Vitanum_MenuControlsTouch(400,200,&point,&stylus));assert(!touch(0) && !stylus);
    // The six PAD actions are exact original DS bits, held until state changes.
    for(unsigned i=0;i<6;++i)actions[i]=(VitanumMenuAction){VITANUM_MENU_PAD,pads[i],{0,0}};
    for(unsigned i=0;i<6;++i){up();open(100,1,6,63,0);assert(touch(i)==pads[i] && !stylus);assert(touch(i)==pads[i]);open(100,2,6,63,0);assert(!touch(i));}
    up();open(100,1,6,63,0);assert(touch(4)==1);open(100,1,6,47,0);assert(!touch(4));
    up();open(100,1,6,63,0);assert(touch(5)==2);Vitanum_MenuControlsClear(999);assert(touch(5)==2);Vitanum_MenuControlsClear(100);open(100,1,6,63,0);assert(!touch(5));
    up();assert(touch(0)==0x40);open(101,1,6,63,0);assert(!touch(0));
    up();assert(touch(0)==0x40);open(101,1,8,255,0);assert(!touch(0));
    up();open(100,1,6,63,0);assert(touch(0)==0x40);actions[0].pad=2;open(100,1,6,63,0);assert(!touch(0));
    up();assert(touch(0)==2);for(int i=0;i<4;++i)Vitanum_MenuControlsTick();assert(!Vitanum_MenuControls()->active);open(100,1,6,63,0);assert(!touch(0));
    // Invalid opens remove the surface; a held contact never activates its return.
    up();assert(touch(0)==2);open(100,1,1,1,1);assert(!Vitanum_MenuControls()->active);open(100,1,6,63,0);assert(!touch(0));
    up();open(100,1,15,0xffff,0xffff);assert(!Vitanum_MenuControls()->active);
}
'''
def main():
    compiler=os.environ.get('CC') or next((shutil.which(x) for x in ('cc','clang','clang-18','gcc') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CC to a host C compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-menu-controls-') as directory:
        temp=Path(directory);source=temp/'check.c';source.write_text(SOURCE);binary=temp/'check'
        subprocess.run([compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(ROOT/'runtime'),str(source),str(ROOT/'runtime/menu_controls.c'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('Menu controls passed: full-height geometry for 2..14 cards, exact PAD/stylus routing, disabled/retained actions, drag cancellation, owner/state/layout transitions, expiry and held contact across returns. Native callers still require testing.')
if __name__=='__main__':main()
