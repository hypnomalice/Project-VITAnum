#include <nitro.h>
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>

#include "constants/charcode.h"
#include "constants/field_base_tiles.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "constants/species.h"
#include "generated/badges.h"
#include "generated/map_headers.h"
#include "generated/pal_park_land_area.h"
#include "inlines.h"
#include "math_util.h"

#include "field/field_system.h"
#include "bag.h"
#include "bg_window.h"
#include "field_message.h"
#include "field_move_tasks.h"
#include "field_task.h"
#include "heap.h"
#include "item.h"
#include "map_object.h"
#include "menu.h"
#include "mods/runtime.h"
#include "party.h"
#include "pokemon.h"
#include "render_window.h"
#include "save_player.h"
#include "sound_playback.h"
#include "special_encounter.h"
#include "string_gf.h"
#include "string_template.h"
#include "system.h"
#include "trainer_info.h"

#include "first_run_settings.h"

static BOOL IsUpperChar(charcode_t c)
{
    return (c >= CHAR_A && c <= CHAR_Z) || (c >= CHAR_WIDE_A && c <= CHAR_WIDE_Z);
}

static BOOL IsLowerChar(charcode_t c)
{
    return (c >= CHAR_a && c <= CHAR_z) || (c >= CHAR_WIDE_a && c <= CHAR_WIDE_z);
}

static charcode_t ToLowerChar(charcode_t c)
{
    if (c >= CHAR_A && c <= CHAR_Z) {
        return (charcode_t)(CHAR_a + (c - CHAR_A));
    }
    if (c >= CHAR_WIDE_A && c <= CHAR_WIDE_Z) {
        return (charcode_t)(CHAR_WIDE_a + (c - CHAR_WIDE_A));
    }
    return c;
}

void Vitanum_QoL_DecapString(String *str)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_DECAP_BATTLE_NAMES) || str == NULL) {
        return;
    }
    u32 upperCount = 0;
    u32 lowerCount = 0;
    for (u32 i = 0; i < str->size && str->data[i] != CHAR_EOS; ++i) {
        charcode_t c = str->data[i];
        if (c == CHAR_FORMAT_ARG) {
            break;
        }
        if (IsUpperChar(c)) {
            ++upperCount;
        } else if (IsLowerChar(c)) {
            ++lowerCount;
        }
    }
    if (lowerCount > 0 || upperCount < 2) {
        return;
    }
    BOOL wordStart = TRUE;
    for (u32 i = 0; i < str->size && str->data[i] != CHAR_EOS; ++i) {
        charcode_t c = str->data[i];
        if (c == CHAR_FORMAT_ARG) {
            break;
        }
        if (IsUpperChar(c)) {
            if (!wordStart) {
                str->data[i] = ToLowerChar(c);
            }
            wordStart = FALSE;
        } else if (c == CHAR_SPACE || c == CHAR_MINUS || c == CHAR_WIDE_MINUS) {
            wordStart = TRUE;
        } else {
            wordStart = FALSE;
        }
    }
}

void Vitanum_QoL_DecapTemplateArg(StringTemplate *tpl, u32 idx, BoxPokemon *boxMon)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_DECAP_BATTLE_NAMES) || tpl == NULL || idx >= tpl->maxArgs) {
        return;
    }
    if (boxMon != NULL && BoxPokemon_GetValue(boxMon, MON_DATA_HAS_NICKNAME, NULL)) {
        return;
    }
    Vitanum_QoL_DecapString(tpl->args[idx].string);
}

static const char *StatShortName(u8 statType)
{
    switch (statType) {
    case STAT_ATTACK:          return "Atk";
    case STAT_DEFENSE:         return "Def";
    case STAT_SPEED:           return "Spe";
    case STAT_SPECIAL_ATTACK:  return "SpA";
    case STAT_SPECIAL_DEFENSE: return "SpD";
    default:                   return NULL;
    }
}

void Vitanum_QoL_AppendNatureHint(String *str, int nature)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_NATURE_HINTS) || str == NULL || nature < 0 || nature > 24) {
        return;
    }
    const char *up = NULL;
    const char *down = NULL;
    for (u8 stat = STAT_ATTACK; stat <= STAT_SPECIAL_DEFENSE; ++stat) {
        s8 aff = Pokemon_GetStatAffinityOf((u8)nature, stat);
        if (aff > 0) {
            up = StatShortName(stat);
        } else if (aff < 0) {
            down = StatShortName(stat);
        }
    }
    if (!up || !down) {
        return;
    }
    char suffix[24];
    snprintf(suffix, sizeof(suffix), " (+%s/-%s)", up, down);
    String *add = Mods_StringFromUtf8(suffix, HEAP_ID_POKEMON_SUMMARY_SCREEN);
    if (add != NULL) {
        if ((u32)str->size + (u32)add->size + 1 < (u32)str->maxSize) {
            String_Concat(str, add);
        }
        String_Free(add);
    }
}

