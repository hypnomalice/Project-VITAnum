#include "pch/global_pch.h"
#include <malloc.h>
#include <stdio.h>

#include "auto_suite.h"
#include "applications/easy_chat/defs.h"
#include "applications/frontier/battle_arcade/main.h"
#include "applications/frontier/battle_castle/args.h"
#include "applications/frontier/battle_castle/self_app.h"
#include "applications/frontier/battle_factory/main.h"
#include "applications/frontier/battle_hall/main.h"
#include "applications/mail.h"
#include "applications/naming_screen.h"
#include "applications/pc_boxes/pokemon_storage_session.h"
#include "berry_tag_data.h"
#include "chatot_cry.h"
#include "clear_game.h"
#include "constants/battle_frontier.h"
#include "constants/contests.h"
#include "constants/field/map_load.h"
#include "constants/items.h"
#include "contest.h"
#include "encounter.h"
#include "evolution.h"
#include "field/field_system.h"
#include "field_bgm.h"
#include "field_map_change.h"
#include "field_system.h"
#include "field_transition.h"
#include "generated/evolution_methods.h"
#include "generated/moves.h"
#include "generated/pokemon_data_params.h"
#include "generated/trainers.h"
#include "hall_of_fame_entries.h"
#include "heap.h"
#include "overlay005/ov5_021DFB54.h"
#include "overlay007/shop_menu.h"
#include "overlay022/ov22_02255D44.h"
#include "pc_boxes.h"
#include "player_avatar.h"
#include "poketch.h"
#include "pokedex.h"
#include "res/text/bank/easy_chat.h"
#include "save_player.h"
#include "savedata.h"
#include "savedata/save_table.h"
#include "sound.h"
#include "sound_playback.h"
#include "struct_defs/visual_competition_app_args.h"
#include "system_flags.h"
#include "trainer_info.h"
#include "unk_020298BC.h"
#include "unk_0203D1B8.h"
#include "unk_020559DC.h"
#include "unk_020890F4.h"
#include "vars_flags.h"
#include "vita_platform.h"
#include "wide_menu.h"

extern void Vitanum_RequestSweepCapture(int index);

extern void Vitanum_QAStartMenuFixture(FieldSystem *field, BOOL doubles, BOOL catchTest);
extern int Vitanum_AutoTestDevRoom(FieldSystem *field, int action);
extern int Vitanum_AutoTestOpenPoffins(FieldSystem *field);
extern const ApplicationManagerTemplate Unk_020F2DBC;

typedef struct {
    enum AutoProbe probe;
    void *args;
    ItemUseContext itemContext;
    u8 ranks[18];
    u16 partnerLevel;
    u16 result;
} ScreenFixture;

typedef struct {
    BattleArcadeAppArgs args;
    int weather;
    u16 randomIndex;
    u8 speed, effect;
} ArcadeFixture;

static void FillParty(FieldSystem *field)
{
    SaveData *save = field->saveData;
    Party *party = SaveData_GetParty(save);
    if (Party_GetCurrentCount(party) >= 2) return;
    const u16 species[] = {SPECIES_TURTWIG, SPECIES_STARLY, SPECIES_SHINX, SPECIES_BUDEW};
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    Party_Init(party);
    for (unsigned i = 0; i < NELEMS(species); ++i) {
        Pokemon_InitWith(mon, species[i], 23 + i, 20, TRUE, 0, OTID_NOT_SHINY, 0);
        Party_AddPokemon(party, mon);
        Pokedex_Capture(SaveData_GetPokedex(save), mon);
    }
    Pokedex_ObtainPokedex(SaveData_GetPokedex(save));
    Heap_Free(mon);
}

static Party *ArcadeParty(const u16 species[3])
{
    Party *party = Party_New(HEAP_ID_FIELD2);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    for (int i = 0; i < 3; ++i) {
        Pokemon_InitWith(mon, species[i], 50, 15, FALSE, 0, OTID_NOT_SHINY, 0);
        Party_AddPokemon(party, mon);
    }
    Heap_Free(mon);
    return party;
}

