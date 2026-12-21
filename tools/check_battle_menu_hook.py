#!/usr/bin/env python3
"""Compile the actual patched menu-input function against a controlled host
fixture, checking original readiness/tutorial/callback gates and cursor saves.
This is not a replacement for target gameplay or original legality tests.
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
    original=(ROOT/'engine/src/battle/battle_subscreen.c').read_text()
    start=original.index('int BattleSystem_MenuInput(BattleSubscreen *btlSubscreen)')
    end=original.index('BOOL BattleSubscreen_IsReady(',start)
    table_start=original.index('__attribute__((aligned(4))) static const int sMoveTargetSlotFlags')
    table=original[table_start:original.index('};',table_start)+2]
    flags_start=original.rindex('static void GetTargetSlotFlags(')
    flags=original[flags_start:original.index('static void GetBattlerTargetFlags(',flags_start)]
    with tempfile.TemporaryDirectory(prefix='vitanum-battle-hook-') as temp:
        p=Path(temp);source=p/'check.c'
        source.write_text(r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "battle_controls.h"
#define SDK_BUILD_VITA 1
#define GF_ASSERT assert
#define TRUE 1
#define TOUCHSCREEN_INPUT_NONE (-1)
#define BATTLE_TYPE_CATCH_TUTORIAL 4
#define PAD_BUTTON_A 1
#define PAD_BUTTON_B 2
#define SNELEMS(a) ((int)(sizeof(a)/sizeof((a)[0])))
typedef unsigned char u8;
typedef int BOOL;
static struct {unsigned pressedKeys;} gSystem;
#define MI_CpuClear8(p,n) memset(p,0,n)
typedef struct { int top; } Rect;
typedef union { Rect rect; } TouchScreenRect;
typedef struct BattleSubscreen BattleSubscreen;
typedef struct { int isActive,y,x; } MenuCursor;
typedef struct { struct {int isPresent;} targetMonData[4]; } TargetSelectData;
struct BattleSubscreen {
    int activeMenuConfigIndex,isPanelSliding,suppressActivationSfx,targetingLayout;
    void *battleSys,*cursorRenderer;
    MenuCursor cursor;
    union { struct { uint16_t moveIDs[4]; } moveData; TargetSelectData targetSelectData; } activeMenuData;
};
typedef struct {
    const TouchScreenRect *touchScreenRects;
    const int *buttonResults,*buttonSlots;
    int (*handleCursorInput)(BattleSubscreen*,int);
    int (*processInput)(BattleSubscreen*,int,int);
    void (*saveCursorPos)(BattleSubscreen*,int);
} BattleMenuConfig;
static BattleMenuConfig sBattleMenuConfigs[8];
static const unsigned char sMoveMenuButtonLayout[3][2]={{1,2},{3,4},{0,0}};
static const unsigned char sBattleMenuButtonLayout[2][3]={{0,0,0},{1,3,2}};
static const unsigned char sSelectTargetMenuButtonLayout[3][2]={{3,1},{0,2},{4,4}};
static const unsigned char sYesNoMenuButtonLayout[2][1]={{0},{1}};
static const unsigned char palParkMenuButtonLayout[2][1]={{0},{1}};
static int calls,processCalls,saves,selection=-1,logical=-1,tutorial,type,reject,hideCalls,keyCalls,expectedSaved;
static int BattleSystem_Cursor_Menu(BattleSubscreen*b,int hidden) {b->cursor.y=0;b->cursor.x=0;return -1;}
static int BattleSystem_Cursor_Moves(BattleSubscreen*b,int hidden) {b->cursor.y=0;b->cursor.x=0;return -1;}
static int BattleSystem_Cursor_Battler(BattleSubscreen*b,int hidden) {b->cursor.y=0;b->cursor.x=0;return -1;}
static int BattleSystem_Cursor_YesNo(BattleSubscreen*b,int hidden) {b->cursor.y=0;b->cursor.x=0;return -1;}
static int BattleSystem_Cursor_PalPark(BattleSubscreen*b,int hidden) {b->cursor.y=0;b->cursor.x=0;return -1;}
static void BattleSystem_SetBattlersByType(void*b,u8*out) {for(int i=0;i<6;++i)out[i]=i<2 ? 0 : i-2;}
static int BattleSystem_GetBattleType(void*b) {return type;}
static int GetCatchTutorialInput(BattleSubscreen*b) {return tutorial;}
static int TouchScreen_CheckRectanglePressed(const TouchScreenRect*r) {return logical;}
static int BattleSystem_MenuKeys(BattleSubscreen*b) {++keyCalls;return -1;}
static void CursorRenderer_HideAllSprites(void*c) {++hideCalls;}
static int process(BattleSubscreen*b,int value,int slot) {++processCalls;return reject ? -1 : value;}
static int BattleSubscreen_ProcessStopInput(BattleSubscreen*b,int value,int slot) {return process(b,value,slot);}
static void save(BattleSubscreen*b,int index) {++saves;assert(index==expectedSaved);}
static int Vitanum_BattleMenuInput(BattleSubscreen*b,int mode,unsigned allowed,int initial,unsigned groupMask) {
    ++calls;Vitanum_BattleControlsOpen(mode,allowed,(uintptr_t)b,b->activeMenuConfigIndex);
    Vitanum_BattleControls()->groupMask=groupMask;
    return selection;
}
''' + table + '\n' + flags + original[start:end] + r'''
int main(void) {
    TouchScreenRect all[]={{{24}},{{144}},{{144}},{{152}},{{255}}};
    TouchScreenRect first[]={{{24}},{{255}}};
    int results[]={11,22,33,44,55},slots[]={1,2,3,4,5};
    for (int i=0;i<4;++i) sBattleMenuConfigs[i]=(BattleMenuConfig){all,results,slots,BattleSystem_Cursor_Menu,process,save};
    sBattleMenuConfigs[1].handleCursorInput=BattleSystem_Cursor_Moves;
    sBattleMenuConfigs[2].handleCursorInput=0;
    sBattleMenuConfigs[3].touchScreenRects=first;
    BattleSubscreen b={0};
    b.isPanelSliding=1;assert(BattleSystem_MenuInput(&b)==-1 && !calls && !processCalls);
    b.isPanelSliding=0;sBattleMenuConfigs[0].touchScreenRects=0;
    assert(BattleSystem_MenuInput(&b)==-1 && !calls && !processCalls);sBattleMenuConfigs[0].touchScreenRects=all;
    type=BATTLE_TYPE_CATCH_TUTORIAL;tutorial=0;
    assert(BattleSystem_MenuInput(&b)==11 && !calls && processCalls==1 && saves==1);
    type=0;selection=1;expectedSaved=1;
    assert(BattleSystem_MenuInput(&b)==22 && calls==1 && processCalls==2 && saves==2 && !Vitanum_BattleControls()->mode);
    /* The original legality callback may refuse a chosen index. It must not
     * save/accept/close that rejected selection. */
    reject=1;assert(BattleSystem_MenuInput(&b)==-1 && saves==2 && Vitanum_BattleControls()->mode==1);reject=0;
    selection=-1;logical=0;expectedSaved=0;assert(BattleSystem_MenuInput(&b)==11);logical=-1;
    b.activeMenuConfigIndex=1;b.activeMenuData.moveData.moveIDs[0]=33;
    b.activeMenuData.moveData.moveIDs[1]=110;
    assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->allowed==7);
    b.activeMenuConfigIndex=3;assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->allowed==1);
    int previous=calls;b.activeMenuConfigIndex=2;assert(BattleSystem_MenuInput(&b)==-1 && calls==previous && keyCalls==1 && !Vitanum_BattleControls()->mode);
    assert(hideCalls==3);
    TouchScreenRect targets[]={{{88}},{{8}},{{88}},{{8}},{{152}},{{255}}};
    TouchScreenRect choices[]={{{40}},{{112}},{{255}}};
    for (int i=4;i<8;++i) sBattleMenuConfigs[i]=(BattleMenuConfig){choices,results,slots,BattleSystem_Cursor_YesNo,process,0};
    sBattleMenuConfigs[4].touchScreenRects=targets;sBattleMenuConfigs[4].handleCursorInput=BattleSystem_Cursor_Battler;
    b.activeMenuConfigIndex=4;
    /* Use the actual native availability table/helper across all presence masks. */
    for (int layout=0;layout<SNELEMS(sMoveTargetSlotFlags);++layout) for (int present=0;present<16;++present) {
        b.targetingLayout=layout;unsigned expected=16;
        for (int i=0;i<4;++i) {
            b.activeMenuData.targetSelectData.targetMonData[i].isPresent=(present>>i)&1;
            if ((present&(1<<i)) && sMoveTargetSlotFlags[layout][i]) expected|=1u<<i;
        }
        assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->allowed==expected);
        unsigned grouped=layout==1 || layout==2 || layout==3 || layout==5 || layout==7;
        assert(Vitanum_BattleControls()->groupMask==(grouped ? expected&15 : 0));
    }
    b.activeMenuConfigIndex=5;assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->mode==VITANUM_BATTLE_CHOICES);
    sBattleMenuConfigs[6].handleCursorInput=BattleSystem_Cursor_PalPark;
    b.activeMenuConfigIndex=6;assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->mode==VITANUM_BATTLE_PAL_PARK);
    sBattleMenuConfigs[7].touchScreenRects=first;sBattleMenuConfigs[7].handleCursorInput=0;sBattleMenuConfigs[7].processInput=BattleSubscreen_ProcessStopInput;
    b.activeMenuConfigIndex=7;assert(BattleSystem_MenuInput(&b)==-1 && Vitanum_BattleControls()->mode==VITANUM_BATTLE_STOP);
}
''')
        binary=p/'check'
        subprocess.run([cc,'-std=c11','-I',str(ROOT/'runtime'),str(source),str(ROOT/'runtime/battle_controls.c'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('Actual original menu hook readiness, tutorial, callback refusal, masks and cursor-save checks passed.')
if __name__=='__main__':main()
