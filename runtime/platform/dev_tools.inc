/* In-game developer overlay. Game RAM only: never invokes a save operation. */
#include "dev_tools.h"
#include "dev_tools_state.h"
#include <malloc.h>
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
#include "field_bgm.h"
#include "field_map_change.h"
#include "field_transition.h"
#include "persisted_map_features.h"
#include "persisted_map_features_init.h"
#include "savedata_misc.h"
#include "poketch_overlay.h"
#include "wide_menu.h"
#include "field/field_system.h"
#include "field_task.h"
#include "clear_game.h"
#include "encounter.h"
#include "evolution.h"
#include "player_avatar.h"
#include "sound.h"
#include "sound_playback.h"
#include "system_flags.h"
#include "vars_flags.h"
#include "generated/evolution_methods.h"
#include "generated/map_headers.h"
#include "generated/moves.h"
#include "generated/pokemon_data_params.h"
#include "generated/trainers.h"
#include "overlay005/enable_poketch_task.h"

static VitanumDevState sDev;
static SaveData *sDevSave;
static FieldSystem *sDevField;
static uint32_t *sDevPixels;
static unsigned sDevPainted;
static char sDevMessage[88]="Changes stay in game RAM until you save.";

int Vitanum_DevToolsActive(void) { return sDev.active!=0; }
int Vitanum_DevToolsInfiniteHP(void) { return sDev.hp!=0; }
int Vitanum_DevToolsInfinitePP(void) { return sDev.pp!=0; }
int Vitanum_DevToolsCatchRate(void) { return sDev.catchRate!=0; }
int Vitanum_DevToolsOneHitKO(void) { return sDev.ohko!=0; }
int Vitanum_DevToolsNoEncounters(void) { return sDev.noEncounters!=0; }
int Vitanum_DevToolsWalkThroughWalls(void) { return sDev.walkWalls!=0; }
void Vitanum_DevToolsBindSave(void *save) { sDevSave=save; }

static void DevText(const char *text,int x,int y,uint32_t color);
#include "dev_test_run.inc"

/* Pending field actions executed on the next idle overworld frame after closing Dev Menu. */
enum {
    DEV_PEND_NONE=0, DEV_PEND_WARP, DEV_PEND_EVOLVE, DEV_PEND_CYNTHIA, DEV_PEND_GIRATINA, DEV_PEND_HOF, DEV_PEND_EXT_1, DEV_PEND_EXT_2
};
static int sDevPendAction;
static int sDevPendMap, sDevPendX, sDevPendZ;
static int sDevPendBattleResult;

typedef struct {
    const char *label;
    int map, x, z;
} DevWarpEntry;

static const DevWarpEntry sDevWarps[DEV_WARP_COUNT] = {
    {"Dev Room (Test Hub)",        MAP_HEADER_UNKNOWN_324,                       15, 14},
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_dev_warps.inc"
#endif
    {"QA: Eterna Forest (Fog)",    MAP_HEADER_ETERNA_FOREST,                     28,  85},
    {"QA: Route 206 (Cycling Rd)", MAP_HEADER_ROUTE_206,                        305, 620},
    {"QA: Route 208",              MAP_HEADER_ROUTE_208,                        427, 722},
    {"QA: Route 216 (Heavy Snow)", MAP_HEADER_ROUTE_216,                        334, 401},
    {"QA: Route 217 (Blizzard)",   MAP_HEADER_ROUTE_217,                        305, 334},
    {"Twinleaf Town",              MAP_HEADER_TWINLEAF_TOWN,                    105, 877},
    {"Sandgem Town",               MAP_HEADER_SANDGEM_TOWN,                     167, 856},
    {"Jubilife City",              MAP_HEADER_JUBILIFE_CITY,                    129, 758},
    {"Oreburgh City",              MAP_HEADER_OREBURGH_CITY,                    259, 749},
    {"Floaroma Town",              MAP_HEADER_FLOAROMA_TOWN,                    162, 642},
    {"Eterna City",                MAP_HEADER_ETERNA_CITY,                      304, 568},
    {"Hearthome City",             MAP_HEADER_HEARTHOME_CITY,                   455, 726},
    {"Solaceon Town",              MAP_HEADER_SOLACEON_TOWN,                    553, 647},
    {"Veilstone City",             MAP_HEADER_VEILSTONE_CITY,                   679, 598},
    {"Pastoria City",              MAP_HEADER_PASTORIA_CITY,                    610, 810},
    {"Celestic Town",              MAP_HEADER_CELESTIC_TOWN,                    463, 522},
    {"Canalave City",              MAP_HEADER_CANALAVE_CITY,                     62, 754},
    {"Snowpoint City",             MAP_HEADER_SNOWPOINT_CITY,                   366, 199},
    {"Sunyshore City",             MAP_HEADER_SUNYSHORE_CITY,                   849, 763},
    {"Fight Area",                 MAP_HEADER_FIGHT_AREA,                       630, 422},
    {"Survival Area",              MAP_HEADER_SURVIVAL_AREA,                    652, 340},
    {"Resort Area",                MAP_HEADER_RESORT_AREA,                      824, 454},
    {"Gym 1: Oreburgh",            MAP_HEADER_OREBURGH_CITY_GYM,                  5,  23},
    {"Gym 2: Eterna",              MAP_HEADER_ETERNA_CITY_GYM,                   11,  26},
    {"Gym 3: Hearthome Dark",      MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_1,  8,   9},
    {"Gym 3: Hearthome Leader",    MAP_HEADER_HEARTHOME_CITY_GYM_LEADER_ROOM,     1,  16},
    {"Gym 4: Veilstone",           MAP_HEADER_VEILSTONE_CITY_GYM,                12,  29},
    {"Gym 5: Pastoria",            MAP_HEADER_PASTORIA_CITY_GYM,                 13,  41},
    {"Gym 6: Canalave",            MAP_HEADER_CANALAVE_CITY_GYM,                 14,  25},
    {"Gym 7: Snowpoint",           MAP_HEADER_SNOWPOINT_CITY_GYM,                11,  27},
    {"Gym 8: Sunyshore Gears",     MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_1,          8,   8},
    {"Lake Verity",                MAP_HEADER_LAKE_VERITY,                       46,  53},
    {"Lake Valor",                 MAP_HEADER_LAKE_VALOR,                        33,  34},
    {"Lake Acuity",                MAP_HEADER_LAKE_ACUITY,                       33,  34},
    {"Galactic HQ Hall",           MAP_HEADER_GALACTIC_HQ_HALL,                  28,   6},
    {"Mt. Coronet 2F",             MAP_HEADER_MT_CORONET_2F,                      3,  59},
    {"Spear Pillar",               MAP_HEADER_SPEAR_PILLAR,                      31,  52},
    {"Spear Pillar Distorted",     MAP_HEADER_SPEAR_PILLAR_DISTORTED,            31,  52},
    {"Distortion World 1F",        MAP_HEADER_DISTORTION_WORLD_1F,               55,  41},
    {"Distortion World B2F",       MAP_HEADER_DISTORTION_WORLD_B2F,              33,  36},
    {"Distortion World B3F",       MAP_HEADER_DISTORTION_WORLD_B3F,              65,  47},
    {"Distortion World B6F",       MAP_HEADER_DISTORTION_WORLD_B6F,              85,  75},
    {"Distortion World B7F",       MAP_HEADER_DISTORTION_WORLD_B7F,              85,  76},
    {"Distortion World Giratina",  MAP_HEADER_DISTORTION_WORLD_GIRATINA_ROOM,    15,  24},
    {"Victory Road 1F",            MAP_HEADER_VICTORY_ROAD_1F,                    3,  47},
    {"Pokemon League Exterior",    MAP_HEADER_POKEMON_LEAGUE,                   850, 598},
    {"E4: Aaron Room",             MAP_HEADER_POKEMON_LEAGUE_AARON_ROOM,          8,  11},
    {"E4: Bertha Room",            MAP_HEADER_POKEMON_LEAGUE_BERTHA_ROOM,         8,  11},
    {"E4: Flint Room",             MAP_HEADER_POKEMON_LEAGUE_FLINT_ROOM,          8,  11},
    {"E4: Lucian Room",            MAP_HEADER_POKEMON_LEAGUE_LUCIAN_ROOM,         8,  11},
    {"Champion Cynthia Room",      MAP_HEADER_POKEMON_LEAGUE_CHAMPION_ROOM,       8,  14},
    {"Battle Frontier",            MAP_HEADER_BATTLE_FRONTIER,                   24,  34},
};