static u8 FirstNonEggSlot(Party *party)
{
    u8 count = (u8)Party_GetCurrentCount(party);
    for (u8 i = 0; i < count; ++i) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        if (mon != NULL && !Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) {
            return i;
        }
    }
    return MAX_PARTY_SIZE;
}

static u8 FirstSlotWithMove(Party *party, u16 move)
{
    u8 count = (u8)Party_GetCurrentCount(party);
    for (u8 i = 0; i < count; ++i) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        if (mon == NULL || Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) {
            continue;
        }
        if (Pokemon_GetValue(mon, MON_DATA_MOVE1, NULL) == move
            || Pokemon_GetValue(mon, MON_DATA_MOVE2, NULL) == move
            || Pokemon_GetValue(mon, MON_DATA_MOVE3, NULL) == move
            || Pokemon_GetValue(mon, MON_DATA_MOVE4, NULL) == move) {
            return i;
        }
    }
    return MAX_PARTY_SIZE;
}

u16 Vitanum_QoL_TryBagHM(FieldSystem *fieldSystem, u16 move)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_BAG_HMS) || fieldSystem == NULL || fieldSystem->saveData == NULL) {
        return MAX_PARTY_SIZE;
    }
    u16 hmItem = ITEM_NONE;
    int badge = -1;
    switch (move) {
    case MOVE_CUT:        hmItem = ITEM_HM01; badge = BADGE_ID_FOREST; break;
    case MOVE_FLY:        hmItem = ITEM_HM02; badge = BADGE_ID_COBBLE; break;
    case MOVE_SURF:       hmItem = ITEM_HM03; badge = BADGE_ID_FEN;    break;
    case MOVE_STRENGTH:   hmItem = ITEM_HM04; badge = BADGE_ID_MINE;   break;
    case MOVE_DEFOG:      hmItem = ITEM_HM05; badge = BADGE_ID_RELIC;  break;
    case MOVE_ROCK_SMASH: hmItem = ITEM_HM06; badge = BADGE_ID_COAL;   break;
    case MOVE_WATERFALL:  hmItem = ITEM_HM07; badge = BADGE_ID_BEACON; break;
    case MOVE_ROCK_CLIMB: hmItem = ITEM_HM08; badge = BADGE_ID_ICICLE; break;
    default:
        return MAX_PARTY_SIZE;
    }
    TrainerInfo *ti = SaveData_GetTrainerInfo(fieldSystem->saveData);
    Bag *bag = SaveData_GetBag(fieldSystem->saveData);
    Party *party = SaveData_GetParty(fieldSystem->saveData);
    if (!TrainerInfo_HasBadge(ti, badge) || !Bag_CanRemoveItem(bag, hmItem, 1, HEAP_ID_FIELD2)) {
        return MAX_PARTY_SIZE;
    }
    if (move == MOVE_WATERFALL) {
        u8 surfSlot = FirstSlotWithMove(party, MOVE_SURF);
        if (surfSlot != MAX_PARTY_SIZE) {
            return surfSlot;
        }
        return FirstNonEggSlot(party);
    }
    if (move == MOVE_ROCK_CLIMB) {
        if (Party_GetCurrentCount(party) > 0) {
            Pokemon *slot0 = Party_GetPokemonBySlotIndex(party, 0);
            if (slot0 != NULL && !Pokemon_GetValue(slot0, MON_DATA_IS_EGG, NULL)) {
                return 0;
            }
        }
        return FirstNonEggSlot(party);
    }
    return FirstNonEggSlot(party);
}

int Vitanum_QoL_HasBagHM(FieldSystem *fieldSystem, u16 move)
{
    return Vitanum_QoL_TryBagHM(fieldSystem, move) != MAX_PARTY_SIZE ? 1 : 0;
}

