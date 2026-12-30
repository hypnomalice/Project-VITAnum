/* ============================================================================
 * Project VITAnum — Custom Content & Data-Driven Mod Host
 *
 * - Public / Vanilla Build (VITANUM_HAS_PRIVATE_MOD == 0):
 *     Hosts ONLY the vanilla-safe Platinum modding hooks, official Platinum VS
 *     Dialogue Portraits (dialogue_portrait.inc), and the data-driven external
 *     mod loader (vitanum_mod_loader.inc) scanning ux0:data/VITAnum/mods/.
 * - Local Private Extension (VITANUM_HAS_PRIVATE_MOD == 1):
 *     Automatically includes gitignored local-mods/private/code/ so the
 *     existing local build & Vita deploy pipeline remains 100% unchanged.
 * ============================================================================ */

#include "private_mod_detect.h"

#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/custom_encounters_private.inc"
#else

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/charcode.h"
#include "constants/heap.h"
#include "constants/menu.h"
#include "constants/narc.h"
#include "constants/pokemon.h"
#include "constants/versions.h"
#include "generated/abilities.h"
#include "generated/ai_flags.h"
#include "generated/game_records.h"
#include "generated/genders.h"
#include "generated/items.h"
#include "generated/map_headers.h"
#include "generated/movement_actions.h"
#include "generated/movement_types.h"
#include "generated/moves.h"
#include "generated/natures.h"
#include "generated/object_events_gfx.h"
#include "generated/pokemon_data_params.h"
#include "generated/signpost_commands.h"
#include "generated/species.h"
#include "generated/trainer_classes.h"
#include "generated/trainer_message_types.h"
#include "generated/trainers.h"

#include "bag.h"
#include "bg_window.h"
#include "enc_effects.h"
#include "encounter.h"
#include "field/field_system.h"
#include "field/field_system_sub2_t.h"
#include "field_battle_data_transfer.h"
#include "field_bgm.h"
#include "field_map_change.h"
#include "field_message.h"
#include "field_overworld_state.h"
#include "field_task.h"
#include "field_transition.h"
#include "font.h"
#include "game_options.h"
#include "game_records.h"
#include "heap.h"
#include "item_use_pokemon.h"
#include "location.h"
#include "map_header.h"
#include "map_header_data.h"
#include "map_object.h"
#include "menu.h"
#include "message.h"
#include "overlay005/map_name_popup.h"
#include "overlay005/ov5_021ECC20.h"
#include "party.h"
#include "player_avatar.h"
#include "pokemon.h"
#include "pokeradar.h"
#include "render_window.h"
#include "savedata.h"
#include "sound.h"
#include "sound_playback.h"
#include "string_gf.h"
#include "system.h"
#include "system_flags.h"
#include "trainer_info.h"
#include "vars_flags.h"

#include "custom_bgm.h"
#include "vitanum_mod_loader.h"

/* Vanilla Platinum NARC member IDs used as reusable donor slots by external mods. */
#define TRFGRA_CYNTHIA_TILES        580
#define TRFGRA_CYNTHIA_PAL          581
#define TRFGRA_CYNTHIA_SCAN         582
#define TRFGRA_CYNTHIA_CELLS        583
#define ENCEFF_CYNTHIA_BANNER_PAL   20
#define ENCEFF_CYNTHIA_MUGSHOT_PAL  76
#define ENCEFF_CYNTHIA_MUGSHOT_GFX  77
#define MMODEL_CYNTHIA_NSBTX        129
#define MMODEL_SOCIALITE_NSBTX      17
#define MMODEL_LADY_NSBTX           16

/* Shared runtime state for generic mod FieldTasks. */
typedef struct {
    int state;
    int page;
    int battleResult;
    int isRematch;
    int auxMode;
    int portraitId;
    int auxFlags;
    u8 printerID;
    int msgOpen;
    Window window;
    String *string;
    MapObject *npcObj;
    Menu *yesNoMenu;
} CustomEncounterTaskEnv;

typedef struct {
    u16 species;
    u8 level;
    u8 nature;
    u16 ability;
    u16 item;
    u8 evs[6];
    u16 moves[4];
    const char *nickname;
} CompetitiveMonSpec;

static const WindowTemplate sCustomYesNoTemplate = {
    .bgLayer = BG_LAYER_MAIN_3,
    .tilemapLeft = 25,
    .tilemapTop = 13,
    .width = 6,
    .height = 4,
    .palette = 13,
    .baseTile = BASE_TILE_YES_NO_MENU,
};

