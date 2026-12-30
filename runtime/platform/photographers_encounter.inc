/* ============================================================================
 * Project VITAnum — Route 217 Photographers (Patrick & Krystya)
 *
 * Vanilla-integrated post-game Double Battle easter egg on Route 217:
 *   - Spawns post-Hall of Fame (SystemFlag_CheckGameCompleted) at (308,279) &
 *     (309,279) on flat walkable snow facing the northern Route 217 tall grass.
 *   - Uses vanilla Platinum overworld & battle sprites:
 *       * Patrick: OBJ_EVENT_GFX_CAMERAMAN / TRAINER_CLASS_CAMERAMAN
 *       * Krystya: OBJ_EVENT_GFX_SNOWPOINT_NPC_F / TRAINER_CLASS_ACE_TRAINER_SNOW_FEMALE
 *   - Talk to either NPC to trigger a 2-trainer Tag Double Battle
 *     (BATTLE_TYPE_TAG_DOUBLES) with dynamic post-game level scaling:
 *       * Patrick: Empoleon, Armaldo, Tyranitar
 *       * Krystya: Gengar, Cubone (Thick Club), Gyarados
 *   - Rewards a Hoothoot Egg (met location: Route 217). If the player's party
 *     is full on victory, Patrick holds the Egg until the player frees a party
 *     slot and speaks to them again.
 *
 * Persistent state stored in unused u16 save var:
 *   VITANUM_VAR_PHOTOGRAPHERS_STATE (16638u / VAR_UNUSED_0x40FE):
 *     bit 0: Defeated Patrick & Krystya
 *     bit 1: Claimed the Hoothoot Egg
 * ============================================================================ */

#include "overlay005/daycare.h"
#include "unk_020655F4.h"

#define VITANUM_VAR_PHOTOGRAPHERS_STATE       16638u /* VAR_UNUSED_0x40FE */
#define PHOTOGRAPHERS_BIT_BEATEN              (1u << 0)
#define PHOTOGRAPHERS_BIT_EGG_CLAIMED         (1u << 1)

#define VITANUM_SCRIPT_PHOTOGRAPHERS_PATRICK  0xF800u
#define VITANUM_SCRIPT_PHOTOGRAPHERS_KRYSTYA  0xF801u

#define PHOTOGRAPHERS_PATRICK_LOCAL_ID        220u
#define PHOTOGRAPHERS_KRYSTYA_LOCAL_ID        221u
#define PHOTOGRAPHERS_PATRICK_X               299
#define PHOTOGRAPHERS_PATRICK_Z               311
#define PHOTOGRAPHERS_KRYSTYA_X               300
#define PHOTOGRAPHERS_KRYSTYA_Z               311

#define PHOTOGRAPHERS_TRAINER_ID_PATRICK      TRAINER_CAMERAMAN_TEVIN_UNUSED
#define PHOTOGRAPHERS_TRAINER_ID_KRYSTYA      TRAINER_REPORTER_KINSEY_UNUSED

extern int Vitanum_DialogueTapPressed(void);

static int sPhotographersBattleActive = 0;
static ObjectEvent sPhotographersMapObjects[96];

static const MapObjectAnimCmd sPhotographersExclaimAnim[] = {
    { .movementAction = MOVEMENT_ACTION_EMOTE_EXCLAMATION_MARK, .count = 1 },
    { .movementAction = MOVEMENT_ACTION_END, .count = 0 }
};

typedef struct {
    int state;
    int page;
    int talkedToKrystya;
    int battleResult;
    int timer;
    int msgOpen;
    Window window;
    String *string;
    u8 printerID;
    SysTask *patrickAnim;
    SysTask *krystyaAnim;
} PhotographersTaskEnv;

static int PhotoAdvancePressed(void)
{
    return ((gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) != 0)
        || (Vitanum_DialogueTapPressed() != 0);
}