int Vitanum_QoL_CanPartyBagHM(FieldSystem *fieldSystem, const void *fieldMoveContextPtr, u16 move)
{
    if (!Vitanum_QoL_HasBagHM(fieldSystem, move) || fieldMoveContextPtr == NULL) {
        return 0;
    }
    u16 fieldMove;
    switch (move) {
    case MOVE_DEFOG: fieldMove = FIELD_MOVE_DEFOG; break;
    case MOVE_FLY:   fieldMove = FIELD_MOVE_FLY;   break;
    case MOVE_SURF:  fieldMove = FIELD_MOVE_SURF;  break;
    default:         return 0;
    }
    FieldMoveErrContext check = (FieldMoveErrContext)FieldMove_GetTaskOrError(FIELD_MOVE_ERROR, fieldMove);
    if (check == NULL) {
        return 0;
    }
    return check((const FieldMoveContext *)fieldMoveContextPtr) == FIELD_MOVE_ERROR_NONE ? 1 : 0;
}

typedef struct {
    int state;
    u16 item;
    u8 printerID;
    Window window;
    Menu *menu;
    String *string;
} ReusableRepelCtx;

static const WindowTemplate sRepelYesNoTemplate = {
    .bgLayer = BG_LAYER_MAIN_3,
    .tilemapLeft = 25,
    .tilemapTop = 13,
    .width = 6,
    .height = 4,
    .palette = 13,
    .baseTile = BASE_TILE_YES_NO_MENU,
};

static const char *RepelItemLabel(u16 item)
{
    switch (item) {
    case ITEM_MAX_REPEL:   return "Max Repel";
    case ITEM_SUPER_REPEL: return "Super Repel";
    default:               return "Repel";
    }
}

static BOOL FieldTask_ReusableRepel(FieldTask *task)
{
    FieldSystem *fieldSystem = FieldTask_GetFieldSystem(task);
    ReusableRepelCtx *ctx = FieldTask_GetEnv(task);
    Options *options = SaveData_GetOptions(fieldSystem->saveData);

    switch (ctx->state) {
    case 0: {
        char msg[128];
        snprintf(msg, sizeof(msg), "Repel's effect wore off...\nUse another %s?", RepelItemLabel(ctx->item));
        ctx->string = Mods_StringFromUtf8(msg, HEAP_ID_FIELD2);
        FieldMessage_AddWindow(fieldSystem->bgConfig, &ctx->window, BG_LAYER_MAIN_3);
        FieldMessage_DrawWindow(&ctx->window, options);
        ctx->printerID = FieldMessage_Print(&ctx->window, ctx->string, options, TRUE);
        ctx->state = 1;
        break;
    }
    case 1:
        if (FieldMessage_FinishedPrinting(ctx->printerID) == TRUE) {
            String_Free(ctx->string);
            ctx->string = NULL;
            LoadStandardWindowGraphics(fieldSystem->bgConfig, BG_LAYER_MAIN_3, BASE_TILE_STANDARD_WINDOW_FRAME, 11, STANDARD_WINDOW_SYSTEM, HEAP_ID_FIELD2);
            ctx->menu = Menu_MakeYesNoChoice(fieldSystem->bgConfig, &sRepelYesNoTemplate, BASE_TILE_STANDARD_WINDOW_FRAME, 11, HEAP_ID_FIELD2);
            ctx->state = 2;
        }
        break;
    case 2:
        switch (Menu_ProcessInputAndHandleExit(ctx->menu, HEAP_ID_FIELD2)) {
        case MENU_YES: {
            Bag *bag = SaveData_GetBag(fieldSystem->saveData);
            if (Bag_TryRemoveItem(bag, ctx->item, 1, HEAP_ID_FIELD2)) {
                u32 steps = Item_LoadParam(ctx->item, ITEM_PARAM_EFFECT_PARAM, HEAP_ID_FIELD2);
                u8 *repelSteps = SpecialEncounter_GetRepelSteps(SaveData_GetSpecialEncounters(fieldSystem->saveData));
                *repelSteps = (u8)steps;
                Sound_PlayEffect(SEQ_SE_DP_CARD2_sseq);
                char msg[96];
                snprintf(msg, sizeof(msg), "Used another %s!", RepelItemLabel(ctx->item));
                ctx->string = Mods_StringFromUtf8(msg, HEAP_ID_FIELD2);
                Window_FillTilemap(&ctx->window, PIXEL_FILL(15));
                ctx->printerID = FieldMessage_Print(&ctx->window, ctx->string, options, TRUE);
                ctx->state = 3;
            } else {
                Window_EraseMessageBox(&ctx->window, FALSE);
                Window_Remove(&ctx->window);
                MapObjectMan_UnpauseAllMovement(fieldSystem->mapObjMan);
                Heap_Free(ctx);
                return TRUE;
            }
            break;
        }
        case MENU_CANCEL:
            Window_EraseMessageBox(&ctx->window, FALSE);
            Window_Remove(&ctx->window);
            MapObjectMan_UnpauseAllMovement(fieldSystem->mapObjMan);
            Heap_Free(ctx);
            return TRUE;
        }
        break;
    case 3:
        if (FieldMessage_FinishedPrinting(ctx->printerID) == TRUE) {
            String_Free(ctx->string);
            ctx->string = NULL;
            ctx->state = 4;
        }
        break;
    case 4:
        if (JOY_NEW(PAD_BUTTON_A | PAD_BUTTON_B) || gSystem.touchPressed) {
            Window_EraseMessageBox(&ctx->window, FALSE);
            Window_Remove(&ctx->window);
            MapObjectMan_UnpauseAllMovement(fieldSystem->mapObjMan);
            Heap_Free(ctx);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

BOOL Vitanum_QoL_TryReusableRepel(SaveData *saveData, FieldSystem *fieldSystem, u8 startSteps)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_BW2_REPEL) || saveData == NULL || fieldSystem == NULL) {
        return FALSE;
    }
    u16 preferredItem = ITEM_REPEL;
    if (startSteps >= 250) {
        preferredItem = ITEM_MAX_REPEL;
    } else if (startSteps >= 200) {
        preferredItem = ITEM_SUPER_REPEL;
    }
    Bag *bag = SaveData_GetBag(saveData);
    u16 candidates[4] = { preferredItem, ITEM_REPEL, ITEM_SUPER_REPEL, ITEM_MAX_REPEL };
    u16 chosen = ITEM_NONE;
    for (int i = 0; i < 4; ++i) {
        u16 item = candidates[i];
        if (item != ITEM_NONE && Bag_CanRemoveItem(bag, item, 1, HEAP_ID_FIELD2)) {
            chosen = item;
            break;
        }
    }
    if (chosen == ITEM_NONE) {
        return FALSE;
    }
    ReusableRepelCtx *ctx = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*ctx));
    memset(ctx, 0, sizeof(*ctx));
    ctx->item = chosen;
    MapObjectMan_PauseAllMovement(fieldSystem->mapObjMan);
    FieldSystem_CreateTask(fieldSystem, FieldTask_ReusableRepel, ctx);
    return TRUE;
}