extern int Vitanum_CustomContentEnabled(void);
extern void Vitanum_SetCustomContentEnabled(int enabled);

static unsigned DevWarpRealIndex(unsigned visibleRow) {
    if (sDev.customContent) return visibleRow;
    return (visibleRow == 0) ? 0u : (visibleRow + DEV_CUSTOM_WARP_COUNT);
}

static int sPoketchGrantPending;
int Vitanum_RequestPoketchGrant(void){if(!sDevSave||Poketch_IsEnabled(SaveData_GetPoketch(sDevSave)))return 0;sPoketchGrantPending=1;return 1;}
static BOOL DevGrantPoketchTask(FieldTask *task){int *state=FieldTask_GetState(task);if(!*state){++*state;FieldSystem_EnablePoketch(task);return FALSE;}return TRUE;}
void Vitanum_PoketchGrantTick(void *ptr){FieldSystem *f=ptr;if(!sPoketchGrantPending||sDev.active||!f||!f->runningFieldMap||!f->unk_04||FieldSystem_IsRunningTask(f))return;
 if(Poketch_IsEnabled(SaveData_GetPoketch(f->saveData))){sPoketchGrantPending=0;return;}
 FieldSystem_CreateTask(f,DevGrantPoketchTask,NULL);sPoketchGrantPending=0;
}

static int sDevDistWorldWarpMap = -1;
static int sDevDistWorldWarpY = 0;

static int DevIsDistWorldMap(int map) {
    return map >= MAP_HEADER_DISTORTION_WORLD_1F && map <= MAP_HEADER_DISTORTION_WORLD_TURNBACK_CAVE_ROOM;
}

static int DevDistWorldFloorY(int map) {
    switch (map) {
    case MAP_HEADER_DISTORTION_WORLD_1F:                 return 289;
    case MAP_HEADER_DISTORTION_WORLD_B1F:                return 257;
    case MAP_HEADER_DISTORTION_WORLD_B2F:                return 225;
    case MAP_HEADER_DISTORTION_WORLD_B3F:                return 193;
    case MAP_HEADER_DISTORTION_WORLD_B4F:                return 161;
    case MAP_HEADER_DISTORTION_WORLD_B5F:                return 129;
    case MAP_HEADER_DISTORTION_WORLD_B6F:                return 115;
    case MAP_HEADER_DISTORTION_WORLD_B7F:                return 65;
    case MAP_HEADER_DISTORTION_WORLD_GIRATINA_ROOM:      return 1;
    case MAP_HEADER_DISTORTION_WORLD_TURNBACK_CAVE_ROOM: return 65;
    default: return 0;
    }
}

int Vitanum_DistWorld_ConsumeDevWarpY(int mapHeaderID) {
    if (sDevDistWorldWarpMap == mapHeaderID && sDevDistWorldWarpY > 0) {
        int y = sDevDistWorldWarpY;
        sDevDistWorldWarpMap = -1;
        sDevDistWorldWarpY = 0;
        return y;
    }
    return 0;
}

typedef struct {
    int map, x, z, dir;
    int distMode; /* 0 = normal, 1 = enter/switch Distortion World, 2 = exit Distortion World */
    Location nextLoc;
} DevMenuWarpEnv;