static u16 PhotoGetState(SaveData *saveData)
{
    if (!saveData) return 0;
    VarsFlags *vf = SaveData_GetVarsFlags(saveData);
    if (!vf) return 0;
    u16 *v = VarsFlags_GetVarAddress(vf, VITANUM_VAR_PHOTOGRAPHERS_STATE);
    return v ? *v : 0;
}

static void PhotoSetState(SaveData *saveData, u16 val)
{
    if (!saveData) return;
    VarsFlags *vf = SaveData_GetVarsFlags(saveData);
    if (!vf) return;
    u16 *v = VarsFlags_GetVarAddress(vf, VITANUM_VAR_PHOTOGRAPHERS_STATE);
    if (v) *v = val;
}

static void PhotoOpenMsgString(PhotographersTaskEnv *env, FieldSystem *f, String *msg)
{
    Options *opts = SaveData_GetOptions(f->saveData);
    if (env->string) {
        String_Free(env->string);
        env->string = NULL;
    }
    env->string = msg;
    if (!env->msgOpen) {
        FieldMessage_AddWindow(f->bgConfig, &env->window, BG_LAYER_MAIN_3);
        FieldMessage_DrawWindow(&env->window, opts);
        env->msgOpen = 1;
    } else {
        Window_FillTilemap(&env->window, PIXEL_FILL(15));
    }
    env->printerID = FieldMessage_Print(&env->window, env->string, opts, TRUE);
}

static void PhotoOpenMsg(PhotographersTaskEnv *env, FieldSystem *f, const char *text)
{
    String *s = String_Init(256, HEAP_ID_FIELD2);
    CopyAsciiToString(s, text);
    PhotoOpenMsgString(env, f, s);
}

static void PhotoOpenEggReceivedMsg(PhotographersTaskEnv *env, FieldSystem *f)
{
    TrainerInfo *ti = SaveData_GetTrainerInfo(f->saveData);
    String *msg = String_Init(256, HEAP_ID_FIELD2);
    if (ti) {
        String *pname = TrainerInfo_NameNewString(ti, HEAP_ID_FIELD2);
        if (pname) {
            String_Copy(msg, pname);
            String_Free(pname);
        } else {
            CopyAsciiToString(msg, "You");
        }
    } else {
        CopyAsciiToString(msg, "You");
    }
    String *suffix = String_Init(128, HEAP_ID_FIELD2);
    CopyAsciiToString(suffix, " received the Egg\nfrom Patrick!");
    String_Concat(msg, suffix);
    String_Free(suffix);
    PhotoOpenMsgString(env, f, msg);
}

static void PhotoCloseMsg(PhotographersTaskEnv *env)
{
    if (env->msgOpen) {
        Window_EraseMessageBox(&env->window, FALSE);
        Window_Remove(&env->window);
        env->msgOpen = 0;
    }
    if (env->string) {
        String_Free(env->string);
        env->string = NULL;
    }
}

static void PhotoFacePlayer(FieldSystem *f, MapObject *obj)
{
    if (!f || !f->playerAvatar || !obj) return;
    int px = PlayerAvatar_GetXPos(f->playerAvatar);
    int pz = PlayerAvatar_GetZPos(f->playerAvatar);
    int nx = MapObject_GetX(obj);
    int nz = MapObject_GetZ(obj);
    int dx = px - nx;
    int dz = pz - nz;
    int dir = DIR_SOUTH;
    if ((dz < 0 ? -dz : dz) >= (dx < 0 ? -dx : dx)) {
        dir = (dz < 0) ? DIR_NORTH : DIR_SOUTH;
    } else {
        dir = (dx < 0) ? DIR_WEST : DIR_EAST;
    }
    ov5_021ECDFC(obj, dir);
}

static void PhotoFaceBothTowardPlayer(FieldSystem *f)
{
    if (!f || !f->mapObjMan) return;
    MapObject *pObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, PHOTOGRAPHERS_PATRICK_LOCAL_ID);
    MapObject *kObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, PHOTOGRAPHERS_KRYSTYA_LOCAL_ID);
    if (pObj) PhotoFacePlayer(f, pObj);
    if (kObj) PhotoFacePlayer(f, kObj);
}

