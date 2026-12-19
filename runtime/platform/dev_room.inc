/* Isolated native test room. No direct save-file writes. Original applications
 * and original field tasks own gameplay, prizes, Seals and Poffin animations. */
#include "field/field_system.h"
#include "field_map_change.h"
#include "field_transition.h"
#include "map_header_data.h"
#include "location.h"
#include "billboard.h"
#include "overlay005/field_effect_manager.h"
#include "poffin_berry_selection_context.h"
#include "unk_0203D1B8.h"
#include "unk_02097B18.h"
#include "struct_defs/struct_0203E608.h"
#include "math_util.h"
#include "encounter.h"
#include "unk_0202C9F4.h"
#include "sound_playback.h"
#include "generated/object_events_gfx.h"
#include "generated/movement_types.h"
#include "generated/map_headers.h"
#include "generated/species.h"
#include "generated/items.h"
#define DEV_ROOM_MAP MAP_HEADER_UNKNOWN_324
#define DEV_ROOM_SCRIPT 0xf100u
#define DEV_ROOM_CUSTOM_NPC_COUNT 16
#define DEV_ROOM_MAX_OBJECTS (6 + 1 + DEV_ROOM_CUSTOM_NPC_COUNT)
static Location sDevRoomReturn,sDevRoomSpawn;
static int sDevRoomBootChecked,sDevRoomHaveReturn,sDevRoomMapActive;
static Billboard *sDevRoomGrass[16];
static FieldEffectManager *sDevRoomGrassOwner;
static ObjectEvent sDevRoomObjects[DEV_ROOM_MAX_OBJECTS];
static WildEncounters sDevRoomEncounters;

#include "dev_room_ui.inc"

typedef struct {
    const char *id;
    const char *name;
    const char *mmodelRel;
    unsigned gfxId;
    int mmodelMember;
    int x, z, dir;
} DevRoomCustomNpcSpec;

static const DevRoomCustomNpcSpec sDevRoomCustomNpcs[DEV_ROOM_CUSTOM_NPC_COUNT] = {
    /* Row 1: Main Boss & Event Cast (z=10, facing South, north of spawn) */
    { "zero",     "Zero",         "zero/bin/zero_mmodel.nsbtx",         OBJ_EVENT_GFX_ACE_TRAINER_F,      13,  11, 10, FACE_DOWN },
    { "kaine",    "Kaine",        "kaine/bin/kaine_mmodel.nsbtx",       OBJ_EVENT_GFX_ACE_TRAINER_M,      10,  13, 10, FACE_DOWN },
    { "accord",   "Accord",       "accord/bin/accord_mmodel.nsbtx",     OBJ_EVENT_GFX_ACE_TRAINER_SNOW_F, 67,  15, 10, FACE_DOWN },
    { "zinnia",   "Zinnia",       "zinnia/bin/zinnia_mmodel.nsbtx",     OBJ_EVENT_GFX_ACE_TRAINER_SNOW_M, 66,  17, 10, FACE_DOWN },
    { "victoria", "Victoria",     "victoria/bin/victoria_mmodel.nsbtx", OBJ_EVENT_GFX_ARGENTA,            379, 19, 10, FACE_DOWN },
    { "serra",    "Serra",        "serra/bin/serra_mmodel.nsbtx",       OBJ_EVENT_GFX_ARTIST,             42,  21, 10, FACE_DOWN },
    /* Row 2: South Foyer Cast (z=16, facing North, south of spawn) */
    { "aizen",    "Aizen",        "gallery/aizen_mmodel.nsbtx",         OBJ_EVENT_GFX_BARRY,              127, 10, 16, FACE_UP },
    { "rukia",    "Rukia",        "gallery/rukia_mmodel.nsbtx",         OBJ_EVENT_GFX_BATTLE_GIRL,        6,   12, 16, FACE_UP },
    { "rina",     "Rina Tennoji", "gallery/rina_mmodel.nsbtx",          OBJ_EVENT_GFX_BEAUTY,             12,  14, 16, FACE_UP },
    { "yohane",   "Yohane",       "gallery/yohane_mmodel.nsbtx",        OBJ_EVENT_GFX_BERTHA,             114, 16, 16, FACE_UP },
    { "kisikil",  "Ki-sikil",     "gallery/kisikil_mmodel.nsbtx",       OBJ_EVENT_GFX_BLACK_BELT,         49,  18, 16, FACE_UP },
    { "lilla",    "Lil-la",       "gallery/lilla_mmodel.nsbtx",         OBJ_EVENT_GFX_BUCK,               123, 20, 16, FACE_UP },
    /* Row 3: East Wing Cast (z=13, facing South, right of Music PC) */
    { "devola",   "Devola",       "gallery/devola_mmodel.nsbtx",        OBJ_EVENT_GFX_BUG_CATCHER,        4,   19, 13, FACE_DOWN },
    { "popola",   "Popola",       "gallery/popola_mmodel.nsbtx",        OBJ_EVENT_GFX_BYRON,              111, 21, 13, FACE_DOWN },
    { "maya",     "Maya",         "gallery/maya_mmodel.nsbtx",          OBJ_EVENT_GFX_CAITLIN,            382, 23, 13, FACE_DOWN },
    { "suisei",   "Suisei",       "gallery/suisei_mmodel.nsbtx",        OBJ_EVENT_GFX_CAMERAMAN,          21,  27, 13, FACE_DOWN },
};