static void LaunchArcade(FieldSystem *field, ScreenFixture *fixture)
{
    const u16 player[] = {SPECIES_TORTERRA, SPECIES_STARAPTOR, SPECIES_LUXRAY};
    const u16 opponent[] = {SPECIES_HOUNDOOM, SPECIES_GASTRODON, SPECIES_MEDICHAM};
    FS_EXTERN_OVERLAY(battle_arcade_app);
    static const ApplicationManagerTemplate application = {
        BattleArcadeApp_Init, BattleArcadeApp_Main, BattleArcadeApp_Exit, FS_OVERLAY_ID(battle_arcade_app)
    };
    ArcadeFixture *arcade = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*arcade));
    memset(arcade, 0, sizeof(*arcade));
    arcade->speed = 3;
    arcade->args.saveData = field->saveData;
    arcade->args.challengeType = FRONTIER_CHALLENGE_SINGLE;
    arcade->args.round = 1;
    arcade->args.party = ArcadeParty(player);
    arcade->args.opponentsParty = ArcadeParty(opponent);
    arcade->args.weather = &arcade->weather;
    arcade->args.rouletteSpeed = &arcade->speed;
    arcade->args.selectedEffect = &arcade->effect;
    arcade->args.randomIndex = &arcade->randomIndex;
    fixture->args = arcade;
    FieldSystem_StartChildProcess(field, &application, &arcade->args);
}