static int PhotoComputeScaledBaseLevel(SaveData *saveData)
{
    int maxLv = 68;
    Party *party = saveData ? SaveData_GetParty(saveData) : NULL;
    if (party) {
        int n = Party_GetCurrentCount(party);
        for (int i = 0; i < n; ++i) {
            Pokemon *m = Party_GetPokemonBySlotIndex(party, i);
            if (!m || Pokemon_GetValue(m, MON_DATA_IS_EGG, NULL)) continue;
            int lv = (int)Pokemon_GetValue(m, MON_DATA_LEVEL, NULL);
            if (lv > maxLv) maxLv = lv;
        }
    }
    if (maxLv < 68) maxLv = 68;
    if (maxLv > 88) maxLv = 88;
    return maxLv;
}

static int PhotoGiveHoothootEgg(FieldSystem *f)
{
    if (!f || !f->saveData) return 0;
    Party *party = SaveData_GetParty(f->saveData);
    TrainerInfo *trainer = SaveData_GetTrainerInfo(f->saveData);
    if (!party || !trainer) return 0;
    if (Party_GetCurrentCount(party) >= MAX_PARTY_SIZE) return 0;

    Pokemon *egg = Pokemon_New(HEAP_ID_FIELD2);
    if (!egg) return 0;
    Pokemon_Init(egg);
    int metLoc = (int)MapHeader_GetMapLabelTextID(MAP_HEADER_ROUTE_217);
    Egg_CreateEgg(egg, SPECIES_HOOTHOOT, 1, trainer, 3, metLoc);
    Party_AddPokemon(party, egg);
    Heap_Free(egg);
    return 1;
}

static const char *const sPhotoPreBattleLines[] = {
    "Patrick: HEY YOU!",
    "Patrick: What do you think you're\ndoing?! You scared off that owl...",
    "Patrick: See, we're photographers\nfrom the North.",
    "Patrick: We traveled all the way here\nto photograph rare Pok\xC3\xA9mon.",
    "Krystya: But you just had to walk\nover and rudely scare our subject...",
    "Patrick: I know... We'll battle you!\nI'm Patrick.",
    "Krystya: And I'm Krystya.",
    "Patrick: And we'll teach you what\nhappens if you mess with photographers!",
};

static const char *const sPhotoWinLines[] = {
    "Krystya: You win. We're better at\nphotography than Pok\xC3\xA9mon battles...",
    "Patrick: Here, take this random Egg\nI found and then get lost.",
};

