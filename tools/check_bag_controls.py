#!/usr/bin/env python3
"""Exercise actual Bag side geometry, controller/stylus and contact ownership."""
from pathlib import Path
import os,shutil,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include <assert.h>
#include "bag_controls.h"
static unsigned touch(int action,int *stylus,VitanumTouchPoint *point) {
    VitanumViewport rect;assert(Vitanum_BagControlRect(Vitanum_BagControlCell(action),&rect));
    return Vitanum_BagControlsTouch(rect.x+60,rect.y+rect.height/2,point,stylus);
}
static void up(){VitanumTouchPoint p;int stylus;assert(!Vitanum_BagControlsTouch(-1,-1,&p,&stylus) && !stylus);}
static void open(unsigned count,unsigned state,unsigned mask,unsigned keep) {
    Vitanum_BagControlsOpen(100,state,count,0,mask,keep);
    VitanumBagControls *v=Vitanum_BagControls();v->validTargets=(1u<<count)-1;
    for(unsigned i=0;i<count;++i)v->targets[i]=(VitanumTouchPoint){20+i,40+i};
}
int main(){
    for(unsigned count=1;count<=8;++count){
        open(count,1,0xfff,1);
        for(unsigned cell=0;cell<count+4;++cell){
            int action=Vitanum_BagControlAction(cell);assert(action>=0 && Vitanum_BagControlCell(action)==(int)cell);
            VitanumViewport r;assert(Vitanum_BagControlRect(cell,&r));assert(r.y>=0 && r.y+r.height<=544);
        }
        for(int column=0;column<2;++column)for(int y=0;y<544;++y){
            int covered=0;for(unsigned cell=0;cell<count+4;++cell){VitanumViewport r;assert(Vitanum_BagControlRect(cell,&r));covered+=r.x==(column?840:0) && y>=r.y && y<r.y+r.height;}
            assert(covered==1);
        }
    }
    VitanumTouchPoint point={};int stylus;
    open(8,1,0xfff,1);up();assert(!touch(3,&stylus,&point) && stylus && point.x==23 && point.y==43);
    // Original pocket animation keeps its initiating contact even while new
    // pocket presses are disabled. Modal transitions release that ownership.
    Vitanum_BagControlsOpen(100,2,8,3,0,1);assert(!touch(4,&stylus,&point) && stylus && point.x==23);
    Vitanum_BagControlsOpen(100,4,8,3,0xf00,0);assert(!touch(3,&stylus,&point) && !stylus);
    open(8,1,0xfff,1);assert(!touch(3,&stylus,&point) && !stylus);up();
    assert(touch(8,&stylus,&point)==0x40 && !stylus);assert(touch(9,&stylus,&point)==0x40);
    Vitanum_BagControlsOpen(100,4,8,0,0xfff,0);assert(!touch(8,&stylus,&point));up();
    assert(touch(10,&stylus,&point)==1);Vitanum_BagControlsClear();open(8,1,0xfff,1);assert(!touch(10,&stylus,&point));up();
    VitanumViewport back;assert(Vitanum_BagControlRect(Vitanum_BagControlCell(11),&back));
    assert(touch(11,&stylus,&point)==2);for(int i=0;i<4;++i)Vitanum_BagControlsTick();
    assert(!Vitanum_BagControlsTouch(back.x+60,back.y+back.height/2,&point,&stylus));up();
    open(8,1,0xfff,1);Vitanum_BagControls()->validTargets&=~(1u<<2);assert(!touch(2,&stylus,&point) && !stylus);up();
    open(8,1,0xfff,1);assert(!Vitanum_BagControlsTouch(400,200,&point,&stylus));assert(!touch(10,&stylus,&point));up();
    open(8,1,0xfff,1);assert(touch(9,&stylus,&point)==0x80);Vitanum_BagControlsOpen(101,1,8,0,0xfff,1);assert(!touch(9,&stylus,&point));up();
    open(8,1,0xfff,1);assert(touch(10,&stylus,&point)==1);Vitanum_BagControlsCancelAction();assert(!touch(10,&stylus,&point));up();assert(touch(10,&stylus,&point)==1);up();
    Vitanum_BagControlsOpen(100,1,0,0,0xfff,1);assert(!Vitanum_BagControls()->active);
}
'''
def main():
    compiler=os.environ.get('CC') or next((shutil.which(x) for x in ('cc','clang','clang-18','gcc') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CC to a host C compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-bag-controls-') as directory:
        temp=Path(directory);source=temp/'check.c';source.write_text(SOURCE);binary=temp/'check'
        subprocess.run([compiler,'-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(ROOT/'runtime'),
            str(source),str(ROOT/'runtime/bag_controls.c'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('Bag side-control checks passed: complete column coverage for 1..8 pockets, action maps, native stylus targets, PAD held bits, modal/owner/lifetime changes and no held-contact retargeting. Native assets, masks and gameplay validation remain required.')
if __name__=='__main__':main()