static void OpenScreen(FieldTask *task, ScreenFixture *fixture)
{
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    SaveData *save = field->saveData;
    switch (fixture->probe) {
    case QA_BAG: {
        const u16 items[] = {ITEM_ESCAPE_ROPE, ITEM_POTION, ITEM_POKE_BALL, ITEM_TM01,
            ITEM_CHERI_BERRY, ITEM_AIR_MAIL, ITEM_X_ATTACK, ITEM_TOWN_MAP};
        for (unsigned i = 0; i < NELEMS(items); ++i) Bag_TryAddItem(SaveData_GetBag(save), items[i], 1, HEAP_ID_FIELD2);
        fixture->args = FieldSystem_OpenBag(field, &fixture->itemContext);
        break;
    }
    case QA_PARTY:
        fixture->args = FieldSystem_OpenPartyMenu_SelectPokemon(0, field);
        break;
    case QA_SUMMARY:
    case QA_SUMMARY_EDGE:
        fixture->args = FieldSystem_GetPartyMenuMonSummary(0, field, 0);
        break;
    case QA_DEX: {
        PokedexOverlayArgs *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        memset(args, 0, sizeof(*args));
        args->pokedex = SaveData_GetPokedex(save);
        args->trainerInfo = SaveData_GetTrainerInfo(save);
        args->timeOfDay = FieldSystem_GetTimeOfDay(field);
        args->pokedexMemory = field->pokedexMemory;
        fixture->args = args;
        FieldSystem_OpenPokedex(field, args);
        break;
    }
    case QA_PC: {
        PokemonStorageSession *session = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*session));
        *session = (PokemonStorageSession){.saveData = save, .boxMode = PC_MODE_MOVE_MONS};
        fixture->args = session;
        FieldSystem_OpenPokemonStorage(field, session);
        break;
    }
    case QA_MAP:
    case QA_FLY: {
        TownMapContext *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        TownMapContext_Init(field, args, fixture->probe == QA_FLY ? TOWN_MAP_MODE_FLY : TOWN_MAP_MODE_ITEM);
        args->playerX = 5 * 32 + 16;
        args->playerZ = 26 * 32 + 16;
        args->unlockedFlyLocations[1] = args->unlockedFlyLocations[7] = args->unlockedFlyLocations[9] = TRUE;
        args->flyMonSlot = PARTY_SLOT_NONE;
        fixture->args = args;
        FieldSystem_OpenTownMap(field, args);
        break;
    }
    case QA_CARD: {
        TrainerCase *card = TrainerCase_New(HEAP_ID_FIELD2);
        TrainerCase_Init(TRUE, TRUE, 0, 0, field, card);
        card->badges[0].obtained = TRUE;
        card->badges[0].polish = 98;
        fixture->args = card;
        FieldSystem_OpenTrainerCase(field, card);
        break;
    }
    case QA_BERRY: {
        BerryTagData *berries = BerryTagData_Alloc(HEAP_ID_FIELD2);
        BerryTagData_Add(berries, ITEM_CHERI_BERRY, TRUE);
        BerryTagData_Add(berries, ITEM_CHESTO_BERRY, FALSE);
        BerryTagData_SetScroll(berries, 0, 0, 5);
        fixture->args = berries;
        sub_0203D2E4(field, berries);
        break;
    }
    case QA_SIGNATURE:
        FieldSystem_LaunchSignatureApp(field);
        break;
    case QA_CHAT:
        fixture->args = EasyChatArgs_New(EASY_CHAT_TYPE_ONE_WORD, EasyChat_Text_ChooseWordOrPhrase, save, HEAP_ID_FIELD2);
        FieldSystem_OpenEasyChat(field, fixture->args);
        break;
    case QA_KEYPAD: {
        int segments[] = {4, 4, 4, 0, 0};
        fixture->args = sub_02089400(HEAP_ID_FIELD2, 12, segments, SaveData_GetOptions(save), 0, 0);
        FieldTask_RunApplication(task, &Unk_020F2DBC, fixture->args);
        break;
    }
    case QA_MAIL:
        fixture->args = FieldSystem_LaunchMailApp_Read(field, MAIL_CONTEXT_MAILBOX, 0, HEAP_ID_FIELD2);
        break;
    case QA_FRONTIER:
        fixture->args = FieldSystem_OpenBattleFrontierRecord(field, FRONTIER_CHALLENGE_SINGLE, 0, SPECIES_TURTWIG, HEAP_ID_FIELD2);
        break;
    case QA_FACTORY:
    case QA_FACTORY_SWAP: {
        FS_EXTERN_OVERLAY(battle_factory_app);
        static const ApplicationManagerTemplate app = {
            BattleFactoryApp_Init, BattleFactoryApp_Main, BattleFactoryApp_Exit, FS_OVERLAY_ID(battle_factory_app)
        };
        const u16 stock[] = {SPECIES_TORTERRA, SPECIES_STARAPTOR, SPECIES_LUXRAY};
        const u16 loans[] = {SPECIES_HOUNDOOM, SPECIES_GASTRODON, SPECIES_MEDICHAM};
        BattleFactoryAppArgs *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        *args = (BattleFactoryAppArgs){.saveData = save, .challengeType = FRONTIER_CHALLENGE_SINGLE,
            .isExchangeMode = fixture->probe == QA_FACTORY_SWAP,
            .personalParty = ArcadeParty(stock), .receivableParty = ArcadeParty(loans)};
        if (!args->isExchangeMode) {
            for (int i = 0; i < 3; ++i) {
                Party_AddPokemon(args->receivableParty, Party_GetPokemonBySlotIndex(args->personalParty, i));
            }
        }
        fixture->args = args;
        FieldSystem_StartChildProcess(field, &app, args);
        break;
    }
    case QA_HALL: {
        FS_EXTERN_OVERLAY(battle_hall_app);
        static const ApplicationManagerTemplate app = {
            BattleHallApp_Init, BattleHallApp_Main, BattleHallApp_Exit, FS_OVERLAY_ID(battle_hall_app)
        };
        BattleHallAppArgs *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        *args = (BattleHallAppArgs){.saveData = save, .challengeType = FRONTIER_CHALLENGE_SINGLE,
            .typeRanks = fixture->ranks, .party = SaveData_GetParty(save), .partnersLevel = &fixture->partnerLevel};
        fixture->args = args;
        FieldSystem_StartChildProcess(field, &app, args);
        break;
    }
    case QA_CASTLE: {
        FS_EXTERN_OVERLAY(battle_castle_app);
        static const ApplicationManagerTemplate app = {
            BattleCastleSelfApp_Init, BattleCastleSelfApp_Main, BattleCastleSelfApp_Exit, FS_OVERLAY_ID(battle_castle_app)
        };
        const u16 opponents[] = {SPECIES_HOUNDOOM, SPECIES_GASTRODON, SPECIES_MEDICHAM};
        BattleCastleAppArgs *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        *args = (BattleCastleAppArgs){.saveData = save, .challengeType = FRONTIER_CHALLENGE_SINGLE,
            .party = SaveData_GetParty(save), .opponentsParty = ArcadeParty(opponents)};
        fixture->args = args;
        FieldSystem_StartChildProcess(field, &app, args);
        break;
    }
    case QA_RECORDER:
        sub_0203DE88(field, save);
        break;
    case QA_GEONET:
        sub_0203E224(field);
        break;
    case QA_ARCADE:
        LaunchArcade(field, fixture);
        break;
    case QA_NAMING:
        fixture->args = NamingScreenArgs_Init(HEAP_ID_FIELD2, NAMING_SCREEN_TYPE_PLAYER, 0, 7, SaveData_GetOptions(save));
        FieldTask_RunApplication(task, &gNamingScreenAppTemplate, fixture->args);
        break;
    case QA_DRESS: {
        FashionCase *fashion = ImageClips_GetFashionCase(SaveData_GetImageClips(save));
        for (unsigned i = 0; i < 8; ++i) FashionCase_AddAccessory(fashion, i, 1);
        sub_0203DAC0(task, &fixture->result, save, 0, FALSE);
        break;
    }
    case QA_VISUAL: {
        FS_EXTERN_OVERLAY(overlay22);
        static const ApplicationManagerTemplate visual = {
            VisualCompetition_Init, VisualCompetition_Main, VisualCompetition_Exit, FS_OVERLAY_ID(overlay22)
        };
        static UnkStruct_02095C60 network;
        VisualCompetitionAppArgs *args = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*args));
        memset(args, 0, sizeof(*args));
        args->mon = Party_GetPokemonBySlotIndex(SaveData_GetParty(save), 0);
        args->unk_04 = sub_02029C88(HEAP_ID_FIELD2);
        sub_0202A25C(args->unk_04);
        FashionCase *fashion = ImageClips_GetFashionCase(SaveData_GetImageClips(save));
        for (unsigned i = 0; i < 8; ++i) FashionCase_AddAccessory(fashion, i, 1);
        args->fashionCase = fashion;
        args->options = SaveData_GetOptions(save);
        args->trainerInfo = SaveData_GetTrainerInfo(save);
        args->unk_1C = &network;
        fixture->args = args;
        FieldSystem_StartChildProcess(field, &visual, args);
        break;
    }
    default:
        break;
    }
}

