#include "bag_controls.h"
static VitanumBagControls sBag;
static int sHeld,sAction=-1;
static uintptr_t sContactOwner;
static unsigned sContactState;
VitanumBagControls *Vitanum_BagControls(void){return &sBag;}
void Vitanum_BagControlsCancelAction(void){sAction=-1;}
void Vitanum_BagControlsClear(void){
    sBag.active=sBag.lifetime=sBag.validTargets=0;sAction=-1;++sBag.revision;
}
void Vitanum_BagControlsTick(void){if(sBag.lifetime && !--sBag.lifetime)Vitanum_BagControlsClear();}
int Vitanum_BagControlsOpen(uintptr_t owner,unsigned state,unsigned pockets,unsigned current,
    unsigned allowed,unsigned keepPocket){
    if(!owner || !pockets || pockets>8 || current>=pockets){Vitanum_BagControlsClear();return 0;}
    int changed=!sBag.active || owner!=sBag.owner || state!=sBag.state || pockets!=sBag.pockets ||
        current!=sBag.current || allowed!=sBag.allowed;
    if(!sBag.active || owner!=sBag.owner){sAction=-1;sBag.validTargets=0;}
    sBag.active=1;sBag.owner=owner;sBag.state=state;sBag.pockets=pockets;sBag.current=current;
    sBag.allowed=allowed;sBag.keepPocket=keepPocket;sBag.lifetime=4;
    if(changed)++sBag.revision;
    return changed;
}
int Vitanum_BagControlAction(unsigned cell){
    return cell<sBag.pockets?(int)cell:cell<sBag.pockets+4?(int)(8+cell-sBag.pockets):-1;
}
int Vitanum_BagControlCell(unsigned action){
    return action<sBag.pockets?(int)action:action>=8 && action<12?(int)(sBag.pockets+action-8):-1;
}
int Vitanum_BagControlRect(unsigned cell,VitanumViewport *rect){
    unsigned count=sBag.pockets+4,column=cell&1,row=cell/2,rows=(count+1-column)/2;
    if(!sBag.active || !rect || cell>=count || !rows)return 0;
    int top=row*544/rows,bottom=(row+1)*544/rows;
    *rect=(VitanumViewport){column?840:0,top,120,bottom-top};return 1;
}
unsigned Vitanum_BagControlsTouch(int x,int y,VitanumTouchPoint *point,int *stylus){
    *stylus=0;
    if(x<0 || y<0){sHeld=0;sAction=-1;return 0;}
    int pressed=!sHeld;sHeld=1;
    if(!sBag.active || !sBag.lifetime){sAction=-1;return 0;}
    if(pressed){
        sAction=-1;sContactOwner=sBag.owner;sContactState=sBag.state;
        for(unsigned cell=0;cell<sBag.pockets+4;++cell){
            VitanumViewport r;if(!Vitanum_BagControlRect(cell,&r))continue;
            int action=Vitanum_BagControlAction(cell);
            if(x>=r.x && x<r.x+r.width && y>=r.y && y<r.y+r.height &&
                (sBag.allowed&(1u<<action)) && (action>=8 || (sBag.validTargets&(1u<<action)))){
                sAction=action;break;
            }
        }
    }
    if(sContactOwner!=sBag.owner || sAction<0)return 0;
    if(sAction<8){
        if(!sBag.keepPocket || !(sBag.validTargets&(1u<<sAction))){sAction=-1;return 0;}
        *point=sBag.targets[sAction];*stylus=1;return 0;
    }
    if(sBag.state!=sContactState || !(sBag.allowed&(1u<<sAction))){sAction=-1;return 0;}
    static const unsigned buttons[]={0x40,0x80,1,2};
    return buttons[sAction-8];
}