static struct { u8 *data; u32 size; int loaded; } sDevRoomMmodelCache[1 + DEV_ROOM_CUSTOM_NPC_COUNT];

static int devRoomLoadMmodelSlot(int slot, const char *rel, const u8 **outData, u32 *outSize)
{
    if (!sDevRoomMmodelCache[slot].loaded) {
        sDevRoomMmodelCache[slot].loaded = 1;
        static const char *kRoots[3] = {
            "app0:assets/custom/",
            "assets/custom/",
            "ux0:data/VITAnum/assets/custom/",
        };
        char path[256];
        for (int i = 0; i < 3; ++i) {
            snprintf(path, sizeof(path), "%s%s", kRoots[i], rel);
            FILE *f = fopen(path, "rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long sz = ftell(f);
                fseek(f, 0, SEEK_SET);
                if (sz > 0 && sz < 65536) {
                    u8 *buf = malloc((size_t)sz);
                    if (buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
                        sDevRoomMmodelCache[slot].data = buf;
                        sDevRoomMmodelCache[slot].size = (u32)sz;
                    } else if (buf) {
                        free(buf);
                    }
                }
                fclose(f);
                if (sDevRoomMmodelCache[slot].data) break;
            }
        }
    }
    if (!sDevRoomMmodelCache[slot].data) return 0;
    *outData = sDevRoomMmodelCache[slot].data;
    *outSize = sDevRoomMmodelCache[slot].size;
    return 1;
}

int Vitanum_DevRoomNarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize)
{
    if (!sDevRoomMapActive || narcID != NARC_INDEX_DATA__MMODEL__MMODEL) return 0;
    /* Slot 0: Music Player PC (OBJ_EVENT_GFX_AARON = 113) — ALWAYS active in Dev Room */
    if (memberIndex == 113) {
        return devRoomLoadMmodelSlot(0, "gallery/jukebox_pc_mmodel.nsbtx", outData, outSize);
    }
    /* Slots 1..16: Custom NPCs — ONLY when Custom Content is enabled */
    if (!Vitanum_CustomContentEnabled()) return 0;
    for (int i = 0; i < DEV_ROOM_CUSTOM_NPC_COUNT; ++i) {
        if (memberIndex == sDevRoomCustomNpcs[i].mmodelMember) {
            return devRoomLoadMmodelSlot(1 + i, sDevRoomCustomNpcs[i].mmodelRel, outData, outSize);
        }
    }
    return 0;
}

void Vitanum_DevRoomOpenSheetForDemo(int idx)
{
    if (idx >= 0 && idx < DEV_ROOM_CUSTOM_NPC_COUNT) {
        drOpenSpriteSheet(sDevRoomCustomNpcs[idx].id, sDevRoomCustomNpcs[idx].name);
    }
}

void Vitanum_DevRoomOpenJukeForDemo(int playTrackIdx)
{
    drOpenJukebox();
    if (playTrackIdx >= 0 && playTrackIdx < DEV_JUKE_TRACK_COUNT) {
        sDevUI.jukeCursor = playTrackIdx;
        drJukePlayTrack(playTrackIdx);
        sDevUI.revision++;
    }
}