static BOOL DevMenuWarpTask(FieldTask *task) {
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    DevMenuWarpEnv *w = FieldTask_GetEnv(task);
    int *state = FieldTask_GetState(task);
    if (w->distMode != 0) {
        switch (*state) {
        case 0:
            *state = 1;
            Location_Set(&w->nextLoc, w->map, WARP_ID_NONE, w->x, w->z, w->dir);
            if (w->distMode == 1) {
                sDevDistWorldWarpMap = w->map;
                sDevDistWorldWarpY = DevDistWorldFloorY(w->map);
            }
            FieldTransition_FadeOutAndFinishMap(task);
            return FALSE;
        case 1:
            *state = 2;
            if (w->distMode == 1) {
                PersistedMapFeatures_InitForDistortionWorld(f);
            } else {
                PersistedMapFeatures_Init(MiscSaveBlock_GetPersistedMapFeatures(FieldSystem_GetSaveData(f)));
            }
            FieldTask_ChangeMapByLocation(task, &w->nextLoc);
            return FALSE;
        case 2:
            *state = 3;
            FieldTransition_StartMapAndFadeIn(task);
            return FALSE;
        default:
            Heap_Free(w);
            return TRUE;
        }
    }
    if ((*state)++ == 0) {
        FieldTask_StartMapChangeFull(task, w->map, WARP_ID_NONE, w->x, w->z, w->dir);
        return FALSE;
    }
    Heap_Free(w);
    return TRUE;
}

typedef struct { EvolutionData *evo; } DevMenuEvoEnv;
static BOOL DevMenuEvoTask(FieldTask *task) {
    DevMenuEvoEnv *ef = FieldTask_GetEnv(task);
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    switch (*state) {
    case 0:
        *state = 1;
        FieldTransition_FadeOutAndFinishMap(task);
        return FALSE;
    case 1: {
        SaveData *save = field->saveData;
        Party *party = SaveData_GetParty(save);
        if (Party_GetCurrentCount(party) == 0) { *state = 3; FieldTransition_StartMapAndFadeIn(task); return FALSE; }
        Pokemon *slot0 = Party_GetPokemonBySlotIndex(party, 0);
        int target = Pokemon_GetEvolutionTargetSpecies(party, slot0, EVO_CLASS_BY_LEVEL, 0, NULL);
        if (target == SPECIES_NONE) target = SPECIES_GROTLE;
        Sound_StopWaveOutAndSequences();
        Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_EVOLUTION, HEAP_SIZE_EVOLUTION);
        ef->evo = Evolution_Begin(party, slot0, target, SaveData_GetOptions(save),
            PokemonSummaryScreen_ShowContestData(save), SaveData_GetPokedex(save), SaveData_GetBag(save),
            SaveData_GetGameRecords(save), SaveData_GetPoketch(save), EVO_LEVEL, 0x1, HEAP_ID_EVOLUTION);
        *state = 2;
        return FALSE;
    }
    case 2:
        if (Evolution_IsDone(ef->evo) == TRUE) {
            Evolution_Free(ef->evo);
            Heap_Destroy(HEAP_ID_EVOLUTION);
            Sound_StopBGM(SEQ_SHINKA_sseq, 0);
            Sound_SetScene(SOUND_SCENE_NONE);
            FieldBGM_PlayEffectiveForMapHeader(field, field->location->mapHeaderID);
            *state = 3;
            FieldTransition_StartMapAndFadeIn(task);
        }
        return FALSE;
    default:
        Heap_Free(ef);
        return TRUE;
    }
}

static BOOL DevMenuCynthiaTask(FieldTask *task) {
    if ((*FieldTask_GetState(task))++ == 0) {
        sDevPendBattleResult = 0;
        Encounter_NewVsTrainer(task, TRAINER_CHAMPION_CYNTHIA, 0, 0, HEAP_ID_FIELD2, &sDevPendBattleResult);
        return FALSE;
    }
    return TRUE;
}

static BOOL DevMenuGiratinaTask(FieldTask *task) {
    if ((*FieldTask_GetState(task))++ == 0) {
        sDevPendBattleResult = 0;
        Encounter_NewVsGiratinaOrigin(task, SPECIES_GIRATINA, 47, &sDevPendBattleResult, TRUE);
        return FALSE;
    }
    return TRUE;
}

static BOOL DevMenuHofTask(FieldTask *task) {
    int *state = FieldTask_GetState(task);
    if (*state == 0) { *state = 1; FieldTransition_FadeOutAndFinishMap(task); return FALSE; }
    if (*state == 1) { *state = 2; ClearGame(task); return FALSE; }
    return TRUE;
}

void Vitanum_DevMenuFieldTick(void *ptr) {
    FieldSystem *f = ptr;
    sDevField = f;
    if (!sDevPendAction || sDev.active || !f || !f->runningFieldMap || !f->unk_04 || FieldSystem_IsRunningTask(f)) return;
    int act = sDevPendAction;
    sDevPendAction = DEV_PEND_NONE;
    if (act == DEV_PEND_WARP) {
        DevMenuWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
        if (w) {
            memset(w, 0, sizeof(*w));
            w->map = sDevPendMap; w->x = sDevPendX; w->z = sDevPendZ;
            w->dir = (sDevPendMap == MAP_HEADER_VERITY_CAVERN || sDevPendMap == MAP_HEADER_SPEAR_PILLAR
                || sDevPendMap == MAP_HEADER_FLOAROMA_MEADOW || sDevPendMap == MAP_HEADER_FULLMOON_ISLAND_FOREST
                || sDevPendMap == MAP_HEADER_OLD_CHATEAU_BACK_MIDDLE_ROOM || sDevPendMap == MAP_HEADER_CONTEST_HALL_LOBBY
                || sDevPendMap == MAP_HEADER_UNUSED_SUNYSHORE_CITY_HOUSE_1 || sDevPendMap == MAP_HEADER_LAKE_ACUITY
                || sDevPendMap == MAP_HEADER_SNOWPOINT_TEMPLE_1F
                || sDevPendMap == MAP_HEADER_DISTORTION_WORLD_B7F
                || sDevPendMap == MAP_HEADER_DISTORTION_WORLD_GIRATINA_ROOM) ? FACE_UP : FACE_DOWN;
            if (DevIsDistWorldMap(w->map)) {
                w->distMode = 1;
            } else if (f->location && DevIsDistWorldMap(f->location->mapHeaderID)) {
                w->distMode = 2;
            }
            FieldSystem_CreateTask(f, DevMenuWarpTask, w);
        }
    } else if (act == DEV_PEND_EVOLVE) {
        DevMenuEvoEnv *ef = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*ef));
        if (ef) { memset(ef, 0, sizeof(*ef)); FieldSystem_CreateTask(f, DevMenuEvoTask, ef); }
    } else if (act == DEV_PEND_CYNTHIA) {
        FieldSystem_CreateTask(f, DevMenuCynthiaTask, NULL);
    } else if (act == DEV_PEND_GIRATINA) {
        FieldSystem_CreateTask(f, DevMenuGiratinaTask, NULL);
    } else if (act == DEV_PEND_HOF) {
        FieldSystem_CreateTask(f, DevMenuHofTask, NULL);
#if VITANUM_HAS_PRIVATE_MOD
    } else if (act == DEV_PEND_EXT_1) {
        extern void Vitanum_Ext_LaunchPostCreditsFromField(FieldSystem *f);
        Vitanum_Ext_LaunchPostCreditsFromField(f);
    } else if (act == DEV_PEND_EXT_2) {
        extern void Vitanum_Ext_LaunchAltWarpFromField(FieldSystem *f);
        Vitanum_Ext_LaunchAltWarpFromField(f);
#endif
    }
}

