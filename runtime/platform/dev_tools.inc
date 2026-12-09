/* In-game developer overlay. Game RAM only: never invokes a save operation. */
#include "dev_tools.h"
#include "dev_tools_state.h"
#include "pokedex.h"
#include "party.h"
#include "save_player.h"
#include "trainer_info.h"
#include "struct_defs/battle_system.h"
#include "battle/battle_lib.h"
#include "battle/common.h"
#include "bag.h"
#include "poketch.h"
#include "field_system.h"
#include "poketch_overlay.h"
#include "wide_menu.h"
#include "field/field_system.h"
#include "field_task.h"
#include "overlay005/enable_poketch_task.h"
static VitanumDevState sDev;
static SaveData *sDevSave;
static uint32_t *sDevPixels;
static unsigned sDevPainted;
static char sDevMessage[80]="Changes stay in game RAM until you save.";
int Vitanum_DevToolsActive(void) { return sDev.active!=0; }
int Vitanum_DevToolsInfiniteHP(void) { return sDev.hp!=0; }
int Vitanum_DevToolsInfinitePP(void) { return sDev.pp!=0; }
int Vitanum_DevToolsCatchRate(void) { return sDev.catchRate!=0; }
void Vitanum_DevToolsBindSave(void *save) { sDevSave=save; }