void Vitanum_DevRoomCloseUIForDemo(void)
{
    drClose();
}
extern void Vitanum_SetBattleSubmenuScreen(int active);
extern int Vitanum_DevMiningBegin(FieldTask *task);
extern int Vitanum_DevMiningActive(void);
static int devRoomMap(const FieldSystem *f){return f&&f->location&&f->location->mapHeaderID==DEV_ROOM_MAP;}
static int devRoomGrass(int x,int z){return x>=6&&x<=9&&z>=11&&z<=14;}
static void devCrackInit(void);static void devCrackFree(void);
static void devRoomRememberReturn(const Location *loc){
 if(loc->mapHeaderID==DEV_ROOM_MAP)return;sDevRoomReturn=*loc;sDevRoomReturn.warpId=WARP_ID_NONE;sDevRoomHaveReturn=1;
 FILE *file=fopen("dev-room-return.bin","wb");if(file){u32 magic=0x44565231;fwrite(&magic,4,1,file);fwrite(&sDevRoomReturn,sizeof(sDevRoomReturn),1,file);fclose(file);}
}
static void devRoomReadReturn(void){
 if(sDevRoomHaveReturn)return;FILE *file=fopen("dev-room-return.bin","rb");u32 magic=0;Location loc;
 if(file){int ok=fread(&magic,4,1,file)==1&&fread(&loc,sizeof(loc),1,file)==1;fclose(file);if(ok&&magic==0x44565231&&loc.mapHeaderID!=DEV_ROOM_MAP&&loc.mapHeaderID>0&&loc.mapHeaderID<MAP_HEADER_COUNT&&loc.x>=0&&loc.z>=0&&loc.x<4096&&loc.z<4096&&loc.warpId==WARP_ID_NONE&&loc.faceDirection>=FACE_UP&&loc.faceDirection<=FACE_RIGHT){sDevRoomReturn=loc;sDevRoomHaveReturn=1;}}
 if(!sDevRoomHaveReturn){Location_Set(&sDevRoomReturn,MAP_HEADER_SANDGEM_TOWN_POKECENTER_1F,0,8,12,FACE_UP);sDevRoomHaveReturn=1;}
}
const Location *Vitanum_DevRoomContinue(void *ptr){
 extern const Location *Vitanum_ZeroDemoContinue(void *field);
 const Location *zeroDemo=Vitanum_ZeroDemoContinue(ptr);
 if(zeroDemo)return zeroDemo;
 FieldSystem *f=ptr;if(!f||sDevRoomBootChecked)return NULL;sDevRoomBootChecked=1;
 FILE *flag=fopen("dev-room-next-load.enabled","rb");int enabled=flag!=NULL;if(flag)fclose(flag);
 if(!enabled&&f->location->mapHeaderID!=DEV_ROOM_MAP)return NULL;
 if(f->location->mapHeaderID!=DEV_ROOM_MAP)devRoomRememberReturn(f->location);else devRoomReadReturn();
 Location_Set(&sDevRoomSpawn,DEV_ROOM_MAP,WARP_ID_NONE,15,14,FACE_UP);
 /* Consume only our own one-shot request after its return point is recorded. */
 if(enabled)remove("dev-room-next-load.enabled");return &sDevRoomSpawn;
}
void Vitanum_DevRoomMapData(void *ptr){
 extern void Vitanum_CustomMapData(void *field);Vitanum_CustomMapData(ptr);
 FieldSystem *f=ptr;
 sDevRoomMapActive = devRoomMap(f) ? 1 : 0;
 if(!sDevRoomMapActive)return;
 MapHeaderData *d=f->mapHeaderData;
 const unsigned gfx[6]={OBJ_EVENT_GFX_POKEMON_BREEDER_F,OBJ_EVENT_GFX_CLOWN,OBJ_EVENT_GFX_GENTLEMAN,OBJ_EVENT_GFX_WALL_BLOCKING_ROTOMS_ROOM,OBJ_EVENT_GFX_SCIENTIST_M,OBJ_EVENT_GFX_DIALGA};
 const int xs[6]={7,13,19,1,15,25},zs[6]={8,7,8,14,18,14};
 memset(sDevRoomObjects,0,sizeof(sDevRoomObjects));
 unsigned nObj=0;
 for(unsigned i=0;i<6;++i){ObjectEvent *o=&sDevRoomObjects[nObj++];o->localID=100+i;o->graphicsID=gfx[i];o->movementType=MOVEMENT_TYPE_LOOK_SOUTH;o->script=DEV_ROOM_SCRIPT+i;o->dir=i==3?FACE_RIGHT:FACE_DOWN;o->x=xs[i];o->z=zs[i];}
 /* Music Player PC right in front of spawn (15, 12) — always available in Dev & Tester VPK */
 {
  ObjectEvent *pc=&sDevRoomObjects[nObj++];
  pc->localID=106;pc->graphicsID=OBJ_EVENT_GFX_AARON;pc->movementType=MOVEMENT_TYPE_NONE;pc->script=DEV_ROOM_SCRIPT+6;pc->dir=FACE_DOWN;pc->x=15;pc->z=12;
 }
 /* Custom NPC Sprite Gallery — ONLY spawned when Custom Content is enabled */
 if(Vitanum_CustomContentEnabled()){
  for(unsigned i=0;i<DEV_ROOM_CUSTOM_NPC_COUNT;++i){
   ObjectEvent *o=&sDevRoomObjects[nObj++];
   o->localID=107+i;
   o->graphicsID=sDevRoomCustomNpcs[i].gfxId;
   o->movementType=MOVEMENT_TYPE_NONE;
   o->script=DEV_ROOM_SCRIPT+7+i;
   o->dir=sDevRoomCustomNpcs[i].dir;
   o->x=sDevRoomCustomNpcs[i].x;
   o->z=sDevRoomCustomNpcs[i].z;
  }
 }
 d->objectEvents=sDevRoomObjects;d->numObjectEvents=nObj;d->localObjectEvents=sDevRoomObjects;d->numLocalObjectEvents=nObj;d->numWarpEvents=d->numCoordEvents=d->numBgEvents=0;d->warpEvents=NULL;d->coordEvents=NULL;d->bgEvents=NULL;memset(d->initScripts,0,sizeof(d->initScripts));d->objectViewX=d->objectViewZ=-1;d->objectViewRadius=-1;
 memset(&d->wildEncounters,0,sizeof(d->wildEncounters));d->wildEncounters.grassEncounters.encounterRate=35;
 for(unsigned i=0;i<MAX_GRASS_ENCOUNTERS;++i){d->wildEncounters.grassEncounters.encounters[i].species=i&1?SPECIES_STARLY:SPECIES_RATTATA;d->wildEncounters.grassEncounters.encounters[i].level=5;}
}
int Vitanum_DevRoomBehavior(const void *ptr,int x,int z,int original){const FieldSystem *f=ptr;return devRoomMap(f)&&devRoomGrass(x,z)?2:original;}
void *Vitanum_DevRoomEncounterData(void *ptr,void *original){
 FieldSystem *f=ptr;if(!devRoomMap(f))return original;WildEncounters *src=original;sDevRoomEncounters=*src;
 /* One unbiased species choice fills every possible replacement slot, so time,
  * swarm/radar slots and type-matching abilities cannot skew the requested 50:50. */
 unsigned species=(LCRNG_Next()&1)?SPECIES_STARLY:SPECIES_RATTATA;
 for(unsigned i=0;i<MAX_GRASS_ENCOUNTERS;++i)sDevRoomEncounters.grassEncounters.encounters[i].species=species;
 for(unsigned i=0;i<MAX_SWARM_ENCOUNTERS;++i)sDevRoomEncounters.swarmEncounters[i]=species;
 for(unsigned i=0;i<MAX_TIMED_ENCOUNTERS;++i)sDevRoomEncounters.dayEncounters[i]=sDevRoomEncounters.nightEncounters[i]=species;
 for(unsigned i=0;i<MAX_RADAR_ENCOUNTERS;++i)sDevRoomEncounters.radarEncounters[i]=species;
 for(unsigned i=0;i<MAX_DUAL_SLOT_ENCOUNTERS;++i){sDevRoomEncounters.dualSlotRubyEncounters[i]=species;sDevRoomEncounters.dualSlotSapphireEncounters[i]=species;sDevRoomEncounters.dualSlotEmeraldEncouters[i]=species;sDevRoomEncounters.dualSlotFireredEncounters[i]=species;sDevRoomEncounters.dualSlotLeafgreenEncounters[i]=species;}
 return &sDevRoomEncounters;
}
void Vitanum_DevRoomMapExit(void *ptr){
 FieldSystem *f=ptr;
 /* FieldMap exits on every battle/subscreen return without re-running MapHeaderData_Load.
  * Keep Dev Room sprite overrides active while still on DEV_ROOM_MAP; Vitanum_DevRoomMapData
  * clears sDevRoomMapActive whenever loading any other map. */
 if(!devRoomMap(f))sDevRoomMapActive=0;
 drClose();
 if(sDevUI.jukePlayingActive){
  sDevUI.jukePlayingActive=0;
  sDevUI.jukePlayingIdx=-1;
  Vitanum_CustomBGM_Stop(0);
 }
 if(sDevRoomGrassOwner&&f&&f->fieldEffMan==sDevRoomGrassOwner){for(unsigned i=0;i<16;++i){if(sDevRoomGrass[i])Billboard_Delete(sDevRoomGrass[i]);sDevRoomGrass[i]=NULL;}sDevRoomGrassOwner=NULL;devCrackFree();}
}
static void devRoomTeleportTick(FieldSystem *f);
static void DevTestLaunchPending(FieldSystem *f);
void Vitanum_DevRoomFieldTick(void *ptr){
 FieldSystem *f=ptr;extern void Vitanum_ZeroDemoFieldTick(void *field);extern void Vitanum_EmeraldRealmFieldTick(void *field);Vitanum_ZeroDemoFieldTick(f);Vitanum_EmeraldRealmFieldTick(f);DevTestLaunchPending(f);devRoomTeleportTick(f);Vitanum_DevMenuFieldTick(f);if(!devRoomMap(f)||!f->runningFieldMap||!f->fieldEffMan||sDevRoomGrassOwner==f->fieldEffMan)return;
 if(!FieldEffectManager_HasRenderer(f->fieldEffMan,19))FieldEffectManager_InitRenderer(f->fieldEffMan,19);
 devCrackInit();sDevRoomGrassOwner=f->fieldEffMan;
 for(unsigned i=0;i<16;++i){VecFx32 pos={(6+(int)i%4)*16*FX32_ONE+8*FX32_ONE,0,(11+(int)i/4)*16*FX32_ONE+18*FX32_ONE};sDevRoomGrass[i]=ov5_021DF84C(f->fieldEffMan,0,&pos);if(sDevRoomGrass[i])Billboard_SetFrameNum(sDevRoomGrass[i],12*FX32_ONE);}
}
static void devRoomSupplySeals(FieldSystem *f){SealCounts *seals=SealCase_GetSealsObtained(SaveData_GetSealCase(f->saveData));for(unsigned i=0;i<sizeof(seals->count);++i)if(SealCase_GetSealCount(seals,i)<8)SealCase_SetSealQuantity(seals,i,8);}
typedef struct {unsigned action,state;void *app;int battleResult;} DevRoomTask;
static BOOL devRoomTask(FieldTask *task){
 DevRoomTask *d=FieldTask_GetEnv(task);FieldSystem *f=FieldTask_GetFieldSystem(task);
 switch(d->state){
 case 0:
  if(d->action==5){d->state=6;Sound_PlayPokemonCry(SPECIES_DIALGA,0);return FALSE;}
  if(d->action==4){devRoomReadReturn();d->state=5;FieldTask_StartMapChangeFull(task,sDevRoomReturn.mapHeaderID,WARP_ID_NONE,sDevRoomReturn.x,sDevRoomReturn.z,sDevRoomReturn.faceDirection);return FALSE;}
  if(d->action==2){devRoomSupplySeals(f);Vitanum_SetBattleSubmenuScreen(TRUE);d->state=4;sub_020980DC(task,f->saveData);return FALSE;}
  if(d->action==3){d->state=4;if(!Vitanum_DevMiningBegin(task))d->state=5;return FALSE;}
  d->state=1;FieldTransition_FadeOutAndFinishMap(task);return FALSE;
 case 1:
  Vitanum_SetBattleSubmenuScreen(TRUE);
  if(d->action==0){Bag_TryAddItem(SaveData_GetBag(f->saveData),ITEM_CHERI_BERRY,20,HEAP_ID_FIELD2);d->app=PoffinBerrySelectionContext_Create(f,FALSE,HEAP_ID_FIELD2);}
  else d->app=sub_0203E608(f,HEAP_ID_FIELD2);
  d->state=2;return FALSE;
 case 2:
  if(FieldSystem_HasChildProcess(f))return FALSE;
  if(d->action==1&&d->app){UnkStruct_0203E608 *scratch=d->app;for(unsigned i=0;i<3;++i)if(scratch->unk_08[i]&&scratch->unk_0E[i])Bag_TryAddItem(SaveData_GetBag(f->saveData),scratch->unk_08[i],scratch->unk_0E[i],HEAP_ID_FIELD2);}
  if(d->app)Heap_Free(d->app);d->app=NULL;Vitanum_SetBattleSubmenuScreen(FALSE);d->state=5;FieldTransition_StartMapAndFadeIn(task);return FALSE;
 case 4:if(Vitanum_DevMiningActive())return FALSE;Vitanum_SetBattleSubmenuScreen(FALSE);d->state=5;break;
 case 6:if(Sound_IsPokemonCryPlaying())return FALSE;d->state=5;Encounter_NewVsSpeciesAtLevel(task,SPECIES_DIALGA,70,&d->battleResult,TRUE);return FALSE;
 case 5:Heap_Free(d);return TRUE;
 }return FALSE;
}
int Vitanum_DevRoomScript(void *ptr,unsigned script,void *object){
 extern int Vitanum_CustomScript(void *field,unsigned script,void *object);
 if(Vitanum_CustomScript(ptr,script,object))return 1;
 FieldSystem *f=ptr;(void)object;if(!devRoomMap(f)||script<DEV_ROOM_SCRIPT||script>=DEV_ROOM_SCRIPT+DEV_ROOM_MAX_OBJECTS)return 0;
 if(FieldSystem_IsRunningTask(f))return 1;
 if(script==DEV_ROOM_SCRIPT+6){
  Sound_PlayEffect(SE_CONFIRM_sseq);
  drOpenJukebox();
  DevRoomUITaskEnv *e=Heap_Alloc(HEAP_ID_FIELD2,sizeof(*e));
  if(e){memset(e,0,sizeof(*e));e->mode=2;e->waitRelease=1;FieldSystem_CreateTask(f,devRoomUITask,e);}
  return 1;
 }
 if(script>=DEV_ROOM_SCRIPT+7 && script<DEV_ROOM_SCRIPT+7+DEV_ROOM_CUSTOM_NPC_COUNT){
  unsigned idx=script-(DEV_ROOM_SCRIPT+7);
  Sound_PlayEffect(SE_CONFIRM_sseq);
  if(drOpenSpriteSheet(sDevRoomCustomNpcs[idx].id,sDevRoomCustomNpcs[idx].name)){
   DevRoomUITaskEnv *e=Heap_Alloc(HEAP_ID_FIELD2,sizeof(*e));
   if(e){memset(e,0,sizeof(*e));e->mode=1;e->waitRelease=1;FieldSystem_CreateTask(f,devRoomUITask,e);}
  }
  return 1;
 }
 DevRoomTask *d=Heap_Alloc(HEAP_ID_FIELD2,sizeof(*d));memset(d,0,sizeof(*d));d->action=script-DEV_ROOM_SCRIPT;FieldSystem_CreateTask(f,devRoomTask,d);return 1;
}