static void DevFillItems(void) {
    Bag *bag=SaveData_GetBag(sDevSave);
    BagItem *pockets[8]={bag->items,bag->medicine,bag->pokeballs,bag->tmHms,
        bag->berries,bag->mail,bag->battleItems,bag->keyItems};
    const unsigned sizes[8]={ITEM_POCKET_SIZE,MEDICINE_POCKET_SIZE,POKEBALL_POCKET_SIZE,TMHM_POCKET_SIZE,
        BERRY_POCKET_SIZE,MAIL_POCKET_SIZE,BATTLE_ITEM_POCKET_SIZE,KEY_ITEM_POCKET_SIZE};
    unsigned added=0,skipped=0;
    for (unsigned item=1;item<MAX_ITEMS;++item) {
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

static void DevGiveTesterTeam(void) {
    Party *party = SaveData_GetParty(sDevSave);
    Pokedex *dex = SaveData_GetPokedex(sDevSave);
    const TrainerInfo *ti = SaveData_GetTrainerInfo(sDevSave);
    const u8 gender = TrainerInfo_Gender(ti);
    Pokemon *mon = Pokemon_New(HEAP_ID_SYSTEM);
    if (!mon) { snprintf(sDevMessage, sizeof(sDevMessage), "Not enough memory for team."); return; }
    static const struct { u16 sp; u16 m[4]; } team[6] = {
        {SPECIES_ARCEUS,    {MOVE_SURF, MOVE_ICE_BEAM, MOVE_AURA_SPHERE, MOVE_EARTHQUAKE}},
        {SPECIES_DIALGA,    {MOVE_ROAR_OF_TIME, MOVE_FLASH_CANNON, MOVE_FLAMETHROWER, MOVE_THUNDERBOLT}},
        {SPECIES_GARCHOMP,  {MOVE_DRAGON_CLAW, MOVE_EARTHQUAKE, MOVE_CRUNCH, MOVE_STONE_EDGE}},
        {SPECIES_FLOATZEL,  {MOVE_SURF, MOVE_WATERFALL, MOVE_WHIRLPOOL, MOVE_ICE_FANG}},
        {SPECIES_BIBAREL,   {MOVE_CUT, MOVE_ROCK_SMASH, MOVE_STRENGTH, MOVE_ROCK_CLIMB}},
        {SPECIES_STARAPTOR, {MOVE_FLY, MOVE_DEFOG, MOVE_BRAVE_BIRD, MOVE_CLOSE_COMBAT}},
    };
    Party_Init(party);
    for (unsigned i = 0; i < 6; ++i) {
        Pokemon_InitWith(mon, team[i].sp, 100, 31, TRUE, 0, OTID_SET, TrainerInfo_ID(ti));
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, TrainerInfo_Name(ti));
        Pokemon_SetValue(mon, MON_DATA_OT_GENDER, &gender);
        for (int s = 0; s < 4; ++s) Pokemon_ResetMoveSlot(mon, team[i].m[s], s);
        Party_AddPokemon(party, mon);
        Pokedex_Capture(dex, mon);
    }
    Heap_Free(mon);
    snprintf(sDevMessage, sizeof(sDevMessage), "Loaded Lv.100 Boss + All-HM Tester Team.");
}

static void DevSetPartyLevel(u32 level) {
    Party *party = SaveData_GetParty(sDevSave);
    int cnt = Party_GetCurrentCount(party);
    for (int i = 0; i < cnt; ++i) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        if (Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) continue;
        u32 sp = Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL);
        u32 exp = Pokemon_GetSpeciesBaseExpAt(sp, level);
        Pokemon_SetValue(mon, MON_DATA_EXPERIENCE, &exp);
        Pokemon_CalcLevelAndStats(mon);
    }
    snprintf(sDevMessage, sizeof(sDevMessage), "Set %d party Pokemon to Lv.%u.", cnt, (unsigned)level);
}