static FieldBattleDTO *BuildPhotographersBattleDTO(FieldSystem *fieldSystem)
{
    RadarChain_Clear(fieldSystem->chain);
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_TAG_DOUBLES);
    FieldBattleDTO_Init(dto, fieldSystem);

    dto->background = BACKGROUND_SNOW;
    dto->terrain    = TERRAIN_SNOW;
    dto->trainerIDs[BATTLER_ENEMY_1]  = PHOTOGRAPHERS_TRAINER_ID_PATRICK;
    dto->trainerIDs[BATTLER_ENEMY_2]  = PHOTOGRAPHERS_TRAINER_ID_KRYSTYA;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    const u8 baseLv = (u8)PhotoComputeScaledBaseLevel(fieldSystem->saveData);

    /* Patrick (BATTLER_ENEMY_1): Empoleon, Armaldo, Tyranitar */
    Trainer *trP = &dto->trainer[BATTLER_ENEMY_1];
    memset(trP, 0, sizeof(*trP));
    trP->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    trP->header.trainerType = TRAINER_CLASS_CAMERAMAN;
    trP->header.sprite      = TRAINER_CLASS_CAMERAMAN;
    trP->header.partySize   = 3;
    trP->header.items[0]    = ITEM_FULL_RESTORE;
    trP->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT | AI_FLAG_TAG_STRATEGY;
    trP->header.battleType  = BATTLE_TYPE_DOUBLES;
    AsciiToCharCodes("Patrick", trP->name, TRAINER_NAME_LEN + 1);

    const CompetitiveMonSpec patrickTeam[3] = {
        { .species = SPECIES_EMPOLEON, .level = (u8)(baseLv + 2), .nature = NATURE_MODEST,
          .ability = ABILITY_TORRENT, .item = ITEM_LEFTOVERS,
          .evs = { 252, 0, 0, 4, 252, 0 },
          .moves = { MOVE_HYDRO_PUMP, MOVE_ICE_BEAM, MOVE_FLASH_CANNON, MOVE_GRASS_KNOT }, .nickname = NULL },
        { .species = SPECIES_ARMALDO, .level = baseLv, .nature = NATURE_ADAMANT,
          .ability = ABILITY_BATTLE_ARMOR, .item = ITEM_SCOPE_LENS,
          .evs = { 252, 252, 4, 0, 0, 0 },
          .moves = { MOVE_X_SCISSOR, MOVE_STONE_EDGE, MOVE_EARTHQUAKE, MOVE_AQUA_JET }, .nickname = NULL },
        { .species = SPECIES_TYRANITAR, .level = (u8)(baseLv + 1), .nature = NATURE_ADAMANT,
          .ability = ABILITY_SAND_STREAM, .item = ITEM_PASSHO_BERRY,
          .evs = { 252, 252, 0, 4, 0, 0 },
          .moves = { MOVE_CRUNCH, MOVE_STONE_EDGE, MOVE_EARTHQUAKE, MOVE_ICE_PUNCH }, .nickname = NULL },
    };

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    for (int i = 0; i < 3; ++i) {
        PopulateCompetitiveMon(mon, &patrickTeam[i], 0x50415400u + (u32)i * 0x1021u);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    }

    /* Krystya (BATTLER_ENEMY_2): Gengar, Cubone (Thick Club), Gyarados */
    Trainer *trK = &dto->trainer[BATTLER_ENEMY_2];
    memset(trK, 0, sizeof(*trK));
    trK->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    trK->header.trainerType = TRAINER_CLASS_ACE_TRAINER_SNOW_FEMALE;
    trK->header.sprite      = TRAINER_CLASS_ACE_TRAINER_SNOW_FEMALE;
    trK->header.partySize   = 3;
    trK->header.items[0]    = ITEM_FULL_RESTORE;
    trK->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT | AI_FLAG_TAG_STRATEGY;
    trK->header.battleType  = BATTLE_TYPE_DOUBLES;
    AsciiToCharCodes("Krystya", trK->name, TRAINER_NAME_LEN + 1);

    const CompetitiveMonSpec krystyaTeam[3] = {
        { .species = SPECIES_GENGAR, .level = (u8)(baseLv + 1), .nature = NATURE_TIMID,
          .ability = ABILITY_LEVITATE, .item = ITEM_FOCUS_SASH,
          .evs = { 4, 0, 0, 252, 252, 0 },
          .moves = { MOVE_SHADOW_BALL, MOVE_SLUDGE_BOMB, MOVE_THUNDERBOLT, MOVE_ENERGY_BALL }, .nickname = NULL },
        { .species = SPECIES_CUBONE, .level = baseLv, .nature = NATURE_ADAMANT,
          .ability = ABILITY_ROCK_HEAD, .item = ITEM_THICK_CLUB,
          .evs = { 252, 252, 4, 0, 0, 0 },
          .moves = { MOVE_BONEMERANG, MOVE_DOUBLE_EDGE, MOVE_ROCK_SLIDE, MOVE_BRICK_BREAK }, .nickname = NULL },
        { .species = SPECIES_GYARADOS, .level = (u8)(baseLv + 2), .nature = NATURE_JOLLY,
          .ability = ABILITY_INTIMIDATE, .item = ITEM_WACAN_BERRY,
          .evs = { 4, 252, 0, 252, 0, 0 },
          .moves = { MOVE_WATERFALL, MOVE_ICE_FANG, MOVE_EARTHQUAKE, MOVE_DRAGON_DANCE }, .nickname = NULL },
    };

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_2], MAX_PARTY_SIZE);
    for (int i = 0; i < 3; ++i) {
        PopulateCompetitiveMon(mon, &krystyaTeam[i], 0x4B525900u + (u32)i * 0x2041u);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_2], mon);
    }
    Heap_Free(mon);

    return dto;
}