int Vitanum_AutoTestDevRoom(FieldSystem *field, int action)
{
    if (!Vitanum_AutoTestEnabled() || action < 0 || action > 3 || FieldSystem_IsRunningTask(field)) return FALSE;
    DevRoomTask *fixture = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*fixture));
    if (!fixture) return FALSE;
    *fixture = (DevRoomTask){.action = action};
    FieldSystem_CreateTask(field, devRoomTask, fixture);
    return TRUE;
}

int Vitanum_DevRoomActive(const void *ptr){return devRoomMap(ptr);}
static int sDevRoomTeleportPending;
int Vitanum_RequestDevRoomTeleport(void){sDevRoomTeleportPending=1;return 1;}
typedef struct {int state;} DevRoomWarp;
static BOOL devRoomWarpTask(FieldTask *task){DevRoomWarp *w=FieldTask_GetEnv(task);FieldSystem *f=FieldTask_GetFieldSystem(task);if(!w->state){w->state=1;devRoomRememberReturn(f->location);FieldTask_StartMapChangeFull(task,DEV_ROOM_MAP,WARP_ID_NONE,15,14,FACE_UP);return FALSE;}Heap_Free(w);return TRUE;}
static void devRoomTeleportTick(FieldSystem *f){if(!sDevRoomTeleportPending||Vitanum_DevToolsActive()||!f||!f->runningFieldMap||!f->unk_04||FieldSystem_IsRunningTask(f))return;sDevRoomTeleportPending=0;if(devRoomMap(f))return;DevRoomWarp *w=Heap_Alloc(HEAP_ID_FIELD2,sizeof(*w));if(!w)return;memset(w,0,sizeof(*w));FieldSystem_CreateTask(f,devRoomWarpTask,w);}