/* Forward declarations for data-driven external mod loader (defined in vitanum_mod_loader.inc). */
static int VMod_NarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize);
static u16 VMod_FieldBGM(int mapHeaderID);
static int VMod_WeatherOverride(int mapHeaderID, int weather);
static const char *VMod_FindStringOverride(int narcID, u32 bankID, u32 entryID);
static int VMod_HasActiveTrainer(void);
static int VMod_CurMapHeader(void);
static u32 VMod_MapLabelTextID(int mapHeaderID);
static const char *VMod_FindLocationName(u32 location);
static int VMod_BattleClassName(String *dst);
static int VMod_BattleTrainerName(String *dst);
static int VMod_BattleHasMessage(int msgType);
static int VMod_BattleLoadMessage(int msgType, String *dst);
static void VMod_InjectMapData(FieldSystem *f);
static int VMod_HandleScript(FieldSystem *f, unsigned script, void *object);

int Vitanum_CustomContentEnabled(void) { return 0; }
void Vitanum_SetCustomContentEnabled(int enabled) { (void)enabled; }
void Vitanum_CustomEnc_PrepareDevBossWarp(int mode) { (void)mode; }
void Vitanum_Ext_PrepareRealmWarp(int realm) { (void)realm; }
int Vitanum_CustomEnc_HasExtraCase(void *saveDataPtr) { (void)saveDataPtr; return 0; }
int Vitanum_CustomEnc_HasExtraCaseActive(void) { return 0; }
uint32_t Vitanum_CustomEnc_GetExtraCaseStatusMask(unsigned *outRev) { if (outRev) *outRev = 1u; return 0u; }
uint32_t Vitanum_CustomEnc_GetExtraCaseMask(unsigned *outRev) { if (outRev) *outRev = 1u; return 0u; }
int Vitanum_CustomEnc_GetExtraCaseIcons(const u8 **outData, u32 *outSize) { (void)outData; (void)outSize; return 0; }
void Vitanum_CustomEnc_GetExtraCaseLabels(const char **outTitle, const char **outSubHeader) { (void)outTitle; (void)outSubHeader; }
int Vitanum_Ext_TryStartPostCredits(FieldTask *task, int fromRunningField) { (void)task; (void)fromRunningField; return 0; }
void Vitanum_Ext_LaunchPostCreditsFromField(FieldSystem *f) { (void)f; }
void Vitanum_OnBattleReturnBeforeFadeIn(void *fieldPtr, int resultMask) { (void)fieldPtr; (void)resultMask; }
void Vitanum_Ext_FieldTick(void *fieldPtr) { (void)fieldPtr; }
void Vitanum_CustomEnc_NotifyArceusCleared(void *saveDataPtr) { (void)saveDataPtr; }
void Vitanum_CustomEnc_NotifyHeatranCaught(void *saveDataPtr) { (void)saveDataPtr; }
int Vitanum_CaptureDemoEnabled(void) { return 0; }
const Location *Vitanum_CaptureDemoContinue(void *field) { (void)field; return NULL; }
void Vitanum_CaptureDemoFieldTick(void *fieldPtr) { (void)fieldPtr; }
unsigned Vitanum_CaptureDemoButtons(unsigned physical) { return physical; }
void Vitanum_CaptureDemoRecordAudio(const int16_t *stereoInterleaved, int numFrames) { (void)stereoInterleaved; (void)numFrames; }
int Vitanum_CaptureDemoShouldCaptureFrame(void) { return 0; }
void Vitanum_CaptureDemoRecordFrame(const u8 *rgba960x544) { (void)rgba960x544; }
int Vitanum_DistWorld_ExtActive(FieldSystem *fieldSystem) { (void)fieldSystem; return 0; }
int Vitanum_DistWorld_LaunchReturnToTurnback(FieldSystem *fieldSystem) { (void)fieldSystem; return 0; }
void Vitanum_Ext_LaunchAltWarpFromField(FieldSystem *fieldSystem) { (void)fieldSystem; }
int Vitanum_CustomMon_WriteName(String *dst, int species, int form, int withArticle) { (void)dst; (void)species; (void)form; (void)withArticle; return 0; }
int Vitanum_CustomMon_WriteShortName(String *dst, BoxPokemon *boxMon) { (void)dst; (void)boxMon; return 0; }
int Vitanum_CustomKeyItem_CanUse(u16 item) { (void)item; return 0; }
int Vitanum_CustomKeyItem_UseInBag(SaveData *saveData, u16 item, String *outMsg) { (void)saveData; (void)item; (void)outMsg; return 0; }
int Vitanum_CustomKeyItem_UseInField(FieldSystem *fieldSystem, u16 item) { (void)fieldSystem; (void)item; return 0; }