static BOOL FieldTask_PhotographersEncounter(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    PhotographersTaskEnv *env = FieldTask_GetEnv(task);
    const int preCount = (int)(sizeof(sPhotoPreBattleLines) / sizeof(sPhotoPreBattleLines[0]));
    const int winCount = (int)(sizeof(sPhotoWinLines) / sizeof(sPhotoWinLines[0]));

    switch (env->state) {
    case 0: {
        u16 st = PhotoGetState(f->saveData);
        PhotoFaceBothTowardPlayer(f);

        /* Already beat them and claimed the Egg */
        if ((st & PHOTOGRAPHERS_BIT_BEATEN) && (st & PHOTOGRAPHERS_BIT_EGG_CLAIMED)) {
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            if (env->talkedToKrystya) {
                PhotoOpenMsg(env, f,
                    "Krystya: Take good care of that Egg!\nWe're staying till we get our shot.");
            } else {
                PhotoOpenMsg(env, f,
                    "Patrick: Shh! Keep it down-I think\nthat owl Pok\xC3\xA9mon is coming back...");
            }
            env->state = 30;
            break;
        }

        /* Already beat them, waiting for player to free a party slot */
        if (st & PHOTOGRAPHERS_BIT_BEATEN) {
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            Party *party = SaveData_GetParty(f->saveData);
            if (party && Party_GetCurrentCount(party) < MAX_PARTY_SIZE) {
                PhotoOpenMsg(env, f,
                    "Patrick: Made room? Good. Here, take\nthis random Egg I found and get lost.");
                env->state = 20;
            } else {
                PhotoOpenMsg(env, f,
                    "Patrick: Still got a full party?\nFree up a spot and come back for it.");
                env->state = 30;
            }
            break;
        }

        /* First encounter: exclamation mark emote on both NPCs */
        MapObject *pObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, PHOTOGRAPHERS_PATRICK_LOCAL_ID);
        MapObject *kObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, PHOTOGRAPHERS_KRYSTYA_LOCAL_ID);
        env->patrickAnim = pObj ? MapObject_StartAnimation(pObj, sPhotographersExclaimAnim) : NULL;
        env->krystyaAnim = kObj ? MapObject_StartAnimation(kObj, sPhotographersExclaimAnim) : NULL;
        env->timer = 0;
        env->state = 1;
        break;
    }

    case 1: {
        env->timer++;
        int pDone = (!env->patrickAnim) || MapObject_HasAnimationEnded(env->patrickAnim);
        int kDone = (!env->krystyaAnim) || MapObject_HasAnimationEnded(env->krystyaAnim);
        if ((pDone && kDone) || env->timer >= 45) {
            if (env->patrickAnim) { MapObject_FinishAnimation(env->patrickAnim); env->patrickAnim = NULL; }
            if (env->krystyaAnim) { MapObject_FinishAnimation(env->krystyaAnim); env->krystyaAnim = NULL; }
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);

            if (CountAblePlayerMons(f->saveData) < 2) {
                PhotoOpenMsg(env, f,
                    "Patrick: HEY YOU! ...Wait, you only\nhave one Pok\xC3\xA9mon ready to battle?");
                env->state = 28;
                break;
            }

            env->page = 0;
            PhotoOpenMsg(env, f, sPhotoPreBattleLines[0]);
            env->state = 2;
        }
        break;
    }

    case 2:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 3;
        }
        break;

    case 3:
        if (PhotoAdvancePressed()) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < preCount) {
                PhotoOpenMsg(env, f, sPhotoPreBattleLines[env->page]);
                env->state = 2;
            } else {
                PhotoCloseMsg(env);
                env->state = 4;
            }
        }
        break;

    case 4: {
        sPhotographersBattleActive = 1;
        FieldBattleDTO *dto = BuildPhotographersBattleDTO(f);
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 5;
        Encounter_NewCustom(task, dto, EncEffects_CutInEffect(dto), EncEffects_BGM(dto), &env->battleResult);
        return FALSE;
    }

    case 5:
        sPhotographersBattleActive = 0;
        if (CheckPlayerWonBattle(env->battleResult)) {
            u16 st = PhotoGetState(f->saveData);
            PhotoSetState(f->saveData, (u16)(st | PHOTOGRAPHERS_BIT_BEATEN));
            PhotoFaceBothTowardPlayer(f);
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            env->page = 0;
            PhotoOpenMsg(env, f, sPhotoWinLines[0]);
            env->state = 6;
        } else {
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;

    case 6:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 7;
        }
        break;

    case 7:
        if (PhotoAdvancePressed()) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < winCount) {
                PhotoOpenMsg(env, f, sPhotoWinLines[env->page]);
                env->state = 6;
            } else {
                /* Attempt to hand over the Hoothoot Egg */
                if (PhotoGiveHoothootEgg(f)) {
                    u16 st = PhotoGetState(f->saveData);
                    PhotoSetState(f->saveData, (u16)(st | PHOTOGRAPHERS_BIT_EGG_CLAIMED));
                    Sound_PlayFanfare(SEQ_FANFA4_sseq);
                    PhotoOpenEggReceivedMsg(env, f);
                    env->state = 30;
                } else {
                    PhotoOpenMsg(env, f,
                        "Patrick: ...Oh, your party is full!\nFree up a spot and come back for it.");
                    env->state = 30;
                }
            }
        }
        break;

    /* Delayed Egg claim branch (after freeing up a party slot) */
    case 20:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 21;
        }
        break;

    case 21:
        if (PhotoAdvancePressed()) {
            if (PhotoGiveHoothootEgg(f)) {
                u16 st = PhotoGetState(f->saveData);
                PhotoSetState(f->saveData, (u16)(st | PHOTOGRAPHERS_BIT_EGG_CLAIMED));
                Sound_PlayFanfare(SEQ_FANFA4_sseq);
                PhotoOpenEggReceivedMsg(env, f);
                env->state = 30;
            } else {
                PhotoOpenMsg(env, f,
                    "Patrick: Still got a full party?\nFree up a spot and come back for it.");
                env->state = 30;
            }
        }
        break;

    /* < 2 able Pokemon warning (second line) */
    case 28:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 29;
        }
        break;

    case 29:
        if (PhotoAdvancePressed()) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            PhotoOpenMsg(env, f,
                "Krystya: Come back when you've got\nat least two able Pok\xC3\xA9mon!");
            env->state = 30;
        }
        break;

    /* Wait for final message to finish printing and close */
    case 30:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 31;
        }
        break;

    case 31:
        if (PhotoAdvancePressed()) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            PhotoCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