static void FreeScreen(ScreenFixture *fixture)
{
    if (!fixture->args) return;
    switch (fixture->probe) {
    case QA_CHAT: EasyChatArgs_Free(fixture->args); return;
    case QA_KEYPAD: sub_02089438(fixture->args); return;
    case QA_CARD: TrainerCase_Free(fixture->args); return;
    case QA_NAMING: NamingScreenArgs_Free(fixture->args); return;
    case QA_MAIL: MailAppArgs_Free(fixture->args); return;
    case QA_FACTORY:
    case QA_FACTORY_SWAP: {
        BattleFactoryAppArgs *factory = fixture->args;
        Heap_Free(factory->personalParty);
        Heap_Free(factory->receivableParty);
        break;
    }
    case QA_CASTLE: Heap_Free(((BattleCastleAppArgs *)fixture->args)->opponentsParty); break;
    case QA_ARCADE: {
        ArcadeFixture *arcade = fixture->args;
        Heap_Free(arcade->args.party);
        Heap_Free(arcade->args.opponentsParty);
        break;
    }
    case QA_VISUAL: Heap_Free(((VisualCompetitionAppArgs *)fixture->args)->unk_04); break;
    default: break;
    }
    Heap_Free(fixture->args);
}

static BOOL ScreenTask(FieldTask *task)
{
    ScreenFixture *fixture = FieldTask_GetEnv(task);
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    switch (*state) {
    case 0:
        ++*state;
        FieldTransition_FadeOutAndFinishMap(task);
        return FALSE;
    case 1:
        ++*state;
        OpenScreen(task, fixture);
        return FALSE;
    case 2:
        if (FieldSystem_HasChildProcess(field)) return FALSE;
        ++*state;
        FreeScreen(fixture);
        FieldTransition_StartMapAndFadeIn(task);
        return FALSE;
    default:
        Heap_Free(fixture);
        return TRUE;
    }
}

static BOOL ShopTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++) return TRUE;
    u16 items[] = {ITEM_POKE_BALL, ITEM_POTION, ITEM_ANTIDOTE, ITEM_PARLYZ_HEAL, ITEM_ESCAPE_ROPE, SHOP_ITEM_END};
    Shop_Start(task, FieldTask_GetFieldSystem(task), items, MART_TYPE_NORMAL, FALSE);
    return FALSE;
}

static BOOL ContestTask(FieldTask *task)
{
    Contest *contest = FieldTask_GetEnv(task);
    switch ((*FieldTask_GetState(task))++) {
    case 0: FieldTransition_FadeOut(task); return FALSE;
    case 1: FieldTask_InitRunContestTask(task, contest); return FALSE;
    case 2: Contest_Free(contest); FieldTransition_FadeIn(task); return FALSE;
    default: return TRUE;
    }
}

static BOOL RadarTask(FieldTask *task)
{
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    switch ((*FieldTask_GetState(task))++) {
    case 0:
        FieldTask_StartMapChangeFull(task, MAP_HEADER_SANDGEM_TOWN, WARP_ID_NONE, 181, 872, FACE_DOWN);
        return FALSE;
    case 1: {
        VarsFlags *vars = SaveData_GetVarsFlags(field->saveData);
        VarsFlags_SetFlag(vars, FLAG_HAS_SEEN_UNDERGROUND_ROARK_INTRO);
        *VarsFlags_GetVarAddress(vars, VAR_HAS_SEEN_UNDERGROUND_ROARK_INTRO) = 1;
        MapChangeUndergroundContext *ctx = MapChangeUndergroundContext_New(field);
        if (!ctx) return TRUE;
        FieldTask_InitCall(task, FieldTask_MapChangeToUnderground, ctx);
        return FALSE;
    }
    default:
        return TRUE;
    }
}