/* Official Platinum VS Dialogue Portraits (vanilla QoL feature). */
#include "dialogue_portrait.inc"

/* Generic UTF-8 -> Platinum charcode_t conversion helper for external mod strings. */
static void AsciiToCharCodes(const char *src, charcode_t *dst, size_t maxChars)
{
    size_t out = 0;
    const unsigned char *p = (const unsigned char *)src;
    while (*p && out + 1 < maxChars) {
        charcode_t ch = CHAR_SPACE;
        if (p[0] == 0xC3 && p[1] == 0xA9) {
            ch = CHAR_e_ACUTE; p += 2;
        } else if (p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0xA6) {
            ch = CHAR_ELLIPSIS; p += 3;
        } else if (p[0] == 0xE2 && p[1] == 0x80 && (p[2] == 0x94 || p[2] == 0x93)) {
            ch = CHAR_MINUS; p += 3;
        } else {
            char c = (char)(*p++);
            if (c >= 'A' && c <= 'Z') ch = (charcode_t)(CHAR_A + (c - 'A'));
            else if (c >= 'a' && c <= 'z') ch = (charcode_t)(CHAR_a + (c - 'a'));
            else if (c >= '0' && c <= '9') ch = (charcode_t)(CHAR_0 + (c - '0'));
            else switch (c) {
                case '\n': ch = CHAR_CR; break;
                case ' ':  ch = CHAR_SPACE; break;
                case '.':  ch = CHAR_PERIOD; break;
                case ',':  ch = CHAR_COMMA; break;
                case '!':  ch = CHAR_EXCLAMATION; break;
                case '?':  ch = CHAR_QUESTION; break;
                case ':':  ch = CHAR_COLON; break;
                case ';':  ch = CHAR_SEMICOLON; break;
                case '-':  ch = CHAR_MINUS; break;
                case '+':  ch = CHAR_PLUS; break;
                case '*':  ch = CHAR_ASTERISK; break;
                case '#':  ch = CHAR_HASH; break;
                case '&':  ch = CHAR_AMPERSAND; break;
                case '_':  ch = CHAR_UNDERSCORE; break;
                case '>':  ch = CHAR_DOUBLE_PAREN_CLOSE; break;
                case '<':  ch = CHAR_DOUBLE_PAREN_OPEN; break;
                case '\'': ch = CHAR_SINGLE_QUOTE_CLOSE; break;
                case '"':  ch = CHAR_DOUBLE_QUOTE_CLOSE; break;
                case '(':  ch = CHAR_PAREN_OPEN; break;
                case ')':  ch = CHAR_PAREN_CLOSE; break;
                case '/':  ch = CHAR_SLASH; break;
                case '~':  ch = CHAR_TILDE; break;
                default:   ch = CHAR_SPACE; break;
            }
        }
        dst[out++] = ch;
    }
    dst[out] = CHAR_EOS;
}

static void CopyAsciiToString(String *dst, const char *ascii)
{
    if (!dst || dst->maxSize < 2) return;
    charcode_t buf[256];
    size_t cap = (size_t)dst->maxSize;
    if (cap > sizeof(buf) / sizeof(buf[0])) cap = sizeof(buf) / sizeof(buf[0]);
    AsciiToCharCodes(ascii, buf, cap);
    String_CopyChars(dst, buf);
}

static int OppositeDir(int dir)
{
    switch (dir) {
    case DIR_NORTH: return DIR_SOUTH;
    case DIR_SOUTH: return DIR_NORTH;
    case DIR_WEST:  return DIR_EAST;
    case DIR_EAST:  return DIR_WEST;
    default:        return DIR_SOUTH;
    }
}

extern void Encounter_NewCustom(FieldTask *task, FieldBattleDTO *dto, int effect, int bgm, int *winFlag);