static void DevApply(int action) {
    Pokedex *dex=SaveData_GetPokedex(sDevSave);
    VarsFlags *vars=SaveData_GetVarsFlags(sDevSave);
    TrainerInfo *ti=SaveData_GetTrainerInfo(sDevSave);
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
        unsigned money=TrainerInfo_SetMoney(ti,UINT32_MAX);
        snprintf(sDevMessage,sizeof(sDevMessage),"Money set to the game maximum: %u.",money);
    } else if(action==DEV_POKETCH){
        Poketch *poketch=SaveData_GetPoketch(sDevSave);
        for(int app=0;app<POKETCH_APPID_MAX;++app)Poketch_RegisterApp(poketch,(enum PoketchAppID)app);
        Vitanum_RequestPoketchGrant();
        snprintf(sDevMessage,sizeof(sDevMessage),"All %u apps unlocked; Poketch starts after closing.",(unsigned)POKETCH_APPID_MAX);
    } else if(action==DEV_ROOM){
        extern int Vitanum_RequestDevRoomTeleport(void);
        Vitanum_RequestDevRoomTeleport();
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_WARP_APPLY){
        unsigned wIdx = DevWarpRealIndex(sDev.cursor);
        if (wIdx == 0) {
            extern int Vitanum_RequestDevRoomTeleport(void);
            Vitanum_RequestDevRoomTeleport();
        } else {
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_dev_warp_dispatch.inc"
#else
        if (wIdx < DEV_WARP_COUNT) {
            sDevPendMap = sDevWarps[wIdx].map;
            sDevPendX = sDevWarps[wIdx].x;
            sDevPendZ = sDevWarps[wIdx].z;
            sDevPendAction = DEV_PEND_WARP;
        }
#endif
        }
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_FLAG_BADGES){
        for (int b=0;b<8;++b) TrainerInfo_SetBadge(ti, b);
        snprintf(sDevMessage,sizeof(sDevMessage),"All 8 Sinnoh Gym Badges unlocked.");
    } else if(action==DEV_FLAG_FLY){
        for (u32 z=0;z<=20;++z) SystemFlag_HandleFirstArrivalToZone(vars, HANDLE_FLAG_SET, z);
        snprintf(sDevMessage,sizeof(sDevMessage),"All Sinnoh Fly destinations unlocked.");
    } else if(action==DEV_FLAG_NATDEX){
        Pokedex_ObtainPokedex(dex);
        Pokedex_ObtainNationalDex(dex);
        Bag_TryAddItem(SaveData_GetBag(sDevSave), ITEM_POKE_RADAR, 1, HEAP_ID_SYSTEM);
        snprintf(sDevMessage,sizeof(sDevMessage),"National Pokedex + Poke Radar unlocked.");
    } else if(action==DEV_FLAG_CLEARED){
        SystemFlag_SetGameCompleted(vars);
        TrainerInfo_SetMainStoryCleared(ti);
        snprintf(sDevMessage,sizeof(sDevMessage),"Main story cleared + Post-E4 unlocked.");
    } else if(action==DEV_FLAG_CONTEST){
        VarsFlags_SetFlag(vars, FLAG_CONTEST_HALL_VISITED);
        SystemFlag_SetCommunicationClubAccessible(vars);
        snprintf(sDevMessage,sizeof(sDevMessage),"Contest Hall & Comm Club flags enabled.");
    } else if(action==DEV_FLAG_CUTSCENES){
        VarsFlags_SetFlag(vars, FLAG_HAS_SEEN_UNDERGROUND_ROARK_INTRO);
        *VarsFlags_GetVarAddress(vars, VAR_HAS_SEEN_UNDERGROUND_ROARK_INTRO) = 1;
        *VarsFlags_GetVarAddress(vars, VAR_STARK_MOUNTAIN_ROOM_1_STATE) = 1;
        *VarsFlags_GetVarAddress(vars, VAR_STARK_MOUNTAIN_ROOM_3_STATE) = 1;
        VarsFlags_SetFlag(vars, FLAG_HIDE_STARK_MOUNTAIN_ROOM_1_TEAM_GALACTIC);
        VarsFlags_SetFlag(vars, FLAG_HIDE_STARK_MOUNTAIN_ROOM_3_TEAM_GALACTIC);
        SystemFlag_HandleDistortionWorldPuzzleFinished(vars, HANDLE_FLAG_SET);
        snprintf(sDevMessage,sizeof(sDevMessage),"Cleared Underground, Stark & Distortion blockers.");
    } else if(action==DEV_FLAG_RAW_TOGGLE){
        BOOL cur = VarsFlags_CheckFlag(vars, (u16)sDev.flagId);
        if (cur) VarsFlags_ClearFlag(vars, (u16)sDev.flagId);
        else VarsFlags_SetFlag(vars, (u16)sDev.flagId);
        snprintf(sDevMessage,sizeof(sDevMessage),"Flag #%u -> %s.", sDev.flagId, cur ? "CLEAR" : "SET");
    } else if(action==DEV_VAR_RAW_INC || action==DEV_VAR_RAW_DEC || action==DEV_VAR_RAW_ZERO){
        u16 *vp = VarsFlags_GetVarAddress(vars, (u16)(0x4000u + sDev.varOffset));
        if (vp) {
            if (action==DEV_VAR_RAW_INC) ++(*vp);
            else if (action==DEV_VAR_RAW_DEC) --(*vp);
            else *vp = 0;
            snprintf(sDevMessage,sizeof(sDevMessage),"Var 0x%04X -> %u.", 0x4000u + sDev.varOffset, (unsigned)*vp);
        }
    } else if(action==DEV_PARTY_HEAL){
        Party *party = SaveData_GetParty(sDevSave);
        for (int i = 0; i < Party_GetCurrentCount(party); ++i) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
            u16 maxHp = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
            u32 zero = 0;
            Pokemon_SetValue(mon, MON_DATA_HP, &maxHp);
            Pokemon_SetValue(mon, MON_DATA_STATUS, &zero);
            for (int m = 0; m < 4; ++m) {
                u8 pp = Pokemon_GetValue(mon, MON_DATA_MOVE1_MAX_PP + m, NULL);
                Pokemon_SetValue(mon, MON_DATA_MOVE1_PP + m, &pp);
            }
        }
        snprintf(sDevMessage,sizeof(sDevMessage),"Party HP, PP and status fully healed.");
    } else if(action==DEV_PARTY_TEST_TEAM){
        DevGiveTesterTeam();
    } else if(action==DEV_PARTY_LV100){
        DevSetPartyLevel(100);
    } else if(action==DEV_PARTY_LV50){
        DevSetPartyLevel(50);
    } else if(action==DEV_PARTY_EGG){
        Party *party = SaveData_GetParty(sDevSave);
        if (Party_GetCurrentCount(party) >= 6) {
            snprintf(sDevMessage,sizeof(sDevMessage),"Party full (6/6). Deposit a mon first.");
        } else {
            Pokemon *mon = Pokemon_New(HEAP_ID_SYSTEM);
            if (mon) {
                u32 one = 1;
                Pokemon_InitWith(mon, SPECIES_TOGEPI, 1, 20, TRUE, 0, OTID_NOT_SHINY, 0);
                Pokemon_SetValue(mon, MON_DATA_IS_EGG, &one);
                Party_AddPokemon(party, mon);
                Heap_Free(mon);
                snprintf(sDevMessage,sizeof(sDevMessage),"Added Togepi Egg to party.");
            }
        }
    } else if(action==DEV_PARTY_CONTEST){
        Party *party = SaveData_GetParty(sDevSave);
        if (Party_GetCurrentCount(party) > 0) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, 0);
            u32 one = 1, stat = 255;
            Pokemon_SetValue(mon, MON_DATA_SINNOH_CHAMP_RIBBON, &one);
            Pokemon_SetValue(mon, MON_DATA_COOL, &stat);
            Pokemon_SetValue(mon, MON_DATA_BEAUTY, &stat);
            Pokemon_SetValue(mon, MON_DATA_CUTE, &stat);
            Pokemon_SetValue(mon, MON_DATA_SMART, &stat);
            Pokemon_SetValue(mon, MON_DATA_TOUGH, &stat);
            VarsFlags_SetFlag(vars, FLAG_CONTEST_HALL_VISITED);
            snprintf(sDevMessage,sizeof(sDevMessage),"Lead got Champ Ribbon + 255 Contest stats.");
        }
    } else if(action==DEV_PARTY_EVOLVE){
        sDevPendAction = DEV_PEND_EVOLVE;
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_PARTY_CYNTHIA){
        sDevPendAction = DEV_PEND_CYNTHIA;
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_PARTY_GIRATINA){
        sDevPendAction = DEV_PEND_GIRATINA;
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_PARTY_HOF){
        sDevPendAction = DEV_PEND_HOF;
        sDev.active=0;sDev.releaseGate=1;++sDev.revision;
    } else if(action==DEV_TOGGLE_CUSTOM_CONTENT){
        Vitanum_SetCustomContentEnabled(sDev.customContent ? 1 : 0);
        if (sDev.customContent) {
            snprintf(sDevMessage, sizeof(sDevMessage), "Custom content ENABLED! Extra warps unlocked.");
        } else {
            snprintf(sDevMessage, sizeof(sDevMessage), "Custom content DISABLED. Extra warps hidden.");
        }
    } else {
        snprintf(sDevMessage,sizeof(sDevMessage),"Developer toggle updated. No save written.");
    }
}