static int Photographers_IsBattleActive(void)
{
    return sPhotographersBattleActive ? 1 : 0;
}

static int Photographers_BattleClassName(String *dst)
{
    if (!sPhotographersBattleActive || !dst) return 0;
    CopyAsciiToString(dst, "Photographer");
    return 1;
}

static int Photographers_BattleHasMessage(int trainerID, int msgType)
{
    if (!sPhotographersBattleActive) return 0;
    if (msgType == TRMSG_DEFEAT
        && (trainerID == PHOTOGRAPHERS_TRAINER_ID_PATRICK
            || trainerID == PHOTOGRAPHERS_TRAINER_ID_KRYSTYA)) {
        return 1;
    }
    return 0;
}

static int Photographers_BattleLoadMessage(int trainerID, int msgType, String *dst)
{
    if (!sPhotographersBattleActive || !dst || msgType != TRMSG_DEFEAT) return 0;
    if (trainerID == PHOTOGRAPHERS_TRAINER_ID_PATRICK) {
        CopyAsciiToString(dst, "Whoa! You actually beat both of us?!");
        return 1;
    }
    if (trainerID == PHOTOGRAPHERS_TRAINER_ID_KRYSTYA) {
        CopyAsciiToString(dst, "Guess we're better behind a camera...");
        return 1;
    }
    return 0;
}