static BOOL WalkTask(FieldTask *task)
{
    if ((*FieldTask_GetState(task))++) return TRUE;
    FieldTask_StartMapChangeFull(task, MAP_HEADER_SANDGEM_TOWN, WARP_ID_NONE, 181, 872, FACE_DOWN);
    return FALSE;
}

/* ============================================================================
 * FULL-GAME PLAYABILITY GAUNTLET FIXTURES (VITAQA001 ONLY)
 * ============================================================================ */
static int sGauntletEvoOK;
static int sGauntletChampResult;
static int sGauntletSurfStateOK;
static int sGauntletStressDone;
static int sGauntletStressSavesOK;
static unsigned sGauntletHeapStartKB, sGauntletHeapEndKB, sGauntletHeapPeakKB;

typedef struct {
    EvolutionData *evo;
    unsigned frames;
} EvoFixture;

static BOOL EvolutionTask(FieldTask *task)
{
    EvoFixture *ef = FieldTask_GetEnv(task);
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
        Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
        Party_Init(party);
        Pokemon_InitWith(mon, SPECIES_TURTWIG, 18, 20, TRUE, 0, OTID_NOT_SHINY, 0);
        Party_AddPokemon(party, mon);
        Heap_Free(mon);
        Pokemon *slot0 = Party_GetPokemonBySlotIndex(party, 0);

        Sound_StopWaveOutAndSequences();
        Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_EVOLUTION, HEAP_SIZE_EVOLUTION);
        ef->evo = Evolution_Begin(
            party, slot0, SPECIES_GROTLE,
            SaveData_GetOptions(save),
            PokemonSummaryScreen_ShowContestData(save),
            SaveData_GetPokedex(save),
            SaveData_GetBag(save),
            SaveData_GetGameRecords(save),
            SaveData_GetPoketch(save),
            EVO_LEVEL, 0x1, HEAP_ID_EVOLUTION);
        ef->frames = 0;
        *state = 2;
        return FALSE;
    }
    case 2:
        if (++ef->frames == 90) Vitanum_RequestSweepCapture(9001);
        if (Evolution_IsDone(ef->evo) == TRUE) {
            Evolution_Free(ef->evo);
            ef->evo = NULL;
            Heap_Destroy(HEAP_ID_EVOLUTION);
            Sound_StopBGM(SEQ_SHINKA_sseq, 0);
            Sound_SetScene(SOUND_SCENE_NONE);
            FieldBGM_PlayEffectiveForMapHeader(field, field->location->mapHeaderID);
            Pokemon *slot0 = Party_GetPokemonBySlotIndex(SaveData_GetParty(field->saveData), 0);
            u32 sp = Pokemon_GetValue(slot0, MON_DATA_SPECIES, NULL);
            sGauntletEvoOK = (sp == SPECIES_GROTLE) && Pokedex_HasCaughtSpecies(SaveData_GetPokedex(field->saveData), SPECIES_GROTLE);
            *state = 3;
            FieldTransition_StartMapAndFadeIn(task);
        }
        return FALSE;
    default:
        Heap_Free(ef);
        return TRUE;
    }
}

static void SetupSummaryEdgeParty(FieldSystem *field)
{
    SaveData *save = field->saveData;
    VarsFlags_SetFlag(SaveData_GetVarsFlags(save), FLAG_CONTEST_HALL_VISITED);
    Party *party = SaveData_GetParty(save);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    Party_Init(party);

    /* Slot 0: Lv.55 Torterra with Sinnoh Champ Ribbon + Contest Condition stats + 4 moves */
    Pokemon_InitWith(mon, SPECIES_TORTERRA, 55, 31, TRUE, 0, OTID_NOT_SHINY, 0);
    u32 one = 1, stat = 180;
    Pokemon_SetValue(mon, MON_DATA_SINNOH_CHAMP_RIBBON, &one);
    Pokemon_SetValue(mon, MON_DATA_COOL, &stat);
    Pokemon_SetValue(mon, MON_DATA_BEAUTY, &stat);
    Pokemon_SetValue(mon, MON_DATA_CUTE, &stat);
    Pokemon_SetValue(mon, MON_DATA_SMART, &stat);
    Pokemon_SetValue(mon, MON_DATA_TOUGH, &stat);
    Pokemon_ResetMoveSlot(mon, MOVE_EARTHQUAKE, 0);
    Pokemon_ResetMoveSlot(mon, MOVE_WOOD_HAMMER, 1);
    Pokemon_ResetMoveSlot(mon, MOVE_CRUNCH, 2);
    Pokemon_ResetMoveSlot(mon, MOVE_SYNTHESIS, 3);
    Party_AddPokemon(party, mon);
    Pokedex_Capture(SaveData_GetPokedex(save), mon);

    /* Slot 1: Pokémon Egg */
    Pokemon_InitWith(mon, SPECIES_TOGEPI, 1, 20, TRUE, 0, OTID_NOT_SHINY, 0);
    Pokemon_SetValue(mon, MON_DATA_IS_EGG, &one);
    Party_AddPokemon(party, mon);

    /* Slot 2: Fainted Staraptor (0 HP) */
    Pokemon_InitWith(mon, SPECIES_STARAPTOR, 50, 25, TRUE, 0, OTID_NOT_SHINY, 0);
    u16 zeroHp = 0;
    Pokemon_SetValue(mon, MON_DATA_HP, &zeroHp);
    Party_AddPokemon(party, mon);

    Heap_Free(mon);
}