int Vitanum_DevToolsInput(unsigned buttons) {
    const int context=sDevSave ? Vitanum_DevToolsContext() : 0;
    unsigned wasActive=sDev.active,wasGate=sDev.releaseGate;
    if (!wasActive) {
        sDev.customContent = (unsigned)Vitanum_CustomContentEnabled();
        sDev.customWarnModal = 0;
    }
    int action=VitanumDev_Step(&sDev,buttons,context);
    if (sDev.active && !sDevPixels) {
        sDevPixels=malloc(480u*272u*sizeof(*sDevPixels));
        if (!sDevPixels) { sDev.active=0;sDev.releaseGate=1;action=0; }
        sDevPainted=0;
    }
    if (action == DEV_TEST_RUN || (action >= DEV_TEST_PREVIOUS && action <= DEV_TEST_RETRY)) DevTestApply(action, context);
    else if (action && sDevSave) DevApply(action);
    if (!sDev.active && sDevPixels) { free(sDevPixels);sDevPixels=NULL; }
    return wasActive || wasGate || sDev.active || sDev.releaseGate;
}

void Vitanum_DevToolsFieldTick(void *save) {
    Vitanum_DevToolsBindSave(save);
    PoketchSystem *poketch=FieldSystem_GetPoketchSystem();
    const int poketchUnlocked = (save && Poketch_IsEnabled(SaveData_GetPoketch(save))) ? 1 : 0;
    Vitanum_PoketchOverlayAvailable(poketchUnlocked && poketch && (poketch->systemState==POKETCH_SYSTEM_UPDATE || poketch->systemState==POKETCH_SYSTEM_CHANGE_APP) && !PoketechSystem_IsRunningTask(poketch));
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
    if (strlen(text) == s->size) {
        for (u32 i = 0; i < s->size; ++i) {
            switch (text[i]) {
            case ',': s->data[i] = CHAR_COMMA; break;
            case '+': s->data[i] = CHAR_PLUS; break;
            case '\'': s->data[i] = CHAR_SINGLE_QUOTE_CLOSE; break;
            case ':': s->data[i] = CHAR_COLON; break;
            case '/': s->data[i] = CHAR_SLASH; break;
            case '-': s->data[i] = CHAR_MINUS; break;
            default: break;
            }
        }
    }
    drawCharsFontBuf(sDevPixels,480,272,FONT_SYSTEM,s->data,s->size,x,y,464,1,color,abgr(0xD8,0xD8,0xD0),1);
    String_Free(s);
}

static void DevDrawTabBar(uint32_t ink, uint32_t light, uint32_t green, uint32_t hi) {
    static const char *tabs[DEV_TAB_COUNT] = {"MAIN", "WARP", "FLAGS", "PARTY", "INFO"};
    const int tabW = 88;
    for (unsigned t = 0; t < DEV_TAB_COUNT; ++t) {
        int tx = 14 + (int)t * 90;
        BOOL sel = (t == sDev.tab);
        DevRect(tx, 12, tabW, 20, sel ? hi : green);
        DevText(tabs[t], tx + 16, 14, sel ? ink : light);
    }
}

