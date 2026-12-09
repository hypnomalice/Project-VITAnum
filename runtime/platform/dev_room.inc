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
static Location sDevRoomReturn,sDevRoomSpawn;
static int sDevRoomBootChecked,sDevRoomHaveReturn;
static Billboard *sDevRoomGrass[16];
static FieldEffectManager *sDevRoomGrassOwner;
static ObjectEvent sDevRoomObjects[6];
static WildEncounters sDevRoomEncounters;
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
 FieldSystem *f=ptr;if(!f||sDevRoomBootChecked)return NULL;sDevRoomBootChecked=1;
 FILE *flag=fopen("dev-room-next-load.enabled","rb");int enabled=flag!=NULL;if(flag)fclose(flag);
 if(!enabled&&f->location->mapHeaderID!=DEV_ROOM_MAP)return NULL;
 if(f->location->mapHeaderID!=DEV_ROOM_MAP)devRoomRememberReturn(f->location);else devRoomReadReturn();
 Location_Set(&sDevRoomSpawn,DEV_ROOM_MAP,WARP_ID_NONE,15,14,FACE_UP);
 /* Consume only our own one-shot request after its return point is recorded. */
 if(enabled)remove("dev-room-next-load.enabled");return &sDevRoomSpawn;
}
void Vitanum_DevRoomMapData(void *ptr){
 FieldSystem *f=ptr;if(!devRoomMap(f))return;MapHeaderData *d=f->mapHeaderData;
 const unsigned gfx[6]={OBJ_EVENT_GFX_POKEMON_BREEDER_F,OBJ_EVENT_GFX_CLOWN,OBJ_EVENT_GFX_GENTLEMAN,OBJ_EVENT_GFX_WALL_BLOCKING_ROTOMS_ROOM,OBJ_EVENT_GFX_SCIENTIST_M,OBJ_EVENT_GFX_DIALGA};
 const int xs[6]={7,13,19,1,15,25},zs[6]={8,7,8,14,18,14};
 memset(sDevRoomObjects,0,sizeof(sDevRoomObjects));
 for(unsigned i=0;i<6;++i){ObjectEvent *o=&sDevRoomObjects[i];o->localID=100+i;o->graphicsID=gfx[i];o->movementType=MOVEMENT_TYPE_LOOK_SOUTH;o->script=DEV_ROOM_SCRIPT+i;o->dir=i==3?FACE_RIGHT:FACE_DOWN;o->x=xs[i];o->z=zs[i];}
 d->objectEvents=sDevRoomObjects;d->numObjectEvents=6;d->localObjectEvents=sDevRoomObjects;d->numLocalObjectEvents=6;d->numWarpEvents=d->numCoordEvents=d->numBgEvents=0;d->warpEvents=NULL;d->coordEvents=NULL;d->bgEvents=NULL;memset(d->initScripts,0,sizeof(d->initScripts));d->objectViewX=d->objectViewZ=-1;d->objectViewRadius=-1;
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
void Vitanum_DevRoomMapExit(void *ptr){FieldSystem *f=ptr;if(sDevRoomGrassOwner&&f&&f->fieldEffMan==sDevRoomGrassOwner){for(unsigned i=0;i<16;++i){if(sDevRoomGrass[i])Billboard_Delete(sDevRoomGrass[i]);sDevRoomGrass[i]=NULL;}sDevRoomGrassOwner=NULL;devCrackFree();}}
static void devRoomTeleportTick(FieldSystem *f);
void Vitanum_DevRoomFieldTick(void *ptr){
 FieldSystem *f=ptr;devRoomTeleportTick(f);if(!devRoomMap(f)||!f->runningFieldMap||!f->fieldEffMan||sDevRoomGrassOwner==f->fieldEffMan)return;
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
 FieldSystem *f=ptr;(void)object;if(!devRoomMap(f)||script<DEV_ROOM_SCRIPT||script>=DEV_ROOM_SCRIPT+6)return 0;
 if(FieldSystem_IsRunningTask(f))return 1;DevRoomTask *d=Heap_Alloc(HEAP_ID_FIELD2,sizeof(*d));memset(d,0,sizeof(*d));d->action=script-DEV_ROOM_SCRIPT;FieldSystem_CreateTask(f,devRoomTask,d);return 1;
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