static int CountAblePlayerMons(SaveData *saveData)
{
    if (!saveData) return 0;
    Party *party = SaveData_GetParty(saveData);
    if (!party) return 0;
    int n = Party_GetCurrentCount(party);
    int able = 0;
    for (int i = 0; i < n; ++i) {
        Pokemon *m = Party_GetPokemonBySlotIndex(party, i);
        if (m && !Pokemon_GetValue(m, MON_DATA_IS_EGG, NULL)
            && Pokemon_GetValue(m, MON_DATA_HP, NULL) > 0) {
            able++;
        }
    }
    return able;
}

static void PopulateCompetitiveMon(Pokemon *mon, const CompetitiveMonSpec *sp, u32 pidBase)
{
    u32 pid = pidBase;
    for (u32 step = 0; step < 50; ++step) {
        if ((pid % 25u) == sp->nature) break;
        pid++;
    }
    Pokemon_InitWith(mon, sp->species, sp->level, 31, TRUE, pid, OTID_NOT_SHINY, 0);
    if (sp->ability != 0) {
        u8 ab = (u8)sp->ability;
        Pokemon_SetValue(mon, MON_DATA_ABILITY, &ab);
    }
    if (sp->item != ITEM_NONE) {
        u16 it = sp->item;
        Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &it);
    }
    static const enum PokemonDataParam kEvParams[6] = {
        MON_DATA_HP_EV, MON_DATA_ATK_EV, MON_DATA_DEF_EV,
        MON_DATA_SPEED_EV, MON_DATA_SPATK_EV, MON_DATA_SPDEF_EV,
    };
    for (int e = 0; e < 6; ++e) {
        u8 ev = sp->evs[e];
        Pokemon_SetValue(mon, kEvParams[e], &ev);
    }
    for (int m = 0; m < 4; ++m) {
        if (sp->moves[m] != MOVE_NONE) {
            Pokemon_SetMoveSlot(mon, sp->moves[m], m);
        }
    }
    if (sp->nickname && sp->nickname[0]) {
        charcode_t nick[12];
        AsciiToCharCodes(sp->nickname, nick, sizeof(nick) / sizeof(nick[0]));
        Pokemon_SetValue(mon, MON_DATA_NICKNAME, nick);
        u8 hasNick = 1;
        Pokemon_SetValue(mon, MON_DATA_HAS_NICKNAME, &hasNick);
    }
    Pokemon_CalcLevelAndStats(mon);
}

static void CustomOpenMsg(CustomEncounterTaskEnv *env, FieldSystem *f, const char *text)
{
    Options *opts = SaveData_GetOptions(f->saveData);
    if (env->string) {
        String_Free(env->string);
        env->string = NULL;
    }
    env->string = String_Init(256, HEAP_ID_FIELD2);
    CopyAsciiToString(env->string, text);
    if (!env->msgOpen) {
        FieldMessage_AddWindow(f->bgConfig, &env->window, BG_LAYER_MAIN_3);
        FieldMessage_DrawWindow(&env->window, opts);
        env->msgOpen = 1;
    } else {
        Window_FillTilemap(&env->window, PIXEL_FILL(15));
    }
    env->printerID = FieldMessage_Print(&env->window, env->string, opts, TRUE);
}

static void CustomCloseMsg(CustomEncounterTaskEnv *env)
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

static Menu *CustomOpenYesNoMenu(FieldSystem *f)
{
    LoadStandardWindowGraphics(f->bgConfig, BG_LAYER_MAIN_3,
        BASE_TILE_STANDARD_WINDOW_FRAME, 11, STANDARD_WINDOW_SYSTEM, HEAP_ID_FIELD2);
    return Menu_MakeYesNoChoice(f->bgConfig, &sCustomYesNoTemplate,
        BASE_TILE_STANDARD_WINDOW_FRAME, 11, HEAP_ID_FIELD2);
}

/* Data-driven external mod loader (ux0:data/VITAnum/mods/<pack>/). */
#include "vitanum_mod_loader.inc"

/* Vanilla-integrated post-game Route 217 Photographers (Patrick & Krystya). */
#include "photographers_encounter.inc"

/* Public engine hook surface wired cleanly to vitanum_mod_loader. */
int Vitanum_CustomWeatherOverride(int weather)
{
    return VMod_WeatherOverride(VMod_CurMapHeader(), weather);
}

int Vitanum_CustomBattle_IsZero(void)
{
    if (Photographers_IsBattleActive()) return 1;
    return VMod_HasActiveTrainer();
}

