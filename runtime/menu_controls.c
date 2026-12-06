#include "menu_controls.h"
#include <string.h>
static VitanumMenuControls sMenu;
static int sHeld,sAction=-1;
static uintptr_t sContactOwner;
static unsigned sContactState;
static VitanumViewport sContactRect;
VitanumMenuControls *Vitanum_MenuControls(void){return &sMenu;}
void Vitanum_MenuControlsClear(uintptr_t owner){
    if(owner && owner!=sMenu.owner)return;
    sMenu.active=sMenu.lifetime=0;sAction=-1;++sMenu.revision;
    /* Keep physical contact until pen-up, including across child applications. */
}
void Vitanum_MenuControlsTick(void){if(sMenu.lifetime && !--sMenu.lifetime)Vitanum_MenuControlsClear(0);}
int Vitanum_MenuControlsOpen(uintptr_t owner,unsigned state,unsigned key,unsigned count,
    const VitanumMenuAction *actions,unsigned enabled,unsigned retain){
    if(!owner || count<2 || count>VITANUM_MENU_MAX_ACTIONS || !actions){Vitanum_MenuControlsClear(0);return 0;}
    unsigned mask=(1u<<count)-1;enabled&=mask;retain&=mask;
    int changed=!sMenu.active || sMenu.owner!=owner || sMenu.state!=state || sMenu.key!=key ||
        sMenu.count!=count || sMenu.enabled!=enabled || sMenu.retain!=retain ||
        memcmp(sMenu.actions,actions,count*sizeof(*actions));
    if(!sMenu.active || sMenu.owner!=owner || sMenu.count!=count ||
        (sAction>=0 && memcmp(&sMenu.actions[sAction],&actions[sAction],sizeof(*actions))))sAction=-1;
    sMenu.owner=owner;sMenu.state=state;sMenu.key=key;sMenu.count=count;
    sMenu.enabled=enabled;sMenu.retain=retain;sMenu.active=1;sMenu.lifetime=4;
    memcpy(sMenu.actions,actions,count*sizeof(*actions));
    if(changed)++sMenu.revision;
    return changed;
}
int Vitanum_MenuControlRect(unsigned cell,VitanumViewport *rect){
    if(!sMenu.active || !rect || cell>=sMenu.count)return 0;
    unsigned column=cell&1,row=cell/2,rows=(sMenu.count+1-column)/2;
    int top=row*544/rows,bottom=(row+1)*544/rows;
    *rect=(VitanumViewport){column?840:0,top,120,bottom-top};return 1;
}
unsigned Vitanum_MenuControlsTouch(int x,int y,VitanumTouchPoint *point,int *stylus){
    *stylus=0;
    if(x<0 || y<0){sHeld=0;sAction=-1;return 0;}
    int pressed=!sHeld;sHeld=1;
    if(!sMenu.active || !sMenu.lifetime){sAction=-1;return 0;}
    if(pressed){
        sAction=-1;sContactOwner=sMenu.owner;sContactState=sMenu.state;
        for(unsigned cell=0;cell<sMenu.count;++cell){
            VitanumViewport rect;if(!Vitanum_MenuControlRect(cell,&rect))continue;
            if(x>=rect.x && x<rect.x+rect.width && y>=rect.y && y<rect.y+rect.height &&
                (sMenu.enabled&(1u<<cell))){sAction=(int)cell;sContactRect=rect;break;}
        }
    }
    if(sAction<0 || sContactOwner!=sMenu.owner)return 0;
    if(x<sContactRect.x || x>=sContactRect.x+sContactRect.width ||
        y<sContactRect.y || y>=sContactRect.y+sContactRect.height){sAction=-1;return 0;}
    const VitanumMenuAction *action=&sMenu.actions[sAction];
    if(action->kind==VITANUM_MENU_STYLUS){
        if(!(sMenu.retain&(1u<<sAction))){sAction=-1;return 0;}
        *point=action->target;*stylus=1;return 0;
    }
    if(action->kind!=VITANUM_MENU_PAD || sMenu.state!=sContactState || !(sMenu.enabled&(1u<<sAction))){sAction=-1;return 0;}
    return action->pad&0xfff;
}