static void Photographers_InjectMapData(FieldSystem *f)
{
    if (!f || !f->location || !f->mapHeaderData || !f->saveData) return;
    if (f->location->mapHeaderID != MAP_HEADER_ROUTE_217) return;
    if (!SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(f->saveData))) return;

    MapHeaderData *d = f->mapHeaderData;
    int count = (int)d->numObjectEvents;
    if (count > 94) count = 94;
    if (count > 0 && d->objectEvents) {
        memcpy(sPhotographersMapObjects, d->objectEvents, (size_t)count * sizeof(ObjectEvent));
    }

    /* Patrick (Cameraman) */
    ObjectEvent *pat = &sPhotographersMapObjects[count++];
    memset(pat, 0, sizeof(*pat));
    pat->localID      = PHOTOGRAPHERS_PATRICK_LOCAL_ID;
    pat->graphicsID   = OBJ_EVENT_GFX_CAMERAMAN;
    pat->movementType = MOVEMENT_TYPE_LOOK_NORTH;
    pat->trainerType  = 0;
    pat->hiddenFlag   = 0;
    pat->script       = VITANUM_SCRIPT_PHOTOGRAPHERS_PATRICK;
    pat->dir          = DIR_NORTH;
    pat->x            = PHOTOGRAPHERS_PATRICK_X;
    pat->z            = PHOTOGRAPHERS_PATRICK_Z;
    pat->y            = 0;

    /* Krystya (Snowpoint winter girl) */
    ObjectEvent *kry = &sPhotographersMapObjects[count++];
    memset(kry, 0, sizeof(*kry));
    kry->localID      = PHOTOGRAPHERS_KRYSTYA_LOCAL_ID;
    kry->graphicsID   = OBJ_EVENT_GFX_SNOWPOINT_NPC_F;
    kry->movementType = MOVEMENT_TYPE_LOOK_NORTH;
    kry->trainerType  = 0;
    kry->hiddenFlag   = 0;
    kry->script       = VITANUM_SCRIPT_PHOTOGRAPHERS_KRYSTYA;
    kry->dir          = DIR_NORTH;
    kry->x            = PHOTOGRAPHERS_KRYSTYA_X;
    kry->z            = PHOTOGRAPHERS_KRYSTYA_Z;
    kry->y            = 0;

    d->localObjectEvents    = sPhotographersMapObjects;
    d->numLocalObjectEvents = count;
    d->objectEvents         = sPhotographersMapObjects;
    d->numObjectEvents      = count;
    d->objectViewX          = -1;
    d->objectViewZ          = -1;
    d->objectViewRadius     = -1;
}

static int Photographers_HandleScript(FieldSystem *f, unsigned script, void *object)
{
    (void)object;
    if (!f) return 0;
    if (script != VITANUM_SCRIPT_PHOTOGRAPHERS_PATRICK
        && script != VITANUM_SCRIPT_PHOTOGRAPHERS_KRYSTYA) {
        return 0;
    }
    if (FieldSystem_IsRunningTask(f)) return 1;

    PhotographersTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
    if (!env) return 1;
    memset(env, 0, sizeof(*env));
    env->talkedToKrystya = (script == VITANUM_SCRIPT_PHOTOGRAPHERS_KRYSTYA) ? 1 : 0;
    FieldSystem_CreateTask(f, FieldTask_PhotographersEncounter, env);
    return 1;
}