u16 Vitanum_CustomFieldBGM(int mapHeaderID)
{
    return VMod_FieldBGM(mapHeaderID);
}

int Vitanum_CustomNarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize)
{
    extern int Vitanum_DevRoomNarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize);
    if (Vitanum_DevRoomNarcOverride(narcID, memberIndex, outData, outSize)) return 1;
    return VMod_NarcOverride(narcID, memberIndex, outData, outSize);
}

int Vitanum_IsCustomMetLocation(u32 location)
{
    return VMod_FindLocationName(location) != NULL;
}

int Vitanum_CustomMetLocation(u32 location, String *dst)
{
    const char *name = VMod_FindLocationName(location);
    if (!name || !dst) return 0;
    CopyAsciiToString(dst, name);
    return 1;
}

u32 Vitanum_CustomMapLabelTextID(int mapHeaderID)
{
    return VMod_MapLabelTextID(mapHeaderID);
}

int Vitanum_CustomMessageOverride(int narcID, u32 bankID, u32 entryID, String *dst)
{
    const char *modStr = VMod_FindStringOverride(narcID, bankID, entryID);
    if (modStr && dst) {
        CopyAsciiToString(dst, modStr);
        return 1;
    }
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_LOCATION_NAMES) {
        const char *modLoc = VMod_FindLocationName(entryID);
        if (modLoc && dst) {
            CopyAsciiToString(dst, modLoc);
            return 1;
        }
    }
    return 0;
}

String *Vitanum_CustomMessageNew(int narcID, u32 bankID, u32 entryID, u32 heapID)
{
    const char *modStr = VMod_FindStringOverride(narcID, bankID, entryID);
    if (modStr) {
        u32 cap = (u32)strlen(modStr) + 8;
        if (cap < 32) cap = 32;
        String *s = String_Init(cap, (enum HeapID)heapID);
        if (s) { CopyAsciiToString(s, modStr); return s; }
    }
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_LOCATION_NAMES) {
        const char *modLoc = VMod_FindLocationName(entryID);
        if (modLoc) {
            String *s = String_Init(48, (enum HeapID)heapID);
            if (s) { CopyAsciiToString(s, modLoc); return s; }
        }
    }
    return NULL;
}

int Vitanum_CustomBattle_ClassNameOverride(String *dst)
{
    if (Photographers_BattleClassName(dst)) return 1;
    return VMod_BattleClassName(dst);
}

int Vitanum_CustomBattle_TrainerNameOverride(String *dst)
{
    if (Photographers_IsBattleActive()) return 0;
    return VMod_BattleTrainerName(dst);
}

int Vitanum_CustomBattle_HasMessage(int trainerID, int msgType)
{
    if (Photographers_BattleHasMessage(trainerID, msgType)) return 1;
    return VMod_BattleHasMessage(msgType);
}

int Vitanum_CustomBattle_LoadMessage(int trainerID, int msgType, String *dst)
{
    if (Photographers_BattleLoadMessage(trainerID, msgType, dst)) return 1;
    return VMod_BattleLoadMessage(msgType, dst);
}

void Vitanum_CustomMapData(void *fieldPtr)
{
    Vitanum_DialoguePortrait_Clear();
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f || !f->location || !f->mapHeaderData) return;
    Photographers_InjectMapData(f);
    VMod_InjectMapData(f);
}

int Vitanum_CustomScript(void *fieldPtr, unsigned script, void *object)
{
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f) return 0;
    if (Photographers_HandleScript(f, script, object)) return 1;
    return VMod_HandleScript(f, script, object);
}

u8 Vitanum_CustomMon_MaxForm(u16 species) { (void)species; return 0; }
int Vitanum_CustomMon_GetSpriteOverride(u16 species, u8 form, u8 face, u8 shiny, u16 *outNarcID, u16 *outChar, u16 *outPal)
{
    (void)species; (void)form; (void)face; (void)shiny;
    (void)outNarcID; (void)outChar; (void)outPal;
    return 0;
}
int Vitanum_CustomMon_GetPersonalIndex(int species, int form) { (void)species; (void)form; return 0; }
int Vitanum_CustomMon_GetIconIndex(u32 species, u32 form, u8 *outPalIdx)
{
    (void)species; (void)form; (void)outPalIdx;
    return 0;
}

#endif /* VITANUM_HAS_PRIVATE_MOD */