const uint32_t *Vitanum_DevToolsPixels(unsigned *revision) {
    if (!sDev.active || !sDevPixels) return NULL;
    if (sDevPainted!=sDev.revision) {
        const uint32_t ink=abgr(0x28,0x30,0x28), light=abgr(0xF8,0xF8,0xF0),
                       green=abgr(0x68,0x78,0x60), hi=abgr(0xD8,0xE8,0xB8), dim=abgr(0x98,0x98,0x90);
        DevRect(0,0,480,272,green); DevRect(6,6,468,260,ink); DevRect(8,8,464,256,light);
        if (sDev.testPanel) {
            DevRect(12,12,456,22,green);
            DevText("TEST RUN",24,15,light);
            DevTestDraw(ink);
        } else {
            DevDrawTabBar(ink, light, green, hi);
            const int inBattle = (Vitanum_DevToolsContext() == 2);
            if (sDev.tab == DEV_TAB_MAIN) {
                const char *labels[DEV_ACTION_COUNT]={
                    "Reset Pokedex","Fill Pokedex","999 of every bag item","Infinite HP","Infinite PP",
                    "100% catch rate","1-Hit KO","Max money","Unlock all Poketch apps","Teleport to dev room","Test Run","Close"
                };
                for (unsigned row=0;row<DEV_ACTION_COUNT;++row) {
                    const int y=35+(int)row*15;
                    BOOL disabled=inBattle && (row<3 || row==7 || row==8 || row==9);
                    if (row==sDev.cursor) { DevRect(16,y-1,448,15,green); DevText(">",22,y,light); }
                    uint32_t color=row==sDev.cursor ? light : disabled ? dim : ink;
                    DevText(labels[row],38,y,color);
                    if (row>=3 && row<=6) {
                        unsigned enabled=row==3?sDev.hp:row==4?sDev.pp:row==5?sDev.catchRate:sDev.ohko;
                        DevText(enabled?"ON":"OFF",414,y,color);
                    }
                }
            } else if (sDev.tab == DEV_TAB_WARP) {
                const unsigned vis = 10;
                const unsigned totalWarps = VitanumDev_TabRows(DEV_TAB_WARP, sDev.customContent);
                if (sDev.cursor >= totalWarps) sDev.cursor = totalWarps - 1;
                if (sDev.cursor < sDev.scroll) sDev.scroll = sDev.cursor;
                if (sDev.cursor >= sDev.scroll + vis) sDev.scroll = sDev.cursor - vis + 1;
                for (unsigned i = 0; i < vis && (sDev.scroll + i) < totalWarps; ++i) {
                    unsigned row = sDev.scroll + i;
                    unsigned wIdx = DevWarpRealIndex(row);
                    const int y = 38 + (int)i * 18;
                    if (row == sDev.cursor) { DevRect(16,y-1,448,18,green); DevText(">",22,y,light); }
                    uint32_t color = row == sDev.cursor ? light : (inBattle ? dim : ink);
                    DevText(sDevWarps[wIdx].label, 38, y, color);
                    char cid[32];
                    snprintf(cid, sizeof(cid), "M%d (%d,%d)", sDevWarps[wIdx].map, sDevWarps[wIdx].x, sDevWarps[wIdx].z);
                    DevText(cid, 336, y, color);
                }
            } else if (sDev.tab == DEV_TAB_FLAGS) {
                VarsFlags *vars = sDevSave ? SaveData_GetVarsFlags(sDevSave) : NULL;
                const char *labels[DEV_FLAGS_COUNT] = {
                    "Unlock All 8 Gym Badges",
                    "Unlock All Fly Destinations",
                    "Unlock National Dex + Poke Radar",
                    "Set Game Completed (Post-E4)",
                    "Unlock Contest Hall + Comm Club",
                    "Clear Story Cutscene Blockers",
                    "No Wild Encounters",
                    "Walk Through Walls",
                    NULL, NULL
                };
                for (unsigned row = 0; row < DEV_FLAGS_COUNT; ++row) {
                    const int y = 38 + (int)row * 18;
                    BOOL disabled = inBattle && row != 6 && row != 7;
                    if (row == sDev.cursor) { DevRect(16,y-1,448,18,green); DevText(">",22,y,light); }
                    uint32_t color = row == sDev.cursor ? light : disabled ? dim : ink;
                    if (row < 8) {
                        DevText(labels[row], 38, y, color);
                        if (row == 6 || row == 7) {
                            unsigned en = (row == 6) ? sDev.noEncounters : sDev.walkWalls;
                            DevText(en ? "ON" : "OFF", 414, y, color);
                        }
                    } else if (row == 8) {
                        BOOL fset = vars ? VarsFlags_CheckFlag(vars, (u16)sDev.flagId) : FALSE;
                        char line[80];
                        snprintf(line, sizeof(line), "Event Flag %04u (Left/Right:1 X/Y:50)", sDev.flagId);
                        DevText(line, 38, y, color);
                        DevText(fset ? "SET" : "CLR", 410, y, color);
                    } else {
                        u16 *vp = vars ? VarsFlags_GetVarAddress(vars, (u16)(0x4000u + sDev.varOffset)) : NULL;
                        char line[80], val[24];
                        snprintf(line, sizeof(line), "Event Var 0x%04X (A:+1 X:-1 Y:0)", 0x4000u + sDev.varOffset);
                        snprintf(val, sizeof(val), "%u", vp ? (unsigned)*vp : 0u);
                        DevText(line, 38, y, color);
                        DevText(val, 404, y, color);
                    }
                }
            } else if (sDev.tab == DEV_TAB_PARTY) {
                const char *labels[DEV_PARTY_COUNT] = {
                    "Heal Full Party Now",
                    "Give Tester Boss + All-HM Team",
                    "Set All Party Pokemon to Lv.100",
                    "Set All Party Pokemon to Lv.50",
                    "Add Togepi Egg to Party",
                    "Max Lead Contest + Champ Ribbon",
                    "Trigger Evolution (Lead)",
                    "Start Champion Cynthia Battle",
                    "Start Giratina Origin Battle",
                    "Trigger Hall of Fame + Credits",
                };
                for (unsigned row = 0; row < DEV_PARTY_COUNT; ++row) {
                    const int y = 38 + (int)row * 18;
                    BOOL disabled = inBattle && row != 0;
                    if (row == sDev.cursor) { DevRect(16,y-1,448,18,green); DevText(">",22,y,light); }
                    uint32_t color = row == sDev.cursor ? light : disabled ? dim : ink;
                    DevText(labels[row], 38, y, color);
                }
            } else if (sDev.tab == DEV_TAB_INFO) {
                const char *labels[DEV_INFO_COUNT] = {
                    "Open Test Run Checklist",
                    "Teleport to Dev Room",
                    sDev.customContent ? "Custom Content (UNSTABLE): ON" : "Enable Custom Content (UNSTABLE)",
                    "Close Developer Menu"
                };
                for (unsigned row = 0; row < DEV_INFO_COUNT; ++row) {
                    const int y = 38 + (int)row * 17;
                    BOOL disabled = inBattle && row == 1;
                    if (row == sDev.cursor) { DevRect(16,y-1,448,17,green); DevText(">",22,y,light); }
                    uint32_t color = row == sDev.cursor ? light : disabled ? dim : ink;
                    DevText(labels[row], 38, y, color);
                }
                /* Live QA Telemetry Panel */
                DevRect(16, 112, 448, 102, hi);
                DevRect(18, 114, 444, 98, light);
                int mapId = (sDevField && sDevField->location) ? sDevField->location->mapHeaderID : -1;
                int px = (sDevField && sDevField->playerAvatar) ? PlayerAvatar_GetXPos(sDevField->playerAvatar) : 0;
                int pz = (sDevField && sDevField->playerAvatar) ? PlayerAvatar_GetZPos(sDevField->playerAvatar) : 0;
                int pst = (sDevField && sDevField->playerAvatar) ? PlayerAvatar_GetPlayerState(sDevField->playerAvatar) : 0;
                int badges = 0;
                if (sDevSave) {
                    TrainerInfo *ti = SaveData_GetTrainerInfo(sDevSave);
                    for (int b = 0; b < 8; ++b) if (TrainerInfo_HasBadge(ti, b)) ++badges;
                }
                int partyCnt = sDevSave ? Party_GetCurrentCount(SaveData_GetParty(sDevSave)) : 0;
                int cleared = sDevSave ? SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(sDevSave)) : 0;
                struct mallinfo mi = mallinfo();
                char l1[88], l2[88], l3[88], l4[88];
                snprintf(l1, sizeof(l1), "Map: %d   Pos: (%d, %d)   State: %s",
                    mapId, px, pz, pst==PLAYER_AVATAR_SURFING ? "Surf" : pst==PLAYER_AVATAR_CYCLING ? "Bike" : "Walk");
                snprintf(l2, sizeof(l2), "Badges: %d/8   Party: %d/6   Cleared: %s",
                    badges, partyCnt, cleared ? "YES" : "NO");
                extern int VitanumMod_GetLoadedModCount(void);
                int modCnt = VitanumMod_GetLoadedModCount();
                snprintf(l3, sizeof(l3), "Heap: %u KB  Ctx: %s  Custom: %s  Mods: %d",
                    (unsigned)(mi.uordblks / 1024), inBattle ? "Battle" : "Field", sDev.customContent ? "ON" : "OFF", modCnt);
                snprintf(l4, sizeof(l4), "HP:%d PP:%d Catch:%d OHKO:%d NoEnc:%d WTW:%d",
                    sDev.hp, sDev.pp, sDev.catchRate, sDev.ohko, sDev.noEncounters, sDev.walkWalls);
                DevText(l1, 26, 120, ink);
                DevText(l2, 26, 142, ink);
                DevText(l3, 26, 164, ink);
                DevText(l4, 26, 186, ink);
            }
            DevText(inBattle ? "Field-only actions disabled during battle." : sDevMessage, 18, 224, ink);
            DevText("L/R: Tab  D-Pad: Move  A: Apply  B/L+Start: Close", 18, 244, ink);
            if (sDev.customWarnModal) {
                const uint32_t warnRed = abgr(0x98, 0x24, 0x24);
                DevRect(26, 44, 428, 184, ink);
                DevRect(28, 46, 424, 180, light);
                DevRect(28, 46, 424, 24, warnRed);
                DevText("WARNING: UNSTABLE CUSTOM CONTENT", 44, 50, light);
                DevText("Optional built-in custom encounters and maps", 40, 80, ink);
                DevText("and extra NPCs are very early in testing.", 40, 98, ink);
                DevText("They may be super broken, crash, or freeze", 40, 118, warnRed);
                DevText("the game. Back up your save first!", 40, 136, warnRed);
                DevRect(40, 164, 400, 20, warnRed);
                DevText("A / Cross : Enable Custom Content Anyway", 52, 166, light);
                DevRect(40, 192, 400, 20, green);
                DevText("B / Circle: Cancel (Keep Disabled)", 52, 194, light);
            }
        }
        sDevPainted=sDev.revision;
    }
    *revision=sDev.revision;
    return sDevPixels;
}

