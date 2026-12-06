/* Included after the original party menu functions and tables. */
#include "vita_menu_art.inc"
static void VitanumPartyMenuFrame(PartyMenuApplication *application,int state){
    VitanumMenuAction actions[14]={0};unsigned valid=0,present=0;
    const int slotsReady=state==PARTY_MENU_STATE_DEFAULT || state==PARTY_MENU_STATE_USE_ITEM ||
        state==PARTY_MENU_STATE_GIVE_ITEM || state==PARTY_MENU_STATE_TEACH_MOVE ||
        state==PARTY_MENU_STATE_TEACH_MOVE_HANDLE_INPUT || state==PARTY_MENU_STATE_SELECT_SWITCH_SLOT ||
        state==PARTY_MENU_STATE_HP_TRANSFER_FIELD_MOVE;
    unsigned pads=state!=PARTY_MENU_STATE_START && state!=PARTY_MENU_STATE_FADE_OUT &&
        state!=PARTY_MENU_STATE_WAIT_FADE_OUT && state!=PARTY_MENU_STATE_DO_SWITCH &&
        state!=PARTY_MENU_STATE_FORM_CHANGE && state!=PARTY_MENU_STATE_WAIT_FORM_CHANGE?63:0;
    if(application->hideCancel && state==PARTY_MENU_STATE_DEFAULT)pads&=~32u;
    unsigned key=application->currPartySlot|(application->unk_B0C<<4)|(application->unk_B0D<<8);
    for(unsigned i=0;i<6;++i){
        actions[i].kind=VITANUM_MENU_STYLUS;
        if(application->partyMembers[i].isPresent){
            present|=1u<<i;int left=sTouchScreenButtonCoords[i][0]*8,top=sTouchScreenButtonCoords[i][1]*8;
            if(ShouldShowSubscreen(application) && VitanumMenuTarget(application->bgConfig,left,top,left+40,top+40,&actions[i].target))valid|=1u<<i;
            const charcode_t *name=String_GetData(application->partyMembers[i].name);
            for(unsigned j=0;j<String_Length(application->partyMembers[i].name);++j)key=(key*16777619u)^name[j];
        }
    }
    VitanumMenuSetPads(actions,6);
    unsigned enabled=(slotsReady?valid:0)|(pads<<6);
    int changed=Vitanum_MenuControlsOpen((uintptr_t)application,state,key,12,actions,enabled,slotsReady?valid:0);
    VitanumMenuControls *view=Vitanum_MenuControls();
    if(changed){
        memset(view->pixels,0,sizeof(view->pixels));
        for(unsigned i=0;i<6;++i){
            int left=sTouchScreenButtonCoords[i][0]*8,top=sTouchScreenButtonCoords[i][1]*8;
            VitanumMenuPaintCell(application->bgConfig,i,(present>>i)&1?left:-1,top,1,
                application->currPartySlot==i,(enabled>>i)&1,(present>>i)&1?application->partyMembers[i].name:NULL);
        }
        VitanumMenuPaintPads(application->bgConfig,6,pads,HEAP_ID_PARTY_MENU);++view->revision;
    }
    char json[512];snprintf(json,sizeof(json),
        "{\"kind\":\"party\",\"state\":%d,\"mode\":%u,\"slot\":%u,\"present\":%u,\"validTargets\":%u,\"enabled\":%u,\"hideCancel\":%u,\"switchSource\":%u}\n",
        state,application->partyMenu->mode,application->currPartySlot,present,valid,enabled,
        application->hideCancel,application->selectTargetSlot);
    VitanumMenuSnapshot(json);
}