void Vitanum_QoL_ApplyDPExclusivesGrass(int mapHeaderID, BOOL isNight, int *s8, int *s9, int *s10, int *s11)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_DP_EXCLUSIVES)) {
        return;
    }
    switch (mapHeaderID) {
    case MAP_HEADER_ETERNA_FOREST:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_1F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_2F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_3F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_4F:
    case MAP_HEADER_ROUTE_209_LOST_TOWER_5F:
        if (isNight) {
            *s8 = SPECIES_MURKROW;
            *s9 = SPECIES_MISDREAVUS;
        }
        break;
    case MAP_HEADER_ROUTE_206:
    case MAP_HEADER_ROUTE_214:
        *s8 = SPECIES_STUNKY;
        *s9 = SPECIES_STUNKY;
        break;
    case MAP_HEADER_ROUTE_218:
        *s8 = SPECIES_GLAMEOW;
        *s9 = SPECIES_GLAMEOW;
        break;
    case MAP_HEADER_ROUTE_221:
    case MAP_HEADER_ROUTE_225:
        *s8 = SPECIES_SKUNTANK;
        *s9 = SPECIES_SKUNTANK;
        break;
    case MAP_HEADER_ROUTE_222:
        *s8 = SPECIES_GLAMEOW;
        *s9 = SPECIES_PURUGLY;
        break;
    case MAP_HEADER_ROUTE_229:
        *s8 = SPECIES_PURUGLY;
        *s9 = SPECIES_PURUGLY;
        break;
    default:
        break;
    }
    (void)s10;
    (void)s11;
}

void Vitanum_QoL_ApplyDPExclusivesSurf(int mapHeaderID, int *s3, int *s4)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_DP_EXCLUSIVES)) {
        return;
    }
    if (mapHeaderID == MAP_HEADER_ROUTE_226 || mapHeaderID == MAP_HEADER_ROUTE_230) {
        *s3 = SPECIES_SEEL;
        *s4 = SPECIES_DEWGONG;
    }
}

