from pathlib import Path
import re,tempfile,subprocess,json
R=Path(__file__).resolve().parents[1];report=R/'local-data/test-results';src=(R/'runtime/platform/dev_room.inc').read_text()
report.mkdir(parents=True,exist_ok=True)
def fun(name):
 m=re.search(r'(?m)^(?:static )?[^\n;]+\b'+re.escape(name)+r'\([^;]*?\)\s*\{',src);assert m,name
 end=src.index('{',m.start())+1;depth=1
 while depth:depth+=(src[end]=='{')-(src[end]=='}');end+=1
 return src[m.start():end]+'\n'
wild=(R/'engine/include/overlay006/wild_encounters.h').read_text();wild=wild[wild.index('typedef struct GrassEncounter'):wild.index('#include "field_battle_data_transfer.h"')]
code=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "constants/wild_encounters.h"
typedef int BOOL;typedef int8_t s8;typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define TRUE 1
#define FALSE 0
#define DEV_ROOM_MAP 324
#define DEV_ROOM_SCRIPT 0xf100u
#define MAP_HEADER_COUNT 600
#define MAP_HEADER_SANDGEM_TOWN_POKECENTER_1F 42
#define WARP_ID_NONE -1
#define FACE_UP 0
#define FACE_DOWN 1
#define FACE_RIGHT 3
#define MOVEMENT_TYPE_LOOK_SOUTH 15
#define HEAP_ID_FIELD2 11
#define ITEM_CHERI_BERRY 149
#define SPECIES_RATTATA 19
#define SPECIES_STARLY 396
#define SPECIES_DIALGA 483
enum {OBJ_EVENT_GFX_POKEMON_BREEDER_F=13,OBJ_EVENT_GFX_CLOWN=44,OBJ_EVENT_GFX_GENTLEMAN=37,OBJ_EVENT_GFX_WALL_BLOCKING_ROTOMS_ROOM=263,OBJ_EVENT_GFX_SCIENTIST_M=30,OBJ_EVENT_GFX_DIALGA=155};
'''+wild+r'''
typedef struct {int mapHeaderID,warpId,x,z,faceDirection;} Location;
typedef struct {unsigned localID,graphicsID,movementType,script;int dir,x,z;} ObjectEvent;
typedef struct {const ObjectEvent *objectEvents;ObjectEvent *localObjectEvents;unsigned numObjectEvents,numLocalObjectEvents,numWarpEvents,numCoordEvents,numBgEvents;void *warpEvents,*coordEvents,*bgEvents;int initScripts[64],objectViewX,objectViewZ,objectViewRadius;WildEncounters wildEncounters;} MapHeaderData;
typedef struct {Location *location;MapHeaderData *mapHeaderData;void *saveData;int runningFieldMap,unk_04;} FieldSystem;
static Location sDevRoomReturn,sDevRoomSpawn;static int sDevRoomBootChecked,sDevRoomHaveReturn;
static ObjectEvent sDevRoomObjects[6];static WildEncounters sDevRoomEncounters;static unsigned rng;
static unsigned LCRNG_Next(void){return rng++;}
static void Location_Set(Location *l,int h,int w,int x,int z,int f){*l=(Location){h,w,x,z,f};}
'''+fun('devRoomMap')+fun('devRoomGrass')+fun('devRoomRememberReturn')+fun('devRoomReadReturn')+fun('Vitanum_DevRoomContinue')+fun('Vitanum_DevRoomMapData')+fun('Vitanum_DevRoomBehavior')+fun('Vitanum_DevRoomEncounterData')+r'''
typedef struct {void *saveData;u8 unk_04;u8 pad[3];u16 unk_08[3],unk_0E[3],unk_14;} UnkStruct_0203E608;
typedef struct {unsigned action,state;void *app;int battleResult;} DevRoomTask;
typedef struct {FieldSystem *field;DevRoomTask *env;} FieldTask;
static int child,modal,cry,crySpecies,legend,legendSpecies,legendLevel,fadesOut,fadesIn,poffin,scratch,seal,mining,allocs,items;
static Location warped;
static void *Heap_Alloc(int h,size_t n){(void)h;++allocs;return calloc(1,n);}
static void Heap_Free(void *p){if(p){--allocs;free(p);}}
static void *FieldTask_GetEnv(FieldTask *t){return t->env;}
static FieldSystem *FieldTask_GetFieldSystem(FieldTask *t){return t->field;}
static void FieldTask_StartMapChangeFull(FieldTask*t,int h,int w,int x,int z,int d){(void)t;warped=(Location){h,w,x,z,d};}
static void Vitanum_SetBattleSubmenuScreen(int a){modal=a;}
static void sub_020980DC(FieldTask*t,void*s){(void)t;(void)s;++seal;}
static int Vitanum_DevMiningBegin(FieldTask*t){(void)t;++mining;return 1;}
static int Vitanum_DevMiningActive(void){return child;}
static void FieldTransition_FadeOutAndFinishMap(FieldTask*t){(void)t;++fadesOut;}
static void FieldTransition_StartMapAndFadeIn(FieldTask*t){(void)t;++fadesIn;}
static void *SaveData_GetBag(void*s){return s;}
static int Bag_TryAddItem(void*b,unsigned i,unsigned q,unsigned h){(void)b;(void)h;assert(i&&q);items+=q;return 1;}
static void *PoffinBerrySelectionContext_Create(FieldSystem*f,int group,int heap){(void)f;assert(!group);++poffin;return Heap_Alloc(heap,80);}
static void *sub_0203E608(FieldSystem*f,int h){(void)f;++scratch;UnkStruct_0203E608 *s=Heap_Alloc(h,sizeof(*s));s->unk_08[0]=1;s->unk_0E[0]=2;return s;}
static int FieldSystem_HasChildProcess(FieldSystem*f){(void)f;return child;}
static void Sound_PlayPokemonCry(unsigned species,unsigned form){assert(!form);cry=1;crySpecies=species;}
static int Sound_IsPokemonCryPlaying(void){return cry;}
static void Encounter_NewVsSpeciesAtLevel(FieldTask*t,unsigned species,unsigned level,int*result,int isLegendary){assert(result==&t->env->battleResult);legendSpecies=species;legendLevel=level;legend=isLegendary;*result=1;}
typedef struct {u8 count[80];} SealCounts;
static SealCounts sealCounts;
static void*SaveData_GetSealCase(void*s){return s;}
static SealCounts*SealCase_GetSealsObtained(void*s){assert(s);return &sealCounts;}
static unsigned SealCase_GetSealCount(const SealCounts*s,int i){return s->count[i];}
static void SealCase_SetSealQuantity(SealCounts*s,int i,int q){s->count[i]=q;}
'''+fun('devRoomSupplySeals')+fun('devRoomTask')+r'''
static int sDevRoomTeleportPending,devActive,busy;static BOOL (*warpCallback)(FieldTask*);static FieldTask warpTask;
typedef struct {int state;} DevRoomWarp;
static int Vitanum_DevToolsActive(void){return devActive;}
static int FieldSystem_IsRunningTask(FieldSystem*f){(void)f;return busy;}
static void FieldSystem_CreateTask(FieldSystem*f,BOOL(*cb)(FieldTask*),void*env){assert(!warpCallback);warpCallback=cb;warpTask=(FieldTask){f,env};}
'''+fun('Vitanum_RequestDevRoomTeleport')+fun('devRoomWarpTask')+fun('devRoomTeleportTick')+r'''
int main(void){Location location={12,-1,100,200,FACE_UP};MapHeaderData md;memset(&md,0x5a,sizeof(md));FieldSystem f={&location,&md,(void*)123,1,1};MapHeaderData before=md;
Vitanum_DevRoomMapData(&f);assert(!memcmp(&md,&before,sizeof(md)));assert(!Vitanum_DevRoomContinue(&f));
sDevRoomBootChecked=0;FILE*flag=fopen("dev-room-next-load.enabled","wb");assert(flag);fclose(flag);const Location*spawn=Vitanum_DevRoomContinue(&f);assert(spawn&&spawn->mapHeaderID==DEV_ROOM_MAP&&spawn->x==15&&spawn->z==14);assert(!fopen("dev-room-next-load.enabled","rb"));assert(sDevRoomReturn.mapHeaderID==12&&sDevRoomReturn.x==100&&sDevRoomReturn.z==200);assert(!Vitanum_DevRoomContinue(&f));
location=*spawn;Vitanum_DevRoomMapData(&f);assert(md.numObjectEvents==6&&md.numLocalObjectEvents==6&&!md.numWarpEvents&&!md.numCoordEvents);assert(md.objectEvents[5].graphicsID==OBJ_EVENT_GFX_DIALGA);
for(unsigned i=0;i<6;++i){assert(md.objectEvents[i].script==DEV_ROOM_SCRIPT+i);assert(md.objectEvents[i].x<31&&md.objectEvents[i].z<20);}for(unsigned i=0;i<64;++i)assert(!md.initScripts[i]);
for(int z=0;z<24;++z)for(int x=0;x<32;++x)assert(Vitanum_DevRoomBehavior(&f,x,z,9)==(x>=6&&x<=9&&z>=11&&z<=14?2:9));
unsigned a=0,b=0;for(unsigned n=0;n<100;++n){WildEncounters*d=Vitanum_DevRoomEncounterData(&f,&md.wildEncounters);unsigned species=d->grassEncounters.encounters[0].species;if(species==SPECIES_RATTATA)++a;else{assert(species==SPECIES_STARLY);++b;}for(unsigned i=0;i<MAX_GRASS_ENCOUNTERS;++i)assert(d->grassEncounters.encounters[i].species==(int)species&&d->grassEncounters.encounters[i].level==5);for(unsigned i=0;i<MAX_TIMED_ENCOUNTERS;++i)assert(d->dayEncounters[i]==(int)species&&d->nightEncounters[i]==(int)species);for(unsigned i=0;i<MAX_RADAR_ENCOUNTERS;++i)assert(d->radarEncounters[i]==(int)species);}assert(a==50&&b==50);
int originalMap=location.mapHeaderID;location.mapHeaderID=12;unsigned oldRng=rng;assert(Vitanum_DevRoomEncounterData(&f,&md.wildEncounters)==&md.wildEncounters&&rng==oldRng);location.mapHeaderID=originalMap;
sealCounts.count[0]=50;for(unsigned action=0;action<6;++action){DevRoomTask*d=Heap_Alloc(11,sizeof(*d));d->action=action;FieldTask t={&f,d};child=0;assert(!devRoomTask(&t));
if(action<2){assert(!devRoomTask(&t)&&modal);child=1;assert(!devRoomTask(&t));child=0;assert(!devRoomTask(&t)&&!modal);assert(devRoomTask(&t));}
else if(action==2||action==3){child=1;assert(!devRoomTask(&t));child=0;assert(!devRoomTask(&t));assert(devRoomTask(&t));}
else if(action==4){assert(warped.mapHeaderID==12&&warped.x==100&&warped.z==200);assert(devRoomTask(&t));}
else{assert(crySpecies==SPECIES_DIALGA&&!legend);assert(!devRoomTask(&t)&&!legend);cry=0;assert(!devRoomTask(&t)&&legend&&legendSpecies==SPECIES_DIALGA&&legendLevel==70);assert(devRoomTask(&t));}}
assert(sealCounts.count[0]==50&&sealCounts.count[79]==8);assert(!allocs&&poffin==1&&scratch==1&&seal==1&&mining==1&&fadesOut==2&&fadesIn==2&&items==22);
location=(Location){12,-1,100,200,FACE_UP};assert(Vitanum_RequestDevRoomTeleport());devActive=1;devRoomTeleportTick(&f);assert(!warpCallback&&sDevRoomTeleportPending);devActive=0;busy=1;devRoomTeleportTick(&f);assert(!warpCallback);busy=0;devRoomTeleportTick(&f);assert(warpCallback&&!sDevRoomTeleportPending);assert(!warpCallback(&warpTask)&&warped.mapHeaderID==DEV_ROOM_MAP&&warped.x==15&&warped.z==14);assert(sDevRoomReturn.x==100&&sDevRoomReturn.z==200);assert(warpCallback(&warpTask)&&!allocs);warpCallback=NULL;location=*spawn;
sDevRoomBootChecked=sDevRoomHaveReturn=0;spawn=Vitanum_DevRoomContinue(&f);assert(spawn&&sDevRoomReturn.x==100&&sDevRoomReturn.z==200);
remove("dev-room-return.bin");puts("Native dev-room functions pass: one-shot continue/return metadata, normal-map isolation, original six actor actions, grass-only footprint, uniform species table including replacement slots, application lifetime/fades, native legendary flag and field cry, repeatable minigame routing, and zero leaked host allocations.");return 0;}
'''
with tempfile.TemporaryDirectory(prefix='vitanum-dev-room-') as td:
 p=Path(td);(p/'check.c').write_text(code);subprocess.run(['cc','-std=gnu11','-O1','-Wall','-Wextra','-Wno-misleading-indentation','-Werror','-fsanitize=address,undefined','-I'+str(R/'engine/include'),str(p/'check.c'),'-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],cwd=p,check=True)
assert 'save.bin' not in src
assert 'Encounter_NewVsSpeciesAtLevel(task,SPECIES_DIALGA,70,&d->battleResult,TRUE)' in src
(report/'dev-room-tests.json').write_text(json.dumps({'actual_room_functions':True,'one_shot_spawn_and_return':True,'normal_maps_unchanged':True,'six_native_actor_actions':True,'native_legendary_task_and_cry':True,'encounter_replacement_slots':True,'app_lifetimes':True,'asan_ubsan':True,'queued_teleport_and_safe_return':True,'hardware_playtest_pending':True},indent=2)+'\n')