/* Permanent wall face assembled from the original mining crack tiles and
 * their real palette bank. Texture is prepared once per room, never per frame. */
static NNSGfdTexKey sDevCrackTex;
static NNSGfdPlttKey sDevCrackPal;
static void devCrackFree(void){if(sDevCrackTex)NNS_GfdFreeTexVram(sDevCrackTex);if(sDevCrackPal)NNS_GfdFreePlttVram(sDevCrackPal);sDevCrackTex=sDevCrackPal=0;}
static void devCrackInit(void){
 if(sDevCrackTex)return;NNSG2dCharacterData *chr=NULL;NNSG2dPaletteData *pal=NULL;
 void *cb=Graphics_GetCharData(NARC_INDEX_DATA__UG_FOSSIL,0,FALSE,&chr,HEAP_ID_FIELD1);
 void *pb=Graphics_GetPlttData(NARC_INDEX_DATA__UG_FOSSIL,1,&pal,HEAP_ID_FIELD1);
 if(!cb||!pb||!chr||!pal){if(cb)Heap_Free(cb);if(pb)Heap_Free(pb);return;}
 u8 pixels[512]={0};const u8 *src=chr->pRawData;const unsigned tiles[4]={11,65,119,173};
 for(unsigned y=0;y<32;++y)for(unsigned x=0;x<24;++x){unsigned off=(tiles[y/8]-x/8)*32+(y&7)*4+(x&7)/2;unsigned nib=(src[off]>>((x&1)*4))&15;pixels[y*16+x/2]|=nib<<((x&1)*4);}
 sDevCrackTex=NNS_GfdAllocTexVram(sizeof(pixels),FALSE,0);sDevCrackPal=NNS_GfdAllocPlttVram(32,FALSE,0);
 if(sDevCrackTex&&sDevCrackPal){GX_BeginLoadTex();GX_LoadTex(pixels,NNS_GfdGetTexKeyAddr(sDevCrackTex),sizeof(pixels));GX_EndLoadTex();GX_BeginLoadTexPltt();GX_LoadTexPltt((const u8 *)pal->pRawData+64,NNS_GfdGetPlttKeyAddr(sDevCrackPal),32);GX_EndLoadTexPltt();}else devCrackFree();
 Heap_Free(cb);Heap_Free(pb);
}
void Vitanum_DevRoomDraw(void *ptr){
 FieldSystem *f=ptr;if(!devRoomMap(f)||!sDevCrackTex||!sDevCrackPal)return;
 G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);G3_PushMtx();
 G3_Translate(24*FX32_ONE,0,234*FX32_ONE);G3_Scale(8*FX32_ONE,32*FX32_ONE,FX32_ONE);
 G3_MaterialColorDiffAmb(GX_RGB(31,31,31),GX_RGB(31,31,31),TRUE);G3_MaterialColorSpecEmi(0,0,FALSE);
 G3_TexImageParam(GX_TEXFMT_PLTT16,GX_TEXGEN_TEXCOORD,GX_TEXSIZE_S32,GX_TEXSIZE_T32,GX_TEXREPEAT_NONE,GX_TEXFLIP_NONE,GX_TEXPLTTCOLOR0_TRNS,NNS_GfdGetTexKeyAddr(sDevCrackTex));
 G3_TexPlttBase(NNS_GfdGetPlttKeyAddr(sDevCrackPal),GX_TEXFMT_PLTT16);G3_PolygonAttr(GX_LIGHTMASK_NONE,GX_POLYGONMODE_MODULATE,GX_CULL_NONE,61,31,0);G3_Color(GX_RGB(31,31,31));
 G3_Begin(GX_BEGIN_QUADS);
 G3_TexCoord(0,0);G3_Vtx(-FX32_ONE,FX32_ONE,0);
 G3_TexCoord(32*FX32_ONE,0);G3_Vtx(FX32_ONE,FX32_ONE,0);
 G3_TexCoord(32*FX32_ONE,32*FX32_ONE);G3_Vtx(FX32_ONE,0,0);
 G3_TexCoord(0,32*FX32_ONE);G3_Vtx(-FX32_ONE,0,0);
 G3_End();G3_PopMtx(1);
}

#include "dev_test_run_field.inc"