void Vitanum_QoL_ApplyRadarOverrides(int mapHeaderID, int *s4, int *s5, int *s10, int *s11)
{
    if (Vitanum_QoLEnabled(VITANUM_QOL_ROUTE218_DITTO) && mapHeaderID == MAP_HEADER_ROUTE_218) {
        *s4 = SPECIES_DITTO;
        *s5 = SPECIES_DITTO;
        *s10 = SPECIES_DITTO;
        *s11 = SPECIES_DITTO;
        return;
    }
    if (!Vitanum_QoLEnabled(VITANUM_QOL_DP_EXCLUSIVES)) {
        return;
    }
    switch (mapHeaderID) {
    case MAP_HEADER_ROUTE_205_SOUTH:
    case MAP_HEADER_ROUTE_205_NORTH:
        *s4 = SPECIES_SLOWPOKE;
        *s5 = SPECIES_SLOWPOKE;
        break;
    case MAP_HEADER_ROUTE_207:
        *s4 = SPECIES_STANTLER;
        *s5 = SPECIES_LARVITAR;
        break;
    case MAP_HEADER_ROUTE_210_NORTH:
        *s4 = SPECIES_KECLEON;
        *s5 = SPECIES_KECLEON;
        break;
    case MAP_HEADER_ROUTE_214:
        *s4 = SPECIES_POOCHYENA;
        *s5 = SPECIES_POOCHYENA;
        break;
    case MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE:
        *s4 = SPECIES_ARON;
        *s5 = SPECIES_ARON;
        break;
    default:
        break;
    }
}

BOOL Vitanum_QoL_PalParkFreeEncounter(int area, u16 *outSpecies, u8 *outLevel)
{
    if (!Vitanum_QoLEnabled(VITANUM_QOL_PAL_PARK_FREE) || area == 0) {
        return FALSE;
    }
    static const u16 kFieldPool[] = {
        SPECIES_BULBASAUR, SPECIES_CHIKORITA, SPECIES_TREECKO,
        SPECIES_CHARMANDER, SPECIES_CYNDAQUIL, SPECIES_TORCHIC,
        SPECIES_EEVEE, SPECIES_VULPIX, SPECIES_GROWLITHE,
        SPECIES_EKANS, SPECIES_SANDSHREW, SPECIES_CATERPIE,
        SPECIES_WEEDLE, SPECIES_ZANGOOSE, SPECIES_SEVIPER,
        SPECIES_ELEKID, SPECIES_MAGBY, SPECIES_GLIGAR,
    };
    static const u16 kForestMtnPool[] = {
        SPECIES_BULBASAUR, SPECIES_CHIKORITA, SPECIES_TREECKO,
        SPECIES_CHARMANDER, SPECIES_CYNDAQUIL, SPECIES_TORCHIC,
        SPECIES_SEEDOT, SPECIES_LOTAD, SPECIES_MAWILE,
        SPECIES_SABLEYE, SPECIES_SOLROCK, SPECIES_LUNATONE,
        SPECIES_SHUCKLE, SPECIES_PINECO, SPECIES_TEDDIURSA,
        SPECIES_PINSIR, SPECIES_KANGASKHAN, SPECIES_TRAPINCH,
        SPECIES_BAGON,
    };
    static const u16 kWaterPool[] = {
        SPECIES_SQUIRTLE, SPECIES_TOTODILE, SPECIES_MUDKIP,
        SPECIES_SQUIRTLE, SPECIES_TOTODILE, SPECIES_MUDKIP,
        SPECIES_STARYU, SPECIES_HORSEA, SPECIES_SHELLDER,
        SPECIES_SLOWPOKE, SPECIES_SEEL, SPECIES_CLAMPERL,
        SPECIES_CORPHISH, SPECIES_CARVANHA, SPECIES_LAPRAS,
    };
    const u16 *pool = kFieldPool;
    u32 count = NELEMS(kFieldPool);
    if (area >= PAL_PARK_AREA_LAND_END) {
        pool = kWaterPool;
        count = NELEMS(kWaterPool);
    } else if (area == PAL_PARK_AREA_LAND_SOUTH_WEST || area == PAL_PARK_AREA_LAND_SOUTH_EAST) {
        pool = kForestMtnPool;
        count = NELEMS(kForestMtnPool);
    }
    *outSpecies = pool[LCRNG_RandMod(count)];
    *outLevel = (u8)(15 + LCRNG_RandMod(16));
    return TRUE;
}