void Vitanum_DevToolsDumpTesterScreens(void) {
    VitanumDevState saved = sDev;
    uint32_t *savedPix = sDevPixels;
    unsigned savedPainted = sDevPainted;
    if (!sDevPixels) sDevPixels = malloc(480u * 272u * sizeof(*sDevPixels));
    if (!sDevPixels) return;

    sDev.active = 1;
    sDev.testPanel = 0;
    sDev.customContent = 0;
    sDev.scroll = 0;

    static const struct { const char *fn; unsigned tab, cursor, modal; } shots[3] = {
        { "tester-modal-warp.rgba", DEV_TAB_WARP, 1, 0 },
        { "tester-modal-info.rgba", DEV_TAB_INFO, 2, 0 },
        { "tester-modal-warn.rgba", DEV_TAB_INFO, 2, 1 },
    };
    for (int i = 0; i < 3; ++i) {
        sDev.tab = shots[i].tab;
        sDev.cursor = shots[i].cursor;
        sDev.customWarnModal = shots[i].modal;
        sDev.revision++;
        sDevPainted = 0;
        unsigned rev = 0;
        const uint32_t *pix = Vitanum_DevToolsPixels(&rev);
        if (pix) {
            FILE *f = fopen(shots[i].fn, "wb");
            if (f) {
                fwrite(pix, sizeof(uint32_t), 480u * 272u, f);
                fclose(f);
            }
        }
    }

    if (!savedPix) { free(sDevPixels); }
    sDevPixels = savedPix;
    sDev = saved;
    sDevPainted = savedPainted;
}