static void SetupChampionParty(FieldSystem *field, BOOL weakLead)
{
    SaveData *save = field->saveData;
    Party *party = SaveData_GetParty(save);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    const TrainerInfo *trainer = SaveData_GetTrainerInfo(save);
    const u8 gender = TrainerInfo_Gender(trainer);
    Party_Init(party);

    if (weakLead) {
        /* Slot 0: 1-HP Lv.5 Bidoof so Cynthia KOs it Turn 1 -> tests forced faint switch! */
        Pokemon_InitWith(mon, SPECIES_BIDOOF, 5, 0, TRUE, 0, OTID_SET, TrainerInfo_ID(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, TrainerInfo_Name(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_GENDER, &gender);
        u16 oneHp = 1;
        Pokemon_SetValue(mon, MON_DATA_HP, &oneHp);
        Pokemon_ResetMoveSlot(mon, MOVE_GROWL, 0);
        Party_AddPokemon(party, mon);
    }

    const u16 team[] = {SPECIES_ARCEUS, SPECIES_DIALGA, SPECIES_PALKIA, SPECIES_GARCHOMP, SPECIES_TORTERRA, SPECIES_STARAPTOR};
    const unsigned count = weakLead ? 5 : 6;
    for (unsigned i = 0; i < count; ++i) {
        Pokemon_InitWith(mon, team[i], 100, 31, TRUE, 0, OTID_SET, TrainerInfo_ID(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, TrainerInfo_Name(trainer));
        Pokemon_SetValue(mon, MON_DATA_OT_GENDER, &gender);
        if (team[i] == SPECIES_ARCEUS) {
            Pokemon_ResetMoveSlot(mon, MOVE_SURF, 0);
            Pokemon_ResetMoveSlot(mon, MOVE_ICE_BEAM, 1);
            Pokemon_ResetMoveSlot(mon, MOVE_AURA_SPHERE, 2);
            Pokemon_ResetMoveSlot(mon, MOVE_EARTHQUAKE, 3);
        }
        Party_AddPokemon(party, mon);
        Pokedex_Capture(SaveData_GetPokedex(save), mon);
    }
    Heap_Free(mon);
}

static BOOL ChampionTask(FieldTask *task)
{
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    switch (*state) {
    case 0:
        *state = 1;
        sGauntletChampResult = 0;
        SetupChampionParty(field, TRUE);
        Encounter_NewVsTrainer(task, TRAINER_CHAMPION_CYNTHIA, 0, 0, HEAP_ID_FIELD2, &sGauntletChampResult);
        return FALSE;
    default:
        return TRUE;
    }
}

static BOOL SurfTask(FieldTask *task)
{
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    switch (*state) {
    case 0:
        *state = 1;
        /* Route 219 shoreline facing South onto water */
        FieldTask_StartMapChangeFull(task, MAP_HEADER_ROUTE_219, WARP_ID_NONE, 179, 866, FACE_DOWN);
        return FALSE;
    case 1: {
        *state = 2;
        SaveData *save = field->saveData;
        TrainerInfo *ti = SaveData_GetTrainerInfo(save);
        for (int b = 0; b < 8; ++b) TrainerInfo_SetBadge(ti, b);
        Party *party = SaveData_GetParty(save);
        Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
        Party_Init(party);
        Pokemon_InitWith(mon, SPECIES_FLOATZEL, 40, 20, TRUE, 0, OTID_NOT_SHINY, 0);
        Pokemon_ResetMoveSlot(mon, MOVE_SURF, 0);
        Party_AddPokemon(party, mon);
        Heap_Free(mon);
        FieldTask_StartUseSurf(task, FACE_DOWN, 0);
        return FALSE;
    }
    case 2:
        sGauntletSurfStateOK = (PlayerAvatar_GetPlayerState(field->playerAvatar) == PLAYER_AVATAR_SURFING);
        Vitanum_RequestSweepCapture(9006);
        return TRUE;
    default:
        return TRUE;
    }
}

typedef struct {
    unsigned cycle;
    unsigned settle;
} StressFixture;

static unsigned ReadHeapKB(void)
{
    struct mallinfo mi = mallinfo();
    return (unsigned)(mi.uordblks / 1024);
}

static BOOL StressTask(FieldTask *task)
{
    StressFixture *sf = FieldTask_GetEnv(task);
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    static const struct { int map, x, z; } stops[] = {
        {MAP_HEADER_TWINLEAF_TOWN, 114, 886},
        {MAP_HEADER_SANDGEM_TOWN, 181, 872},
        {MAP_HEADER_OREBURGH_CITY_GYM, 5, 23},
        {MAP_HEADER_DISTORTION_WORLD_B2F, 17, 46},
        {MAP_HEADER_POKEMON_LEAGUE_FLINT_ROOM, 8, 3},
    };
    if (sf->cycle == 0 && sf->settle == 0) {
        sGauntletHeapStartKB = sGauntletHeapPeakKB = ReadHeapKB();
        sGauntletStressSavesOK = 0;
        sGauntletStressDone = 0;
        Vitanum_Log("gauntlet/stress-20 starting");
    }
    if (sf->settle > 0) {
        if (--sf->settle > 0) return FALSE;
        unsigned kb = ReadHeapKB();
        if (kb > sGauntletHeapPeakKB) sGauntletHeapPeakKB = kb;
        if (sf->cycle % 5 == 0) {
            int sr = SaveData_Save(field->saveData);
            if (sr == SAVE_RESULT_OK) ++sGauntletStressSavesOK;
            char msg[128];
            snprintf(msg, sizeof(msg), "gauntlet/stress-20 cycle=%u heap_kb=%u peak_kb=%u save=%d",
                sf->cycle, kb, sGauntletHeapPeakKB, sr);
            Vitanum_Log(msg);
        }
        if (sf->cycle >= 20) {
            sGauntletHeapEndKB = kb;
            sGauntletStressDone = 1;
            Heap_Free(sf);
            return TRUE;
        }
    }
    const unsigned idx = sf->cycle % NELEMS(stops);
    ++sf->cycle;
    sf->settle = 4;
    FieldTask_StartMapChangeFull(task, stops[idx].map, WARP_ID_NONE, stops[idx].x, stops[idx].z, FACE_DOWN);
    return FALSE;
}

static BOOL HallOfFameTask(FieldTask *task)
{
    FieldSystem *field = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    switch (*state) {
    case 0: {
        *state = 1;
        SetupChampionParty(field, FALSE);
        /* Ensure Credits allow START-skip after we watch & screenshot them */
        SystemFlag_SetGameCompleted(SaveData_GetVarsFlags(field->saveData));
        FILE *f = fopen("hof-reboot-expected.flag", "w");
        if (f) { fprintf(f, "HOF\n"); fclose(f); }
        FieldTransition_FadeOutAndFinishMap(task);
        return FALSE;
    }
    case 1:
        *state = 2;
        ClearGame(task);
        return FALSE;
    default:
        return TRUE;
    }
}

int Vitanum_AutoGauntletStatus(enum AutoProbe probe, char *detail, unsigned detailSize)
{
    switch (probe) {
    case QA_EVOLUTION:
        snprintf(detail, detailSize, "evolved_to_grotle=%d", sGauntletEvoOK);
        return sGauntletEvoOK;
    case QA_CHAMPION:
        snprintf(detail, detailSize, "cynthia_result=%d", sGauntletChampResult);
        return sGauntletChampResult != 0;
    case QA_HM_SURF:
        snprintf(detail, detailSize, "surfing_state=%d", sGauntletSurfStateOK);
        return sGauntletSurfStateOK;
    case QA_STRESS:
        snprintf(detail, detailSize, "cycles=20 saves_ok=%d/4 heap_start=%uKB heap_end=%uKB peak=%uKB delta=%+dKB",
            sGauntletStressSavesOK, sGauntletHeapStartKB, sGauntletHeapEndKB, sGauntletHeapPeakKB,
            (int)sGauntletHeapEndKB - (int)sGauntletHeapStartKB);
        return sGauntletStressDone && sGauntletStressSavesOK == 4;
    default:
        snprintf(detail, detailSize, "ok");
        return 1;
    }
}

int Vitanum_AutoGauntletVerifyHOF(FieldSystem *field, char *detail, unsigned detailSize)
{
    int rc = 0;
    HallOfFame *hof = SaveData_HallOfFame(field->saveData, HEAP_ID_FIELD2, &rc);
    u32 entries = (hof && rc == LOAD_RESULT_OK) ? HallOfFame_GetStoredEntriesCount(hof) : 0;
    if (hof) Heap_Free(hof);
    BOOL cleared = SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(field->saveData));
    snprintf(detail, detailSize, "hof_load_rc=%d hof_entries=%u cleared=%d (post-OS_ResetSystem reboot verified)",
        rc, (unsigned)entries, (int)cleared);
    return (rc == LOAD_RESULT_OK) && (entries >= 1) && cleared;
}

int Vitanum_AutoSuiteLaunch(FieldSystem *field, enum AutoProbe probe)
{
    if (!Vitanum_AutoTestEnabled()) return FALSE;
    FillParty(field);
    SaveData *save = field->saveData;
    switch (probe) {
    case QA_OVERWORLD: FieldSystem_CreateTask(field, WalkTask, NULL); return TRUE;
    case QA_EVOLUTION: {
        sGauntletEvoOK = 0;
        EvoFixture *ef = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*ef));
        memset(ef, 0, sizeof(*ef));
        FieldSystem_CreateTask(field, EvolutionTask, ef);
        return TRUE;
    }
    case QA_SUMMARY_EDGE:
        SetupSummaryEdgeParty(field);
        break;
    case QA_CHAMPION:
        FieldSystem_CreateTask(field, ChampionTask, NULL);
        return TRUE;
    case QA_HM_SURF:
        sGauntletSurfStateOK = 0;
        FieldSystem_CreateTask(field, SurfTask, NULL);
        return TRUE;
    case QA_STRESS: {
        StressFixture *sf = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*sf));
        memset(sf, 0, sizeof(*sf));
        FieldSystem_CreateTask(field, StressTask, sf);
        return TRUE;
    }
    case QA_HALL_OF_FAME:
        FieldSystem_CreateTask(field, HallOfFameTask, NULL);
        return TRUE;
    case QA_POKETCH:
        Vitanum_RequestPoketchGrant();
        return TRUE;
    case QA_CATCH:
    case QA_DOUBLES:
        Vitanum_QAStartMenuFixture(field, probe == QA_DOUBLES, probe == QA_CATCH);
        return TRUE;
    case QA_COOK: return Vitanum_AutoTestDevRoom(field, 0);
    case QA_SCRATCH: return Vitanum_AutoTestDevRoom(field, 1);
    case QA_SEALS: return Vitanum_AutoTestDevRoom(field, 2);
    case QA_MINING: return Vitanum_AutoTestDevRoom(field, 3);
    case QA_FEED: return Vitanum_AutoTestOpenPoffins(field);
    case QA_MART: FieldSystem_CreateTask(field, ShopTask, NULL); return TRUE;
    case QA_RADAR:
    case QA_TRAP_TOUCH:
    case QA_TRAP_BLOW: FieldSystem_CreateTask(field, RadarTask, NULL); return TRUE;
    case QA_BASE:
        return -1;
    case QA_DANCE:
    case QA_ACTING: {
        TrainerInfo *trainer = SaveData_GetTrainerInfo(save);
        String *name = TrainerInfo_NameNewString(trainer, HEAP_ID_FIELD1);
        PlayerMonContestDTO dto = {
            .contestType = 0, .contestRank = 0,
            .competitionType = probe == QA_ACTING ? CONTEST_COMPETITION_PRACTICE_ACTING : CONTEST_COMPETITION_PRACTICE_DANCE,
            .mon = Party_GetPokemonBySlotIndex(SaveData_GetParty(save), 0),
            .trainerName = name, .trainerInfo = trainer, .imageClips = SaveData_GetImageClips(save),
            .options = SaveData_GetOptions(save), .saveData = save, .chatotCry = SaveData_GetChatotCry(save),
        };
        Contest *contest = Contest_Init(&dto);
        String_Free(name);
        FieldSystem_CreateTask(field, ContestTask, contest);
        return TRUE;
    }
    default:
        break;
    }
    ScreenFixture *fixture = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*fixture));
    if (!fixture) return FALSE;
    memset(fixture, 0, sizeof(*fixture));
    fixture->probe = probe;
    if (probe == QA_BAG) ItemUseContext_Init(field, &fixture->itemContext);
    if (probe == QA_PC) {
        PCBoxes *boxes = SaveData_GetPCBoxes(save);
        Party *party = SaveData_GetParty(save);
        for (int i = 0; i < 6; ++i) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, i % Party_GetCurrentCount(party));
            PCBoxes_TryStoreBoxMonAt(boxes, 0, i, Pokemon_GetBoxPokemon(mon));
        }
    }
    FieldSystem_CreateTask(field, ScreenTask, fixture);
    return TRUE;
}