static charcode_t AsciiToCharCode(char c)
{
    if (c >= 'A' && c <= 'Z') return (charcode_t)(CHAR_A + (c - 'A'));
    if (c >= 'a' && c <= 'z') return (charcode_t)(CHAR_a + (c - 'a'));
    if (c == ' ') return CHAR_SPACE;
    if (c == '\n') return CHAR_CR;
    if (c == '.') return CHAR_PERIOD;
    if (c == '-') return (charcode_t)0x01BE;
    return CHAR_EOS;
}

static BOOL MatchAsciiAt(const charcode_t *src, u32 len, u32 pos, const char *ascii, u32 *outLen)
{
    u32 n = 0;
    while (ascii[n] != '\0') {
        if (pos + n >= len) return FALSE;
        if (src[pos + n] != AsciiToCharCode(ascii[n])) return FALSE;
        ++n;
    }
    *outLen = n;
    return TRUE;
}

void Vitanum_AdaptDSPromptString(String *string)
{
    if (string == NULL) return;
    const charcode_t *src = String_GetData(string);
    u32 len = String_Length(string);
    if (src == NULL || len < 6 || len >= 960) return;

    const BOOL classic = Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS);
    const struct { const char *from; const char *to; } rules[] = {
        { "The lower screen is called\nthe Touch Screen.\n\nThe Touch Screen", "The screen" },
        { "the\nTouch Screen below", "the\nscreen" },
        { "the Touch Screen below",  "the screen" },
        { "Touch Screen below",      "screen" },
        { "The Touch Screen",        "The screen" },
        { "the Touch Screen",        "the screen" },
        { "the\nTouch Screen",       "the\nscreen" },
        { "Touch Screen",            "the screen" },
        { "The lower screen",        "The screen" },
        { "the lower screen",        "the screen" },
        { "the\nlower screen",       "the\nscreen" },
        { "Lower Screen",            "the screen" },
        { "lower screen",            "the screen" },
        { "The bottom screen",       "The screen" },
        { "the bottom screen",       "the screen" },
        { "the\nbottom screen",      "the\nscreen" },
        { "Bottom Screen",           "the screen" },
        { "bottom screen",           "the screen" },
        { "The top screen",          "The screen" },
        { "the top screen",          "the screen" },
        { "the\ntop screen",         "the\nscreen" },
        { "Top Screen",              "the screen" },
        { "top screen",              "the screen" },
        { "The upper screen",        "The screen" },
        { "the upper screen",        "the screen" },
        { "the\nupper screen",       "the\nscreen" },
        { "Upper Screen",            "the screen" },
        { "upper screen",            "the screen" },
        { "upper radar screen",      "radar screen" },
        { "lower Touch Radar",       "Touch Radar" },
        { "Nintendo DS",             "PS Vita" },
        { "stylus",                  "screen" },
        { "Control Pad",             "D-Pad" },
        { "A Button",                classic ? "O Button" : "X Button" },
        { "B Button",                classic ? "X Button" : "O Button" },
        { "X Button",                "Triangle" },
        { "Y Button",                "Square" },
    };

    charcode_t out[1024];
    u32 o = 0;
    BOOL changed = FALSE;
    for (u32 i = 0; i < len && o < 1020; ) {
        if (src[i] == CHAR_FORMAT_ARG) {
            const charcode_t *next = CharCode_SkipFormatArg(src + i);
            u32 skip = (next > src + i) ? (u32)(next - (src + i)) : 1u;
            while (skip-- && i < len && o < 1020) out[o++] = src[i++];
            continue;
        }
        BOOL matched = FALSE;
        for (u32 r = 0; r < NELEMS(rules); ++r) {
            u32 mlen = 0;
            if (MatchAsciiAt(src, len, i, rules[r].from, &mlen)) {
                const char *rep = rules[r].to;
                for (u32 k = 0; rep[k] != '\0' && o < 1020; ++k) {
                    out[o++] = AsciiToCharCode(rep[k]);
                }
                i += mlen;
                changed = TRUE;
                matched = TRUE;
                break;
            }
        }
        if (!matched) {
            out[o++] = src[i++];
        }
    }
    if (changed) {
        out[o] = CHAR_EOS;
        String_CopyChars(string, out);
    }
}

#include "custom_encounters.c"