static int sPoketchGrantPending;
int Vitanum_RequestPoketchGrant(void){if(!sDevSave||Poketch_IsEnabled(SaveData_GetPoketch(sDevSave)))return 0;sPoketchGrantPending=1;return 1;}
static BOOL DevGrantPoketchTask(FieldTask *task){int *state=FieldTask_GetState(task);if(!*state){++*state;FieldSystem_EnablePoketch(task);return FALSE;}return TRUE;}
void Vitanum_PoketchGrantTick(void *ptr){FieldSystem *f=ptr;if(!sPoketchGrantPending||sDev.active||!f||!f->runningFieldMap||!f->unk_04||FieldSystem_IsRunningTask(f))return;
 if(Poketch_IsEnabled(SaveData_GetPoketch(f->saveData))){sPoketchGrantPending=0;return;}
 FieldSystem_CreateTask(f,DevGrantPoketchTask,NULL);sPoketchGrantPending=0;
}
static void DevFillItems(void) {
    Bag *bag=SaveData_GetBag(sDevSave);
    BagItem *pockets[8]={bag->items,bag->medicine,bag->pokeballs,bag->tmHms,
        bag->berries,bag->mail,bag->battleItems,bag->keyItems};
    const unsigned sizes[8]={ITEM_POCKET_SIZE,MEDICINE_POCKET_SIZE,POKEBALL_POCKET_SIZE,TMHM_POCKET_SIZE,
        BERRY_POCKET_SIZE,MAIL_POCKET_SIZE,BATTLE_ITEM_POCKET_SIZE,KEY_ITEM_POCKET_SIZE};
    unsigned added=0,skipped=0;
    for (unsigned item=1;item<MAX_ITEMS;++item) {
        /* Unused IDs have no item. Safari Balls use the Safari game counter. */
        if ((item>=ITEM_UNUSED_113 && item<=ITEM_UNUSED_134) || item==ITEM_SAFARI_BALL) continue;
        unsigned pocket=Item_LoadParam(item,ITEM_PARAM_FIELD_POCKET,HEAP_ID_SYSTEM);
        if (pocket>=8) { ++skipped;continue; }
        BagItem *slot=NULL,*empty=NULL;
        for (unsigned i=0;i<sizes[pocket];++i) {
            BagItem *p=&pockets[pocket][i];
            if (p->item==item) { slot=p;break; }
            if (!p->item && !empty) empty=p;
        }
        if (!slot) slot=empty;
        if (!slot) { ++skipped;continue; }
        slot->item=item;slot->quantity=999;++added;
    }
    Pocket_Sort(bag->berries,BERRY_POCKET_SIZE);
    Pocket_Sort(bag->tmHms,TMHM_POCKET_SIZE);
    snprintf(sDevMessage,sizeof(sDevMessage),"999 each: %u items; %u could not fit.",added,skipped);
}
static void DevApply(int action) {
    Pokedex *dex=SaveData_GetPokedex(sDevSave);
    if (action==DEV_RESET_DEX) {
        BOOL obtained=Pokedex_IsObtained(dex),national=Pokedex_IsNationalDexObtained(dex);
        Pokedex_Init(dex);
        if (obtained) Pokedex_ObtainPokedex(dex);
        if (national) Pokedex_ObtainNationalDex(dex);
        snprintf(sDevMessage,sizeof(sDevMessage),"Pokedex seen/caught records reset.");
    } else if (action==DEV_FILL_DEX) {
        Pokemon *mon=Pokemon_New(HEAP_ID_SYSTEM);
        if (!mon) { snprintf(sDevMessage,sizeof(sDevMessage),"Not enough memory for this action.");return; }
        for (unsigned species=1;species<=SPECIES_ARCEUS;++species) {
            Pokemon_InitWith(mon,species,5,0,FALSE,0,OTID_NOT_SHINY,0);
            Pokedex_Capture(dex,mon);
        }
        Heap_Free(mon);Pokedex_ObtainPokedex(dex);Pokedex_ObtainNationalDex(dex);
        snprintf(sDevMessage,sizeof(sDevMessage),"All 493 species marked seen and caught.");
    } else if (action==DEV_ITEMS) DevFillItems();
    else if (action==DEV_MONEY) {
        unsigned money=TrainerInfo_SetMoney(SaveData_GetTrainerInfo(sDevSave),UINT32_MAX);
        snprintf(sDevMessage,sizeof(sDevMessage),"Money set to the game maximum: %u.",money);
    } else if(action==DEV_POKETCH){
        Poketch *poketch=SaveData_GetPoketch(sDevSave);
        for(int app=0;app<POKETCH_APPID_MAX;++app)Poketch_RegisterApp(poketch,(enum PoketchAppID)app);
        Vitanum_RequestPoketchGrant();
        snprintf(sDevMessage,sizeof(sDevMessage),"All %u apps unlocked; Poketch starts after closing.",(unsigned)POKETCH_APPID_MAX);
    } else if(action==DEV_ROOM){extern int Vitanum_RequestDevRoomTeleport(void);Vitanum_RequestDevRoomTeleport();sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else snprintf(sDevMessage,sizeof(sDevMessage),"Developer toggle updated. No save written.");
}
int Vitanum_DevToolsInput(unsigned buttons) {
    const int context=sDevSave ? Vitanum_DevToolsContext() : 0;
    unsigned wasActive=sDev.active,wasGate=sDev.releaseGate;
    int action=VitanumDev_Step(&sDev,buttons,context);
    if (sDev.active && !sDevPixels) {
        sDevPixels=malloc(480u*272u*sizeof(*sDevPixels));
        if (!sDevPixels) { sDev.active=0;sDev.releaseGate=1;action=0; }
        sDevPainted=0;
    }
    if (action && sDevSave) DevApply(action);
    if (!sDev.active && sDevPixels) { free(sDevPixels);sDevPixels=NULL; }
    return wasActive || wasGate || sDev.active || sDev.releaseGate;
}
void Vitanum_DevToolsFieldTick(void *save) {
    Vitanum_DevToolsBindSave(save);
    PoketchSystem *poketch=FieldSystem_GetPoketchSystem();
    Vitanum_PoketchOverlayAvailable(poketch && (poketch->systemState==POKETCH_SYSTEM_UPDATE || poketch->systemState==POKETCH_SYSTEM_CHANGE_APP) && !PoketechSystem_IsRunningTask(poketch));
    if (!sDev.hp && !sDev.pp) return;
    Party *party=SaveData_GetParty(save);
    for (int i=0;i<Party_GetCurrentCount(party);++i) {
        Pokemon *mon=Party_GetPokemonBySlotIndex(party,i);
        if (sDev.hp) {
            u16 max=Pokemon_GetValue(mon,MON_DATA_MAX_HP,NULL);
            Pokemon_SetValue(mon,MON_DATA_HP,&max);
        }
        if (sDev.pp) for (int m=0;m<4;++m) {
            u8 pp=Pokemon_GetValue(mon,MON_DATA_MOVE1_MAX_PP+m,NULL);
            Pokemon_SetValue(mon,MON_DATA_MOVE1_PP+m,&pp);
        }
    }
}
void Vitanum_DevToolsBattleTick(void *ptr) {
    if (!sDev.pp) return;
    BattleSystem *battle=ptr;
    if (!battle || !battle->battleInitialized || !battle->battleCtx) return;
    for (int b=0;b<battle->maxBattlers;++b) if (!(BattleSystem_GetBattlerType(battle,b)&BATTLER_THEM)) {
        BattleMon *mon=&battle->battleCtx->battleMons[b];
        for (int m=0;m<4;++m) mon->ppCur[m]=MoveTable_CalcMaxPP(mon->moves[m],mon->ppUps[m]);
        BattleMon_CopyToParty(battle,battle->battleCtx,b);
    }
}
static void DevRect(int x,int y,int w,int h,uint32_t color) {
    for (int py=y;py<y+h;++py) for (int px=x;px<x+w;++px) sDevPixels[py*480+px]=color;
}
static void DevText(const char *text,int x,int y,uint32_t color) {
    String *s=Mods_StringFromUtf8(text,HEAP_ID_SYSTEM);
    if (!s) return;
    drawCharsFontBuf(sDevPixels,480,272,FONT_SYSTEM,s->data,s->size,x,y,464,1,color,abgr(0xD8,0xD8,0xD0),1);
    String_Free(s);
}
const uint32_t *Vitanum_DevToolsPixels(unsigned *revision) {
    if (!sDev.active || !sDevPixels) return NULL;
    if (sDevPainted!=sDev.revision) {
        const uint32_t ink=abgr(0x28,0x30,0x28),light=abgr(0xF8,0xF8,0xF0),green=abgr(0x68,0x78,0x60);
        DevRect(0,0,480,272,green);DevRect(6,6,468,260,ink);DevRect(8,8,464,256,light);
        DevRect(12,12,456,22,green);DevText("DEVELOPER MENU",24,15,light);
        const char *labels[]={"Reset Pokedex","Fill Pokedex","999 of every bag item","Infinite HP","Infinite PP","100% catch rate","Max money","Unlock all Poketch apps","Teleport to dev room","Close"};
        for (unsigned row=0;row<DEV_ACTION_COUNT;++row) {
            const int y=37+(int)row*17;
            BOOL disabled=Vitanum_DevToolsContext()==2 && (row<3 || row==6 || row==7 || row==8);
            if (row==sDev.cursor) { DevRect(16,y-1,448,18,green);DevText(">",22,y,light); }
            uint32_t color=row==sDev.cursor ? light : disabled ? abgr(0x98,0x98,0x90) : ink;
            DevText(labels[row],38,y,color);
            if (row>=3 && row<=5) {
                unsigned enabled=row==3?sDev.hp:row==4?sDev.pp:sDev.catchRate;
                DevText(enabled?"ON":"OFF",414,y,color);
            }
        }
        DevText(Vitanum_DevToolsContext()==2 ? "Dex/items/money/apps/teleport: field only." : sDevMessage,18,218,ink);
        DevText("D-pad: select   Confirm: apply   L+Start / B: close",18,243,ink);
        sDevPainted=sDev.revision;
    }
    *revision=sDev.revision;return sDevPixels;
}
