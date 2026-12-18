/* Native Custom Encounters for Project VITAnum (Zero at Spear Pillar + Kaine in Lunar Tear Cave + Lunar Floetta).
 * All custom assets load from external assets/custom/ folders without patching platinum.nds. */

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/charcode.h"
#include "constants/heap.h"
#include "constants/narc.h"
#include "constants/pokemon.h"
#include "constants/versions.h"
#include "generated/ai_flags.h"
#include "generated/game_records.h"
#include "generated/genders.h"
#include "generated/items.h"
#include "generated/map_headers.h"
#include "generated/movement_actions.h"
#include "generated/movement_types.h"
#include "generated/moves.h"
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
#include "game_options.h"
#include "game_records.h"
#include "heap.h"
#include "item_use_pokemon.h"
#include "location.h"
#include "map_header.h"
#include "map_header_data.h"
#include "map_object.h"
#include "message.h"
#include "overlay005/daycare.h"
#include "overlay005/map_name_popup.h"
#include "overlay005/map_object_anim_cmd.h"
#include "overlay005/ov5_021ECC20.h"
#include "overlay005/ov5_021F5A10.h"
#include "overlay005/signpost.h"
#include "overworld_anim_manager.h"
#include "party.h"
#include "pc_boxes.h"
#include "player_avatar.h"
#include "pokemon.h"
#include "pokeradar.h"
#include "render_window.h"
#include "rtc.h"
#include "savedata.h"
#include "sound.h"
#include "sound_playback.h"
#include "string_gf.h"
#include "system.h"
#include "system_flags.h"
#include "system_vars.h"
#include "trainer_info.h"
#include "unk_020528D0.h"
#include "unk_020655F4.h"
#include "vars_flags.h"
#include "generated/distribution_events.h"

#include "custom_bgm.h"

#define VITANUM_SCRIPT_ZERO_SPEAR_PILLAR   0xF200u
#define VITANUM_SCRIPT_KAINE_LUNAR_CAVE    0xF201u
#define VITANUM_SCRIPT_BIRTH_TRIANGLE      0xF202u
#define VITANUM_SCRIPT_BIRTH_PORTAL        0xF203u
#define VITANUM_SCRIPT_FARAWAY_SIGN        0xF204u
#define VITANUM_SCRIPT_FARAWAY_MEW         0xF205u
#define VITANUM_SCRIPT_VICTORIA_BF         0xF206u
#define VITANUM_SCRIPT_SERRA_BF            0xF207u
#define VITANUM_SCRIPT_ACCORD_BF           0xF208u
#define VITANUM_SCRIPT_SKY_ZINNIA          0xF209u
#define VITANUM_SCRIPT_SKY_RAYQUAZA        0xF20Au
#define ZERO_LOCAL_ID                      200u
#define KAINE_LOCAL_ID                     201u
#define ACCORD_LOCAL_ID                    202u
#define CELEBI_LOCAL_ID                    203u
#define DEOXYS_ROCK_LOCAL_ID               204u
#define DEOXYS_LOCAL_ID                    205u
#define MEW_LOCAL_ID                       206u
#define VICTORIA_LOCAL_ID                  207u
#define SERRA_LOCAL_ID                     208u
#define ZINNIA_LOCAL_ID                    209u
#define RAYQUAZA_LOCAL_ID                  210u
#define ZERO_SPEAR_PILLAR_X                31
#define ZERO_SPEAR_PILLAR_Z                46
#define KAINE_LUNAR_CAVE_X                 14
#define KAINE_LUNAR_CAVE_Z                 9
#define VICTORIA_BF_X                      43
#define VICTORIA_BF_Z                      47
#define SERRA_BF_X                         53
#define SERRA_BF_Z                         47
#define ACCORD_BF_X                        48
#define ACCORD_BF_Z                        42
#define ZINNIA_APEX_X                      16
#define ZINNIA_APEX_Z                      15
#define RAYQUAZA_APEX_X                    16
#define RAYQUAZA_APEX_Z                    10
#define VITANUM_FLAG_KAINE_GIFT_RECEIVED   2905u
#define VITANUM_FLAG_ZERO_GIFT_RECEIVED    2906u
#define VITANUM_FLAG_ACCORD_POST_CREDITS   2907u
#define VITANUM_FLAG_IN_KAINES_SALVATION   2908u
#define VITANUM_FLAG_DEOXYS_DEFEATED       2909u
#define VITANUM_FLAG_MEW_CAUGHT            2910u
#define VITANUM_FLAG_ARCEUS_CLEARED        2911u
#define VITANUM_FLAG_ZINNIA_BEATEN         2912u
#define VITANUM_FLAG_RAYQUAZA_CAUGHT       2913u
#define VITANUM_VAR_VICTORIA_CANDY_DAY     16649u /* VAR_UNUSED_0x4109: 0=unbeaten, else RTC day stamp */
#define VITANUM_VAR_SERRA_CANDY_DAY        16668u /* VAR_UNUSED_0x411C: 0=unbeaten, else RTC day stamp */
#define FLOAROMA_GROTTO_WARP_ID            5u
#define LOCATION_NAME_VERITY_CAVERN        87u
#define LOCATION_NAME_FULLMOON_ISLAND      60u
#define LAND_DATA_FULLMOON_FOREST          444
#define MAP_TEX_SET_FULLMOON_FOREST        53
#define AREA_BUILD_VERITY_CAVERN           49
#define AREA_BUILD_FULLMOON_FOREST         50

enum {
    EMERALD_REALM_NONE = 0,
    EMERALD_REALM_BIRTH_ISLAND = 1,
    EMERALD_REALM_FARAWAY_ENTRANCE = 2,
    EMERALD_REALM_FARAWAY_INTERIOR = 3,
    EMERALD_REALM_SKY_PILLAR_EXT = 4,
    EMERALD_REALM_SKY_PILLAR_1F  = 5,
    EMERALD_REALM_SKY_PILLAR_2F  = 6,
    EMERALD_REALM_SKY_PILLAR_3F  = 7,
    EMERALD_REALM_SKY_PILLAR_4F  = 8,
    EMERALD_REALM_SKY_PILLAR_5F  = 9,
    EMERALD_REALM_SKY_PILLAR_6F  = 10,
};

/* NARC member indices cloned for custom boss encounters */
#define MMODEL_SOCIALITE_NSBTX             35
#define MMODEL_LADY_NSBTX                  61
#define MMODEL_CYNTHIA_NSBTX               117
#define MMODEL_DIALGA_NSBTX                133
#define FLDEFF_DOUBLE_EXCLAMATION_BMD      108
#define FLDEFF_DOUBLE_EXCLAMATION_BTX      13
#define TRFGRA_CYNTHIA_TILES               345
#define TRFGRA_CYNTHIA_PAL                 346
#define TRFGRA_CYNTHIA_SCAN                349
#define ENCEFF_CYNTHIA_BANNER_PAL          46
#define ENCEFF_CYNTHIA_MUGSHOT_PAL         103
#define ENCEFF_CYNTHIA_MUGSHOT_GFX         104

/* Lunar Tear Cave map NARC member indices (Verity Cavern) */
#define LAND_DATA_VERITY_CAVERN            543
#define MAP_TEX_SET_VERITY_CAVERN          52
#define LAND_DATA_FLOAROMA_MEADOW_NW       437
#define MAP_TEX_SET_FLOAROMA_MEADOW        8

/* Lunar Floetta (SPECIES_CELEBI, form == 1) sentinel NARC member indices */
#define FLOETTE_OTHERPOKE_BACK             900
#define FLOETTE_OTHERPOKE_FRONT            901
#define FLOETTE_OTHERPOKE_PAL_NORM         902
#define FLOETTE_OTHERPOKE_PAL_SHINY        903
#define FLOETTE_POKE_ICON_TILES            904
#define FLOETTE_PERSONAL_DATA              905

/* Mikhail-colorway dragon line (Bagon/Shelgon/Salamence, form == 1) sentinel NARC indices */
#define MIKHAIL_BAGON_PAL_NORM             3100
#define MIKHAIL_BAGON_PAL_SHINY            3101
#define MIKHAIL_SHELGON_PAL_NORM           3102
#define MIKHAIL_SHELGON_PAL_SHINY          3103
#define MIKHAIL_SALAMENCE_PAL_NORM         3104
#define MIKHAIL_SALAMENCE_PAL_SHINY        3105
#define MIKHAIL_BAGON_ICON_TILES           906
#define MIKHAIL_SHELGON_ICON_TILES         907
#define MIKHAIL_SALAMENCE_ICON_TILES       908

extern void Encounter_NewCustom(FieldTask *task, FieldBattleDTO *dto, int introEffectID, int battleBGM, int *resultMaskPtr);
extern void Encounter_NewFatefulVsSpeciesWithBGM(FieldTask *taskMan, u16 species, u8 level, int *resultMaskPtr, BOOL isLegendary, int battleBGM);
extern PCBoxes *SaveData_GetPCBoxes(SaveData *saveData);

typedef struct {
    const char *relPath;
    u8 *data;
    u32 size;
    int loaded; /* 0 = unloaded, 1 = ok, -1 = missing */
} CustomBlob;

enum {
    BLOB_ZERO_MMODEL = 0,
    BLOB_ZERO_TR_TILES,
    BLOB_ZERO_TR_PAL,
    BLOB_ZERO_TR_SCAN,
    BLOB_ZERO_MUG_TILES,
    BLOB_ZERO_MUG_PAL,
    BLOB_ZERO_BANNER_PAL,

    BLOB_KAINE_MMODEL,
    BLOB_KAINE_EMOTE_QUESTION,
    BLOB_KAINE_EMOTE_QUESTION_BTX,
    BLOB_KAINE_TR_TILES,
    BLOB_KAINE_TR_PAL,
    BLOB_KAINE_TR_SCAN,
    BLOB_KAINE_MUG_TILES,
    BLOB_KAINE_MUG_PAL,
    BLOB_KAINE_BANNER_PAL,

    BLOB_FLOETTE_BACK,
    BLOB_FLOETTE_FRONT,
    BLOB_FLOETTE_PAL_NORM,
    BLOB_FLOETTE_PAL_SHINY,
    BLOB_FLOETTE_ICON,
    BLOB_FLOETTE_PERSONAL,

    BLOB_MIKHAIL_BAGON_PAL_NORM,
    BLOB_MIKHAIL_BAGON_PAL_SHINY,
    BLOB_MIKHAIL_BAGON_ICON,
    BLOB_MIKHAIL_SHELGON_PAL_NORM,
    BLOB_MIKHAIL_SHELGON_PAL_SHINY,
    BLOB_MIKHAIL_SHELGON_ICON,
    BLOB_MIKHAIL_SALAMENCE_PAL_NORM,
    BLOB_MIKHAIL_SALAMENCE_PAL_SHINY,
    BLOB_MIKHAIL_SALAMENCE_ICON,

    BLOB_ACCORD_MMODEL,
    BLOB_CELEBI_MMODEL,

    BLOB_CAVE_LAND_543,
    BLOB_CAVE_TEX_52,
    BLOB_FLOAROMA_LAND_437,
    BLOB_FLOAROMA_TEX_8,
    BLOB_BIRTH_ISLAND_LAND_444,
    BLOB_BIRTH_ISLAND_TEX_53,
    BLOB_BIRTH_ISLAND_AREA_BUILD_50,
    BLOB_BIRTH_ISLAND_ROCK_MMODEL,
    BLOB_BIRTH_ISLAND_DEOXYS_MMODEL,

    BLOB_FARAWAY_LAND_437,
    BLOB_FARAWAY_LAND_438,
    BLOB_FARAWAY_LAND_439,
    BLOB_FARAWAY_LAND_440,
    BLOB_FARAWAY_LAND_444,
    BLOB_FARAWAY_TEX_53,
    BLOB_FARAWAY_AREA_BUILD_50,
    BLOB_FARAWAY_MEW_MMODEL,
    BLOB_VICTORIA_MMODEL,
    BLOB_VICTORIA_TR_TILES,
    BLOB_VICTORIA_TR_PAL,
    BLOB_VICTORIA_TR_SCAN,
    BLOB_VICTORIA_MUG_TILES,
    BLOB_VICTORIA_MUG_PAL,
    BLOB_VICTORIA_BANNER_PAL,
    BLOB_SERRA_MMODEL,
    BLOB_SERRA_TR_TILES,
    BLOB_SERRA_TR_PAL,
    BLOB_SERRA_TR_SCAN,
    BLOB_SERRA_MUG_TILES,
    BLOB_SERRA_MUG_PAL,
    BLOB_SERRA_BANNER_PAL,

    BLOB_SKY_EXT_437,
    BLOB_SKY_EXT_438,
    BLOB_SKY_EXT_439,
    BLOB_SKY_EXT_440,
    BLOB_SKY_1F,
    BLOB_SKY_2F,
    BLOB_SKY_3F,
    BLOB_SKY_4F,
    BLOB_SKY_5F,
    BLOB_SKY_6F,
    BLOB_SKY_TEX_53,
    BLOB_SKY_TEX_52,
    BLOB_SKY_AREA_BUILD_50,
    BLOB_SKY_AREA_BUILD_49,
    BLOB_SKY_RAYQUAZA_MMODEL,

    BLOB_ZINNIA_MMODEL,
    BLOB_ZINNIA_TR_TILES,
    BLOB_ZINNIA_TR_PAL,
    BLOB_ZINNIA_TR_SCAN,
    BLOB_ZINNIA_MUG_TILES,
    BLOB_ZINNIA_MUG_PAL,
    BLOB_ZINNIA_BANNER_PAL,
    BLOB_COUNT
};

static CustomBlob sBlobs[BLOB_COUNT] = {
    [BLOB_ZERO_MMODEL]          = { "zero/bin/zero_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_ZERO_TR_TILES]        = { "zero/bin/zero_trfgra_tiles.ncgr", NULL, 0, 0 },
    [BLOB_ZERO_TR_PAL]          = { "zero/bin/zero_trfgra_pal.nclr", NULL, 0, 0 },
    [BLOB_ZERO_TR_SCAN]         = { "zero/bin/zero_trfgra_scan.ncgr", NULL, 0, 0 },
    [BLOB_ZERO_MUG_TILES]       = { "zero/bin/zero_mugshot_tiles.ncgr", NULL, 0, 0 },
    [BLOB_ZERO_MUG_PAL]         = { "zero/bin/zero_mugshot_pal.nclr", NULL, 0, 0 },
    [BLOB_ZERO_BANNER_PAL]      = { "zero/bin/zero_banner_pal.nclr", NULL, 0, 0 },

    [BLOB_KAINE_MMODEL]             = { "kaine/bin/kaine_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_KAINE_EMOTE_QUESTION]     = { "kaine/bin/kaine_emote_question.nsbmd", NULL, 0, 0 },
    [BLOB_KAINE_EMOTE_QUESTION_BTX] = { "kaine/bin/kaine_emote_question.nsbtx", NULL, 0, 0 },
    [BLOB_KAINE_TR_TILES]           = { "kaine/bin/kaine_trfgra_tiles.ncgr", NULL, 0, 0 },
    [BLOB_KAINE_TR_PAL]         = { "kaine/bin/kaine_trfgra_pal.nclr", NULL, 0, 0 },
    [BLOB_KAINE_TR_SCAN]        = { "kaine/bin/kaine_trfgra_scan.ncgr", NULL, 0, 0 },
    [BLOB_KAINE_MUG_TILES]      = { "kaine/bin/kaine_mugshot_tiles.ncgr", NULL, 0, 0 },
    [BLOB_KAINE_MUG_PAL]        = { "kaine/bin/kaine_mugshot_pal.nclr", NULL, 0, 0 },
    [BLOB_KAINE_BANNER_PAL]     = { "kaine/bin/kaine_banner_pal.nclr", NULL, 0, 0 },

    [BLOB_FLOETTE_BACK]         = { "floette_lunar_tear/bin/floette_back_tiles.ncgr", NULL, 0, 0 },
    [BLOB_FLOETTE_FRONT]        = { "floette_lunar_tear/bin/floette_front_tiles.ncgr", NULL, 0, 0 },
    [BLOB_FLOETTE_PAL_NORM]     = { "floette_lunar_tear/bin/floette_pal_normal.nclr", NULL, 0, 0 },
    [BLOB_FLOETTE_PAL_SHINY]    = { "floette_lunar_tear/bin/floette_pal_shiny.nclr", NULL, 0, 0 },
    [BLOB_FLOETTE_ICON]         = { "floette_lunar_tear/bin/floette_icon_tiles.ncgr", NULL, 0, 0 },
    [BLOB_FLOETTE_PERSONAL]     = { "floette_lunar_tear/bin/floette_personal.bin", NULL, 0, 0 },

    [BLOB_MIKHAIL_BAGON_PAL_NORM]     = { "mikhail/bin/bagon_pal_normal.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_BAGON_PAL_SHINY]    = { "mikhail/bin/bagon_pal_shiny.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_BAGON_ICON]         = { "mikhail/bin/bagon_icon_tiles.ncgr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SHELGON_PAL_NORM]   = { "mikhail/bin/shelgon_pal_normal.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SHELGON_PAL_SHINY]  = { "mikhail/bin/shelgon_pal_shiny.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SHELGON_ICON]       = { "mikhail/bin/shelgon_icon_tiles.ncgr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SALAMENCE_PAL_NORM] = { "mikhail/bin/salamence_pal_normal.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SALAMENCE_PAL_SHINY]= { "mikhail/bin/salamence_pal_shiny.nclr", NULL, 0, 0 },
    [BLOB_MIKHAIL_SALAMENCE_ICON]     = { "mikhail/bin/salamence_icon_tiles.ncgr", NULL, 0, 0 },

    [BLOB_ACCORD_MMODEL]              = { "accord/bin/accord_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_CELEBI_MMODEL]              = { "accord/bin/celebi_mmodel.nsbtx", NULL, 0, 0 },

    [BLOB_CAVE_LAND_543]        = { "maps/lunar_tear_cave/land_data_543.bin", NULL, 0, 0 },
    [BLOB_CAVE_TEX_52]          = { "maps/lunar_tear_cave/map_tex_set_52.nsbtx", NULL, 0, 0 },
    [BLOB_FLOAROMA_LAND_437]    = { "maps/floaroma_grotto/land_data_437.bin", NULL, 0, 0 },
    [BLOB_FLOAROMA_TEX_8]       = { "maps/floaroma_grotto/map_tex_set_8.nsbtx", NULL, 0, 0 },
    [BLOB_BIRTH_ISLAND_LAND_444]      = { "maps/birth_island/land_data_444.bin", NULL, 0, 0 },
    [BLOB_BIRTH_ISLAND_TEX_53]        = { "maps/birth_island/map_tex_set_53.nsbtx", NULL, 0, 0 },
    [BLOB_BIRTH_ISLAND_AREA_BUILD_50] = { "maps/birth_island/area_build_50.bin", NULL, 0, 0 },
    [BLOB_BIRTH_ISLAND_ROCK_MMODEL]   = { "maps/birth_island/deoxys_rock_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_BIRTH_ISLAND_DEOXYS_MMODEL] = { "maps/birth_island/deoxys_mmodel.nsbtx", NULL, 0, 0 },

    [BLOB_FARAWAY_LAND_437]           = { "maps/faraway_island/land_data_437.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_LAND_438]           = { "maps/faraway_island/land_data_438.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_LAND_439]           = { "maps/faraway_island/land_data_439.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_LAND_440]           = { "maps/faraway_island/land_data_440.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_LAND_444]           = { "maps/faraway_island/land_data_444.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_TEX_53]             = { "maps/faraway_island/map_tex_set_53.nsbtx", NULL, 0, 0 },
    [BLOB_FARAWAY_AREA_BUILD_50]      = { "maps/faraway_island/area_build_50.bin", NULL, 0, 0 },
    [BLOB_FARAWAY_MEW_MMODEL]         = { "maps/faraway_island/mew_mmodel.nsbtx", NULL, 0, 0 },

    [BLOB_VICTORIA_MMODEL]            = { "victoria/bin/victoria_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_VICTORIA_TR_TILES]          = { "victoria/bin/victoria_trfgra_tiles.ncgr", NULL, 0, 0 },
    [BLOB_VICTORIA_TR_PAL]            = { "victoria/bin/victoria_trfgra_pal.nclr", NULL, 0, 0 },
    [BLOB_VICTORIA_TR_SCAN]           = { "victoria/bin/victoria_trfgra_scan.ncgr", NULL, 0, 0 },
    [BLOB_VICTORIA_MUG_TILES]         = { "victoria/bin/victoria_mugshot_tiles.ncgr", NULL, 0, 0 },
    [BLOB_VICTORIA_MUG_PAL]           = { "victoria/bin/victoria_mugshot_pal.nclr", NULL, 0, 0 },
    [BLOB_VICTORIA_BANNER_PAL]        = { "victoria/bin/victoria_banner_pal.nclr", NULL, 0, 0 },

    [BLOB_SERRA_MMODEL]               = { "serra/bin/serra_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_SERRA_TR_TILES]             = { "serra/bin/serra_trfgra_tiles.ncgr", NULL, 0, 0 },
    [BLOB_SERRA_TR_PAL]               = { "serra/bin/serra_trfgra_pal.nclr", NULL, 0, 0 },
    [BLOB_SERRA_TR_SCAN]              = { "serra/bin/serra_trfgra_scan.ncgr", NULL, 0, 0 },
    [BLOB_SERRA_MUG_TILES]            = { "serra/bin/serra_mugshot_tiles.ncgr", NULL, 0, 0 },
    [BLOB_SERRA_MUG_PAL]              = { "serra/bin/serra_mugshot_pal.nclr", NULL, 0, 0 },
    [BLOB_SERRA_BANNER_PAL]           = { "serra/bin/serra_banner_pal.nclr", NULL, 0, 0 },

    [BLOB_SKY_EXT_437]                = { "maps/sky_pillar/sky_ext_437.bin", NULL, 0, 0 },
    [BLOB_SKY_EXT_438]                = { "maps/sky_pillar/sky_ext_438.bin", NULL, 0, 0 },
    [BLOB_SKY_EXT_439]                = { "maps/sky_pillar/sky_ext_439.bin", NULL, 0, 0 },
    [BLOB_SKY_EXT_440]                = { "maps/sky_pillar/sky_ext_440.bin", NULL, 0, 0 },
    [BLOB_SKY_1F]                     = { "maps/sky_pillar/sky_pillar_1f.bin", NULL, 0, 0 },
    [BLOB_SKY_2F]                     = { "maps/sky_pillar/sky_pillar_2f.bin", NULL, 0, 0 },
    [BLOB_SKY_3F]                     = { "maps/sky_pillar/sky_pillar_3f.bin", NULL, 0, 0 },
    [BLOB_SKY_4F]                     = { "maps/sky_pillar/sky_pillar_4f.bin", NULL, 0, 0 },
    [BLOB_SKY_5F]                     = { "maps/sky_pillar/sky_pillar_5f.bin", NULL, 0, 0 },
    [BLOB_SKY_6F]                     = { "maps/sky_pillar/sky_pillar_6f.bin", NULL, 0, 0 },
    [BLOB_SKY_TEX_53]                 = { "maps/sky_pillar/map_tex_set_53.nsbtx", NULL, 0, 0 },
    [BLOB_SKY_TEX_52]                 = { "maps/sky_pillar/map_tex_set_52.nsbtx", NULL, 0, 0 },
    [BLOB_SKY_AREA_BUILD_50]          = { "maps/sky_pillar/area_build_50.bin", NULL, 0, 0 },
    [BLOB_SKY_AREA_BUILD_49]          = { "maps/sky_pillar/area_build_49.bin", NULL, 0, 0 },
    [BLOB_SKY_RAYQUAZA_MMODEL]        = { "maps/sky_pillar/rayquaza_mmodel.nsbtx", NULL, 0, 0 },

    [BLOB_ZINNIA_MMODEL]              = { "zinnia/bin/zinnia_mmodel.nsbtx", NULL, 0, 0 },
    [BLOB_ZINNIA_TR_TILES]            = { "zinnia/bin/zinnia_trfgra_tiles.ncgr", NULL, 0, 0 },
    [BLOB_ZINNIA_TR_PAL]              = { "zinnia/bin/zinnia_trfgra_pal.nclr", NULL, 0, 0 },
    [BLOB_ZINNIA_TR_SCAN]             = { "zinnia/bin/zinnia_trfgra_scan.ncgr", NULL, 0, 0 },
    [BLOB_ZINNIA_MUG_TILES]           = { "zinnia/bin/zinnia_mugshot_tiles.ncgr", NULL, 0, 0 },
    [BLOB_ZINNIA_MUG_PAL]             = { "zinnia/bin/zinnia_mugshot_pal.nclr", NULL, 0, 0 },
    [BLOB_ZINNIA_BANNER_PAL]          = { "zinnia/bin/zinnia_banner_pal.nclr", NULL, 0, 0 },
};

static int sZeroOverworldActive = 0;
static int sZeroBattleActive = 0;
static int sKaineOverworldActive = 0;
static int sKaineBattleActive = 0;
static int sRebornFrontierActive = 0;
static int sVictoriaBattleActive = 0;
static int sSerraBattleActive = 0;
static int sZinniaBattleActive = 0;
static int sSkyWarpPending = 0;
static int sAccordCutsceneActive = 0;
static int sInKainesSalvation = 0;
static int sPendingKainesSalvation = 0;
static int sDevForceBossSpawn = 0;
static int sActiveEmeraldRealm = EMERALD_REALM_NONE;
static int sPendingEmeraldRealm = EMERALD_REALM_NONE;

/* Authentic Pokemon Emerald (BPEE 0x5B33E0 / 0x5B33F6) Birth Island Deoxys Triangle Puzzle */
static const s8 sDeoxysRockCoords[11][2] = {
    {15, 12}, {11, 14}, {15,  8}, {19, 14},
    {12, 11}, {18, 11}, {15, 14}, {11, 14},
    {19, 14}, {15, 15}, {15, 10},
};
static const u8 sDeoxysMaxSteps[10] = { 4, 8, 8, 8, 4, 4, 4, 6, 3, 3 };
static int sDeoxysPuzzleStage = 0;
static int sDeoxysStepCount = 0;
static int sDeoxysLastPlayerX = -1;
static int sDeoxysLastPlayerZ = -1;
static int sDeoxysAwakened = 0;
static int sBirthExitTriggered = 0;

/* Faraway Island Interior Mew Hide-and-Seek State */
static int sMewIntroDone = 0;
static int sMewX = 14;
static int sMewZ = 19;
static int sMewLastPX = -1;
static int sMewLastPZ = -1;
static int sMewGlideFrames = 0;
static int sMewFromX = 14, sMewFromZ = 19;
static int sMewToX = 14, sMewToZ = 19;
static int sMewDir = DIR_SOUTH;
static int sMewGoneThisVisit = 0;
static int sFarawayWarpPending = 0;
static int sFarawayInteractCooldown = 0;

static int DeoxysStageDir(int stage)
{
    if (stage <= 2) return DIR_SOUTH; /* Stage 0: obsidian slate */
    if (stage <= 5) return DIR_NORTH; /* Stage 1: smoldering maroon */
    if (stage <= 8) return DIR_WEST;  /* Stage 2: glowing crimson */
    return DIR_EAST;                  /* Stage 3: blazing incandescent scarlet */
}
static ObjectEvent sCustomMapObjects[64];
static WarpEvent sCustomWarpEvents[32];

/* ---- Runtime Unstable Custom Content Gate ----
 * If app0:assets/custom/tester_default_off.flag exists (Tester VPK), custom content
 * defaults to OFF (0) until the player explicitly opts in via Dev Menu -> INFO.
 * User preference persists in custom_content.cfg (ux0:data/VITAnum/custom_content.cfg). */
static int sCustomContentInit = 0;
static int sCustomContentEnabled = 1;

int Vitanum_CustomContentEnabled(void)
{
    if (!sCustomContentInit) {
        sCustomContentInit = 1;
        sCustomContentEnabled = 1;
        /* Check Tester VPK marker flag first */
        const char *flagPaths[3] = {
            "app0:assets/custom/tester_default_off.flag",
            "assets/custom/tester_default_off.flag",
            "ux0:data/VITAnum/assets/custom/tester_default_off.flag"
        };
        for (int i = 0; i < 3; ++i) {
            FILE *ff = fopen(flagPaths[i], "rb");
            if (ff) {
                fclose(ff);
                sCustomContentEnabled = 0;
                break;
            }
        }
        /* Persisted user toggle overrides default */
        FILE *fp = fopen("custom_content.cfg", "rb");
        if (fp) {
            int c = fgetc(fp);
            if (c == '0') sCustomContentEnabled = 0;
            else if (c == '1') sCustomContentEnabled = 1;
            fclose(fp);
        }
        fprintf(stderr, "[custom_enc] Custom content initialized: %s\n",
            sCustomContentEnabled ? "ENABLED" : "DISABLED (tester default)");
    }
    return sCustomContentEnabled;
}

void Vitanum_SetCustomContentEnabled(int enabled)
{
    sCustomContentInit = 1;
    sCustomContentEnabled = enabled ? 1 : 0;
    FILE *fp = fopen("custom_content.cfg", "wb");
    if (fp) {
        fputc(sCustomContentEnabled ? '1' : '0', fp);
        fputc('\n', fp);
        fclose(fp);
    }
    if (!sCustomContentEnabled) {
        sActiveEmeraldRealm = EMERALD_REALM_NONE;
        sPendingEmeraldRealm = EMERALD_REALM_NONE;
        sInKainesSalvation = 0;
        sPendingKainesSalvation = 0;
        sDevForceBossSpawn = 0;
        sAccordCutsceneActive = 0;
        sRebornFrontierActive = 0;
        {
            extern void Vitanum_DialoguePortrait_Clear(void);
            Vitanum_DialoguePortrait_Clear();
        }
    }
    fprintf(stderr, "[custom_enc] Custom content toggled -> %s\n",
        sCustomContentEnabled ? "ENABLED" : "DISABLED");
}

void Vitanum_CustomEnc_PrepareDevBossWarp(int isKaine)
{
    if (!Vitanum_CustomContentEnabled()) return;
    sDevForceBossSpawn = 1;
    if (isKaine) {
        sPendingKainesSalvation = 1;
    }
}

void Vitanum_CustomEnc_PrepareEmeraldWarp(int realm)
{
    if (!Vitanum_CustomContentEnabled()) return;
    sPendingEmeraldRealm = realm;
}

int Vitanum_CustomWeatherOverride(int weather)
{
    if (!Vitanum_CustomContentEnabled()) return weather;
    int realm = (sPendingEmeraldRealm != EMERALD_REALM_NONE) ? sPendingEmeraldRealm : sActiveEmeraldRealm;
    if (realm == EMERALD_REALM_SKY_PILLAR_6F) {
        return 14; /* OVERWORLD_WEATHER_FOG — Spear Pillar / Mt. Coronet summit cloud fog */
    }
    if (realm == EMERALD_REALM_BIRTH_ISLAND
        || realm == EMERALD_REALM_FARAWAY_ENTRANCE
        || realm == EMERALD_REALM_FARAWAY_INTERIOR
        || (realm >= EMERALD_REALM_SKY_PILLAR_EXT && realm < EMERALD_REALM_SKY_PILLAR_6F)) {
        return 0; /* OVERWORLD_WEATHER_CLEAR — bright sunlit island & clear Sky Pillar skies */
    }
    return weather;
}

static int LoadCustomBlob(int id, const u8 **outData, u32 *outSize)
{
    if (id < 0 || id >= BLOB_COUNT) return 0;
    CustomBlob *b = &sBlobs[id];
    if (b->loaded == 0) {
        const char *bases[3] = {
            "assets/custom",
            "ux0:data/VITAnum/assets/custom",
            "app0:assets/custom"
        };
        char path[256];
        FILE *f = NULL;
        for (int i = 0; i < 3; ++i) {
            snprintf(path, sizeof(path), "%s/%s", bases[i], b->relPath);
            f = fopen(path, "rb");
            if (f) break;
        }
        if (f && fseek(f, 0, SEEK_END) == 0) {
            long sz = ftell(f);
            if (sz > 0 && sz <= 512 * 1024 && fseek(f, 0, SEEK_SET) == 0) {
                u8 *buf = (u8 *)malloc((size_t)sz);
                if (buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
                    b->data = buf;
                    b->size = (u32)sz;
                    b->loaded = 1;
                    fprintf(stderr, "[custom_enc] loaded %s (%u bytes)\n", path, (unsigned)b->size);
                } else {
                    free(buf);
                }
            }
        }
        if (f) fclose(f);
        if (b->loaded == 0) {
            b->loaded = -1;
            fprintf(stderr, "[custom_enc] missing custom asset %s\n", b->relPath);
        }
    }
    if (b->loaded == 1 && b->data && b->size > 0) {
        *outData = b->data;
        *outSize = b->size;
        return 1;
    }
    return 0;
}

#include "dialogue_portrait.inc"

int Vitanum_CustomBattle_IsZero(void)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    return (sZeroBattleActive || sKaineBattleActive || sVictoriaBattleActive || sSerraBattleActive || sZinniaBattleActive) ? 1 : 0;
}

static int IsSpearPillarHeader(int mapHeaderID);
static int IsSkyPillarInteriorRealm(int r)
{
    return (r >= EMERALD_REALM_SKY_PILLAR_1F && r <= EMERALD_REALM_SKY_PILLAR_5F);
}

u16 Vitanum_CustomFieldBGM(int mapHeaderID)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (sAccordCutsceneActive && IsSpearPillarHeader(mapHeaderID)) {
        return VITANUM_BGM_PEAK_WIND;
    }
    if (IsSkyPillarInteriorRealm(sActiveEmeraldRealm) && mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
        return VITANUM_BGM_SKY_PILLAR; /* Authentic Emerald Song 406 (Sky Pillar) */
    }
    if (sInKainesSalvation && mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
        return VITANUM_BGM_CAVE_KAINE;
    }
    if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT && mapHeaderID == MAP_HEADER_UNKNOWN_255) {
        return VITANUM_BGM_SKY_PILLAR; /* Authentic Emerald Song 406 (Sky Pillar) */
    }
    if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
        return VITANUM_BGM_SKY_PILLAR; /* Authentic Emerald Song 406 (Sky Pillar) */
    }
    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
        return SEQ_SILENCE_FIELD_sseq; /* Authentic Emerald Birth Island eerie silence (MUS_NONE) */
    }
    if ((sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE && mapHeaderID == MAP_HEADER_UNKNOWN_255)
        || (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST)) {
        return VITANUM_BGM_FARAWAY_ISLAND; /* Authentic Emerald Song 381 (Faraway Island) */
    }
    return 0;
}

int Vitanum_CustomNarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize)
{
    extern int Vitanum_DevRoomNarcOverride(int narcID, int memberIndex, const u8 **outData, u32 *outSize);
    if (Vitanum_DevRoomNarcOverride(narcID, memberIndex, outData, outSize)) return 1;
    if (!Vitanum_CustomContentEnabled()) return 0;
    /* Always-available Lunar Floetta & Mikhail dragon line assets (party, summary, PC boxes, hatch, evo, battles) */
    if (narcID == NARC_INDEX_POKETOOL__POKEGRA__PL_OTHERPOKE) {
        if (memberIndex == FLOETTE_OTHERPOKE_BACK)      return LoadCustomBlob(BLOB_FLOETTE_BACK, outData, outSize);
        if (memberIndex == FLOETTE_OTHERPOKE_FRONT)     return LoadCustomBlob(BLOB_FLOETTE_FRONT, outData, outSize);
        if (memberIndex == FLOETTE_OTHERPOKE_PAL_NORM)  return LoadCustomBlob(BLOB_FLOETTE_PAL_NORM, outData, outSize);
        if (memberIndex == FLOETTE_OTHERPOKE_PAL_SHINY) return LoadCustomBlob(BLOB_FLOETTE_PAL_SHINY, outData, outSize);
    } else if (narcID == NARC_INDEX_POKETOOL__POKEGRA__PL_POKEGRA || narcID == NARC_INDEX_POKETOOL__POKEGRA__POKEGRA) {
        if (memberIndex == MIKHAIL_BAGON_PAL_NORM)      return LoadCustomBlob(BLOB_MIKHAIL_BAGON_PAL_NORM, outData, outSize);
        if (memberIndex == MIKHAIL_BAGON_PAL_SHINY)     return LoadCustomBlob(BLOB_MIKHAIL_BAGON_PAL_SHINY, outData, outSize);
        if (memberIndex == MIKHAIL_SHELGON_PAL_NORM)    return LoadCustomBlob(BLOB_MIKHAIL_SHELGON_PAL_NORM, outData, outSize);
        if (memberIndex == MIKHAIL_SHELGON_PAL_SHINY)   return LoadCustomBlob(BLOB_MIKHAIL_SHELGON_PAL_SHINY, outData, outSize);
        if (memberIndex == MIKHAIL_SALAMENCE_PAL_NORM)  return LoadCustomBlob(BLOB_MIKHAIL_SALAMENCE_PAL_NORM, outData, outSize);
        if (memberIndex == MIKHAIL_SALAMENCE_PAL_SHINY) return LoadCustomBlob(BLOB_MIKHAIL_SALAMENCE_PAL_SHINY, outData, outSize);
    } else if (narcID == NARC_INDEX_POKETOOL__ICONGRA__PL_POKE_ICON) {
        if (memberIndex == FLOETTE_POKE_ICON_TILES)      return LoadCustomBlob(BLOB_FLOETTE_ICON, outData, outSize);
        if (memberIndex == MIKHAIL_BAGON_ICON_TILES)     return LoadCustomBlob(BLOB_MIKHAIL_BAGON_ICON, outData, outSize);
        if (memberIndex == MIKHAIL_SHELGON_ICON_TILES)   return LoadCustomBlob(BLOB_MIKHAIL_SHELGON_ICON, outData, outSize);
        if (memberIndex == MIKHAIL_SALAMENCE_ICON_TILES) return LoadCustomBlob(BLOB_MIKHAIL_SALAMENCE_ICON, outData, outSize);
    } else if (narcID == NARC_INDEX_POKETOOL__PERSONAL__PL_PERSONAL && memberIndex == FLOETTE_PERSONAL_DATA) {
        return LoadCustomBlob(BLOB_FLOETTE_PERSONAL, outData, outSize);
    }

    /* Kaine's Salvation cave geometry & moonlit tileset (ONLY when entered from Floaroma Meadow
     * or Dev Menu — Lake Verity / Verity Cavern / Mesprit stay 100% vanilla!) */
    if (sInKainesSalvation && narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_VERITY_CAVERN) {
        return LoadCustomBlob(BLOB_CAVE_LAND_543, outData, outSize);
    }
    if (sInKainesSalvation && narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_VERITY_CAVERN) {
        return LoadCustomBlob(BLOB_CAVE_TEX_52, outData, outSize);
    }
    /* Rebuilt Pokemon Emerald Legendary Maps (checked BEFORE Floaroma Meadow land_data[437]!) */
    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_BIRTH_ISLAND_LAND_444, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_BIRTH_ISLAND_TEX_53, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_BIRTH_ISLAND_AREA_BUILD_50, outData, outSize);
        }
        if (narcID == NARC_INDEX_DATA__MMODEL__MMODEL) {
            if (memberIndex == MMODEL_SOCIALITE_NSBTX) return LoadCustomBlob(BLOB_BIRTH_ISLAND_ROCK_MMODEL, outData, outSize);
            if (memberIndex == MMODEL_LADY_NSBTX)      return LoadCustomBlob(BLOB_BIRTH_ISLAND_DEOXYS_MMODEL, outData, outSize);
        }
    } else if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA) {
            if (memberIndex == 437) return LoadCustomBlob(BLOB_FARAWAY_LAND_437, outData, outSize);
            if (memberIndex == 438) return LoadCustomBlob(BLOB_FARAWAY_LAND_438, outData, outSize);
            if (memberIndex == 439) return LoadCustomBlob(BLOB_FARAWAY_LAND_439, outData, outSize);
            if (memberIndex == 440) return LoadCustomBlob(BLOB_FARAWAY_LAND_440, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_FARAWAY_TEX_53, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_FARAWAY_AREA_BUILD_50, outData, outSize);
        }
    } else if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_FARAWAY_LAND_444, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_FARAWAY_TEX_53, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_FARAWAY_AREA_BUILD_50, outData, outSize);
        }
        if (narcID == NARC_INDEX_DATA__MMODEL__MMODEL && memberIndex == MMODEL_LADY_NSBTX) {
            return LoadCustomBlob(BLOB_FARAWAY_MEW_MMODEL, outData, outSize);
        }
    } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA) {
            if (memberIndex == 437) return LoadCustomBlob(BLOB_SKY_EXT_437, outData, outSize);
            if (memberIndex == 438) return LoadCustomBlob(BLOB_SKY_EXT_438, outData, outSize);
            if (memberIndex == 439) return LoadCustomBlob(BLOB_SKY_EXT_439, outData, outSize);
            if (memberIndex == 440) return LoadCustomBlob(BLOB_SKY_EXT_440, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_SKY_TEX_53, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_SKY_AREA_BUILD_50, outData, outSize);
        }
    } else if (IsSkyPillarInteriorRealm(sActiveEmeraldRealm)) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_VERITY_CAVERN) {
            int flBlob = BLOB_SKY_1F + (sActiveEmeraldRealm - EMERALD_REALM_SKY_PILLAR_1F);
            return LoadCustomBlob(flBlob, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_VERITY_CAVERN) {
            return LoadCustomBlob(BLOB_SKY_TEX_52, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_VERITY_CAVERN) {
            return LoadCustomBlob(BLOB_SKY_AREA_BUILD_49, outData, outSize);
        }
    } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F) {
        if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_SKY_6F, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_SKY_TEX_53, outData, outSize);
        }
        if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_BUILD_MODEL__AREA_BUILD && memberIndex == AREA_BUILD_FULLMOON_FOREST) {
            return LoadCustomBlob(BLOB_SKY_AREA_BUILD_50, outData, outSize);
        }
        if (narcID == NARC_INDEX_DATA__MMODEL__MMODEL) {
            if (memberIndex == MMODEL_CYNTHIA_NSBTX) return LoadCustomBlob(BLOB_ZINNIA_MMODEL, outData, outSize);
            if (memberIndex == MMODEL_DIALGA_NSBTX)  return LoadCustomBlob(BLOB_SKY_RAYQUAZA_MMODEL, outData, outSize);
        }
    }

    /* Optional Floaroma Meadow sunken grotto entrance override (only active outside Emerald realms) */
    if (narcID == NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA && memberIndex == LAND_DATA_FLOAROMA_MEADOW_NW) {
        return LoadCustomBlob(BLOB_FLOAROMA_LAND_437, outData, outSize);
    }
    if (narcID == NARC_INDEX_FIELDDATA__AREADATA__AREA_MAP_TEX__MAP_TEX_SET && memberIndex == MAP_TEX_SET_FLOAROMA_MEADOW) {
        return LoadCustomBlob(BLOB_FLOAROMA_TEX_8, outData, outSize);
    }

    /* Accord & Celebi post-credits Spear Pillar overworld overrides */
    if (sAccordCutsceneActive && narcID == NARC_INDEX_DATA__MMODEL__MMODEL) {
        if (memberIndex == MMODEL_SOCIALITE_NSBTX) return LoadCustomBlob(BLOB_ACCORD_MMODEL, outData, outSize);
        if (memberIndex == MMODEL_LADY_NSBTX)      return LoadCustomBlob(BLOB_CELEBI_MMODEL, outData, outSize);
    }

    /* Zero overworld & battle overrides */
    if (sZeroOverworldActive && narcID == NARC_INDEX_DATA__MMODEL__MMODEL && memberIndex == MMODEL_CYNTHIA_NSBTX) {
        return LoadCustomBlob(BLOB_ZERO_MMODEL, outData, outSize);
    }
    if (sZeroBattleActive) {
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES) return LoadCustomBlob(BLOB_ZERO_TR_TILES, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL)   return LoadCustomBlob(BLOB_ZERO_TR_PAL, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN)  return LoadCustomBlob(BLOB_ZERO_TR_SCAN, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL)  return LoadCustomBlob(BLOB_ZERO_BANNER_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL) return LoadCustomBlob(BLOB_ZERO_MUG_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX) return LoadCustomBlob(BLOB_ZERO_MUG_TILES, outData, outSize);
        }
    }

    /* Kaine overworld, '?' emote, & battle overrides */
    if (sKaineOverworldActive) {
        if (narcID == NARC_INDEX_DATA__MMODEL__MMODEL && memberIndex == MMODEL_CYNTHIA_NSBTX) {
            return LoadCustomBlob(BLOB_KAINE_MMODEL, outData, outSize);
        }
        if (narcID == NARC_INDEX_DATA__MMODEL__FLDEFF && memberIndex == FLDEFF_DOUBLE_EXCLAMATION_BMD) {
            return LoadCustomBlob(BLOB_KAINE_EMOTE_QUESTION, outData, outSize);
        }
        if (narcID == NARC_INDEX_DATA__MMODEL__FLDEFF && memberIndex == FLDEFF_DOUBLE_EXCLAMATION_BTX) {
            return LoadCustomBlob(BLOB_KAINE_EMOTE_QUESTION_BTX, outData, outSize);
        }
    }
    if (sKaineBattleActive) {
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES) return LoadCustomBlob(BLOB_KAINE_TR_TILES, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL)   return LoadCustomBlob(BLOB_KAINE_TR_PAL, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN)  return LoadCustomBlob(BLOB_KAINE_TR_SCAN, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL)  return LoadCustomBlob(BLOB_KAINE_BANNER_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL) return LoadCustomBlob(BLOB_KAINE_MUG_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX) return LoadCustomBlob(BLOB_KAINE_MUG_TILES, outData, outSize);
        }
    }

    /* Pokemon Reborn Battle Frontier + Accord overworld & battle overrides */
    if (sRebornFrontierActive && narcID == NARC_INDEX_DATA__MMODEL__MMODEL) {
        if (memberIndex == MMODEL_CYNTHIA_NSBTX)   return LoadCustomBlob(BLOB_VICTORIA_MMODEL, outData, outSize);
        if (memberIndex == MMODEL_SOCIALITE_NSBTX) return LoadCustomBlob(BLOB_SERRA_MMODEL, outData, outSize);
        if (memberIndex == MMODEL_LADY_NSBTX)      return LoadCustomBlob(BLOB_ACCORD_MMODEL, outData, outSize);
    }
    if (sVictoriaBattleActive) {
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES) return LoadCustomBlob(BLOB_VICTORIA_TR_TILES, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL)   return LoadCustomBlob(BLOB_VICTORIA_TR_PAL, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN)  return LoadCustomBlob(BLOB_VICTORIA_TR_SCAN, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL)  return LoadCustomBlob(BLOB_VICTORIA_BANNER_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL) return LoadCustomBlob(BLOB_VICTORIA_MUG_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX) return LoadCustomBlob(BLOB_VICTORIA_MUG_TILES, outData, outSize);
        }
    }
    if (sSerraBattleActive) {
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES) return LoadCustomBlob(BLOB_SERRA_TR_TILES, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL)   return LoadCustomBlob(BLOB_SERRA_TR_PAL, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN)  return LoadCustomBlob(BLOB_SERRA_TR_SCAN, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL)  return LoadCustomBlob(BLOB_SERRA_BANNER_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL) return LoadCustomBlob(BLOB_SERRA_MUG_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX) return LoadCustomBlob(BLOB_SERRA_MUG_TILES, outData, outSize);
        }
    }
    if (sZinniaBattleActive) {
        if (narcID == NARC_INDEX_POKETOOL__TRGRA__TRFGRA) {
            if (memberIndex == TRFGRA_CYNTHIA_TILES) return LoadCustomBlob(BLOB_ZINNIA_TR_TILES, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_PAL)   return LoadCustomBlob(BLOB_ZINNIA_TR_PAL, outData, outSize);
            if (memberIndex == TRFGRA_CYNTHIA_SCAN)  return LoadCustomBlob(BLOB_ZINNIA_TR_SCAN, outData, outSize);
        } else if (narcID == NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT) {
            if (memberIndex == ENCEFF_CYNTHIA_BANNER_PAL)  return LoadCustomBlob(BLOB_ZINNIA_BANNER_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_PAL) return LoadCustomBlob(BLOB_ZINNIA_MUG_PAL, outData, outSize);
            if (memberIndex == ENCEFF_CYNTHIA_MUGSHOT_GFX) return LoadCustomBlob(BLOB_ZINNIA_MUG_TILES, outData, outSize);
        }
    }
    return 0;
}

/* Convert plain ASCII + UTF-8 'é' (C3 A9) and '…' (E2 80 A6) into Gen 4 Platinum charcode_t buffer. */
static void AsciiToCharCodes(const char *src, charcode_t *dst, size_t maxChars)
{
    size_t out = 0;
    const unsigned char *p = (const unsigned char *)src;
    while (*p && out + 1 < maxChars) {
        charcode_t ch = CHAR_SPACE;
        if (p[0] == 0xC3 && p[1] == 0xA9) {
            ch = CHAR_e_ACUTE;
            p += 2;
        } else if (p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0xA6) {
            ch = CHAR_ELLIPSIS;
            p += 3;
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

/* Custom species display name for Lunar Floetta (SPECIES_CELEBI, form == 1).
 * Safely respects dst->maxSize so tight buffers never trigger GF_ASSERT. */
int Vitanum_CustomMon_WriteName(String *dst, int species, int form, int withArticle)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (!dst || species != SPECIES_CELEBI || form != 1) return 0;
    if (withArticle && dst->maxSize >= 16) {
        CopyAsciiToString(dst, "a Lunar Floetta");
    } else if (dst->maxSize >= 14) {
        CopyAsciiToString(dst, "Lunar Floetta");
    } else if (dst->maxSize >= 11) {
        CopyAsciiToString(dst, "L. Floetta");
    } else {
        CopyAsciiToString(dst, "Floetta");
    }
    return 1;
}

/* Compact 64px-safe name ("L. Floetta") exclusively for the 8-tile battle HP bar
 * so the 13-char full name "Lunar Floetta" never clips against the Lv indicator. */
int Vitanum_CustomMon_WriteShortName(String *dst, BoxPokemon *boxMon)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (!dst || !boxMon) return 0;
    u32 species = BoxPokemon_GetValue(boxMon, MON_DATA_SPECIES, NULL);
    u32 form    = BoxPokemon_GetValue(boxMon, MON_DATA_FORM, NULL);
    u32 hasNick = BoxPokemon_GetValue(boxMon, MON_DATA_HAS_NICKNAME, NULL);
    if (species == SPECIES_CELEBI && form == 1 && !hasNick) {
        CopyAsciiToString(dst, "L. Floetta");
        return 1;
    }
    return 0;
}

#define VITANUM_METLOC_JIRACHI_SANCTUARY   2991u
#define VITANUM_METLOC_MARINE_CAVE         2992u
#define VITANUM_METLOC_TERRA_CAVE          2993u
#define VITANUM_METLOC_SKY_PILLAR          2994u
#define VITANUM_METLOC_NAVEL_ROCK          2995u
#define VITANUM_METLOC_SOUTHERN_ISLAND     2996u
#define VITANUM_METLOC_FARAWAY_ISLAND      2997u
#define VITANUM_METLOC_BIRTH_ISLAND        2998u
#define VITANUM_METLOC_KAINES_SALVATION    2999u

typedef struct {
    u32 id;
    const char *name;
} VitanumCustomLocationEntry;

static const VitanumCustomLocationEntry sVitanumCustomLocations[] = {
    { VITANUM_METLOC_KAINES_SALVATION,  "Kain\xC3\xA9's Salvation" },
    { VITANUM_METLOC_BIRTH_ISLAND,      "Birth Island" },
    { VITANUM_METLOC_FARAWAY_ISLAND,    "Faraway Island" },
    { VITANUM_METLOC_SOUTHERN_ISLAND,   "Southern Island" },
    { VITANUM_METLOC_NAVEL_ROCK,        "Navel Rock" },
    { VITANUM_METLOC_SKY_PILLAR,        "Sky Pillar" },
    { VITANUM_METLOC_TERRA_CAVE,        "Terra Cave" },
    { VITANUM_METLOC_MARINE_CAVE,       "Marine Cave" },
    { VITANUM_METLOC_JIRACHI_SANCTUARY, "Jirachi Sanctuary" },
};

static const char *FindCustomLocationName(u32 location)
{
    for (size_t i = 0; i < sizeof(sVitanumCustomLocations) / sizeof(sVitanumCustomLocations[0]); ++i) {
        if (sVitanumCustomLocations[i].id == location) {
            return sVitanumCustomLocations[i].name;
        }
    }
    return NULL;
}

int Vitanum_IsCustomMetLocation(u32 location)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    return FindCustomLocationName(location) != NULL;
}

/* Custom met-location display names for VITAnum custom & Emerald areas (persisted cleanly in BoxPokemon). */
int Vitanum_CustomMetLocation(u32 location, String *dst)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    const char *name = FindCustomLocationName(location);
    if (!dst || !name) return 0;
    CopyAsciiToString(dst, name);
    return 1;
}

/* Active custom map label override so catches, egg hatches, save info, map popups,
 * journal, and Hall of Fame all inherit the true custom area ID automatically. */
u32 Vitanum_CustomMapLabelTextID(int mapHeaderID)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (sInKainesSalvation && mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
        return VITANUM_METLOC_KAINES_SALVATION;
    }
    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
        return VITANUM_METLOC_BIRTH_ISLAND;
    }
    if ((sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE && mapHeaderID == MAP_HEADER_UNKNOWN_255)
        || (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST)) {
        return VITANUM_METLOC_FARAWAY_ISLAND;
    }
    if ((sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT && mapHeaderID == MAP_HEADER_UNKNOWN_255)
        || (IsSkyPillarInteriorRealm(sActiveEmeraldRealm) && mapHeaderID == MAP_HEADER_VERITY_CAVERN)
        || (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F && mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST)) {
        return VITANUM_METLOC_SKY_PILLAR;
    }
    return 0;
}

/* Shared helper for all custom non-Egg gift Pokemon so met location/date/level/version
 * and Fateful Encounter are always populated identically. */
static void Vitanum_StampGiftMetData(Pokemon *mon, u16 metLoc, u8 metLv)
{
    RTCDate date;
    GetCurrentDate(&date);
    u8 fateful = 1;
    u8 metGame = VERSION_PLATINUM;
    u8 yr = (u8)date.year, mo = (u8)date.month, dy = (u8)date.day;
    Pokemon_SetValue(mon, MON_DATA_MET_LOCATION, &metLoc);
    Pokemon_SetValue(mon, MON_DATA_MET_LEVEL, &metLv);
    Pokemon_SetValue(mon, MON_DATA_MET_YEAR, &yr);
    Pokemon_SetValue(mon, MON_DATA_MET_MONTH, &mo);
    Pokemon_SetValue(mon, MON_DATA_MET_DAY, &dy);
    Pokemon_SetValue(mon, MON_DATA_FATEFUL_ENCOUNTER, &fateful);
    Pokemon_SetValue(mon, MON_DATA_MET_GAME, &metGame);
}

/* Auto-heal any previously gifted Lunar Floetta (metLocation == 0) or previously caught
 * Birth Island Deoxys (metLocation == Fullmoon Island) in party/PC boxes. Runs once per session. */
static void Vitanum_HealLegacyLunarFloetta(SaveData *saveData)
{
    static int sHealed = 0;
    if (sHealed || !saveData) return;
    sHealed = 1;

    RTCDate date;
    GetCurrentDate(&date);
    u16 kaineLoc = VITANUM_METLOC_KAINES_SALVATION;
    u16 birthLoc = VITANUM_METLOC_BIRTH_ISLAND;
    u8 metLv = 76;
    u8 fateful = 1;
    u8 metGame = VERSION_PLATINUM;
    u8 yr = (u8)date.year, mo = (u8)date.month, dy = (u8)date.day;

    Party *party = SaveData_GetParty(saveData);
    if (party) {
        int count = Party_GetCurrentCount(party);
        for (int i = 0; i < count; ++i) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
            if (!mon) continue;
            u32 species = Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL);
            u32 form    = Pokemon_GetValue(mon, MON_DATA_FORM, NULL);
            u32 curLoc  = Pokemon_GetValue(mon, MON_DATA_MET_LOCATION, NULL);
            if (species == SPECIES_CELEBI && form == 1 && curLoc == 0) {
                Pokemon_SetValue(mon, MON_DATA_MET_LOCATION, &kaineLoc);
                Pokemon_SetValue(mon, MON_DATA_MET_LEVEL, &metLv);
                Pokemon_SetValue(mon, MON_DATA_FATEFUL_ENCOUNTER, &fateful);
                Pokemon_SetValue(mon, MON_DATA_MET_GAME, &metGame);
                if (Pokemon_GetValue(mon, MON_DATA_MET_MONTH, NULL) == 0) {
                    Pokemon_SetValue(mon, MON_DATA_MET_YEAR, &yr);
                    Pokemon_SetValue(mon, MON_DATA_MET_MONTH, &mo);
                    Pokemon_SetValue(mon, MON_DATA_MET_DAY, &dy);
                }
                fprintf(stderr, "[custom_enc] Repaired legacy Lunar Floetta met location -> Kaine's Salvation (party slot %d)\n", i);
            } else if (species == SPECIES_DEOXYS
                && Pokemon_GetValue(mon, MON_DATA_FATEFUL_ENCOUNTER, NULL) == 1
                && curLoc == LOCATION_NAME_FULLMOON_ISLAND) {
                Pokemon_SetValue(mon, MON_DATA_MET_LOCATION, &birthLoc);
                fprintf(stderr, "[custom_enc] Repaired legacy Birth Island Deoxys met location -> Birth Island (party slot %d)\n", i);
            }
        }
    }
    PCBoxes *boxes = SaveData_GetPCBoxes(saveData);
    if (boxes) {
        for (u32 b = 0; b < MAX_PC_BOXES; ++b) {
            for (u32 s = 0; s < MAX_MONS_PER_BOX; ++s) {
                BoxPokemon *bm = PCBoxes_GetBoxMonAt(boxes, b, s);
                if (!bm) continue;
                u32 species = BoxPokemon_GetValue(bm, MON_DATA_SPECIES, NULL);
                u32 form    = BoxPokemon_GetValue(bm, MON_DATA_FORM, NULL);
                u32 curLoc  = BoxPokemon_GetValue(bm, MON_DATA_MET_LOCATION, NULL);
                if (species == SPECIES_CELEBI && form == 1 && curLoc == 0) {
                    BoxPokemon_SetValue(bm, MON_DATA_MET_LOCATION, &kaineLoc);
                    BoxPokemon_SetValue(bm, MON_DATA_MET_LEVEL, &metLv);
                    BoxPokemon_SetValue(bm, MON_DATA_FATEFUL_ENCOUNTER, &fateful);
                    BoxPokemon_SetValue(bm, MON_DATA_MET_GAME, &metGame);
                    if (BoxPokemon_GetValue(bm, MON_DATA_MET_MONTH, NULL) == 0) {
                        BoxPokemon_SetValue(bm, MON_DATA_MET_YEAR, &yr);
                        BoxPokemon_SetValue(bm, MON_DATA_MET_MONTH, &mo);
                        BoxPokemon_SetValue(bm, MON_DATA_MET_DAY, &dy);
                    }
                    fprintf(stderr, "[custom_enc] Repaired legacy Lunar Floetta met location -> Kaine's Salvation (box %u slot %u)\n",
                        (unsigned)b, (unsigned)s);
                } else if (species == SPECIES_DEOXYS
                    && BoxPokemon_GetValue(bm, MON_DATA_FATEFUL_ENCOUNTER, NULL) == 1
                    && curLoc == LOCATION_NAME_FULLMOON_ISLAND) {
                    BoxPokemon_SetValue(bm, MON_DATA_MET_LOCATION, &birthLoc);
                    fprintf(stderr, "[custom_enc] Repaired legacy Birth Island Deoxys met location -> Birth Island (box %u slot %u)\n",
                        (unsigned)b, (unsigned)s);
                }
            }
        }
    }
}

/* Signature move display override: MOVE_PSYCHO_BOOST -> "Light of Ruin",
 * plus custom location names (both by custom ID 2991..2999 and active-map fallback). */
int Vitanum_CustomMessageOverride(int narcID, u32 bankID, u32 entryID, String *dst)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_MOVE_NAMES && entryID == MOVE_PSYCHO_BOOST) {
        if (dst && dst->maxSize >= 14) {
            CopyAsciiToString(dst, "Light of Ruin");
            return 1;
        }
    }
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_LOCATION_NAMES) {
        if (Vitanum_CustomMetLocation(entryID, dst)) {
            return 1;
        }
        if (sInKainesSalvation && entryID == LOCATION_NAME_VERITY_CAVERN) {
            return Vitanum_CustomMetLocation(VITANUM_METLOC_KAINES_SALVATION, dst);
        }
        if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND && entryID == LOCATION_NAME_FULLMOON_ISLAND) {
            return Vitanum_CustomMetLocation(VITANUM_METLOC_BIRTH_ISLAND, dst);
        }
    }
    return 0;
}

String *Vitanum_CustomMessageNew(int narcID, u32 bankID, u32 entryID, u32 heapID)
{
    if (!Vitanum_CustomContentEnabled()) return NULL;
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_MOVE_NAMES && entryID == MOVE_PSYCHO_BOOST) {
        String *s = String_Init(16, (enum HeapID)heapID);
        if (s) {
            CopyAsciiToString(s, "Light of Ruin");
            return s;
        }
    }
    if (narcID == NARC_INDEX_MSGDATA__PL_MSG && bankID == TEXT_BANK_LOCATION_NAMES) {
        const char *locName = FindCustomLocationName(entryID);
        if (!locName && sInKainesSalvation && entryID == LOCATION_NAME_VERITY_CAVERN) {
            locName = FindCustomLocationName(VITANUM_METLOC_KAINES_SALVATION);
        } else if (!locName && sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND && entryID == LOCATION_NAME_FULLMOON_ISLAND) {
            locName = FindCustomLocationName(VITANUM_METLOC_BIRTH_ISLAND);
        }
        if (locName) {
            String *s = String_Init(28, (enum HeapID)heapID);
            if (s) {
                CopyAsciiToString(s, locName);
                return s;
            }
        }
    }
    return NULL;
}

int Vitanum_CustomBattle_ClassNameOverride(String *dst)
{
    if (!dst) return 0;
    if (sZeroBattleActive) {
        CopyAsciiToString(dst, "Intoner");
        return 1;
    }
    if (sKaineBattleActive) {
        CopyAsciiToString(dst, "Warrior");
        return 1;
    }
    if (sVictoriaBattleActive) {
        CopyAsciiToString(dst, "Reserve Leader");
        return 1;
    }
    if (sSerraBattleActive) {
        CopyAsciiToString(dst, "Leader");
        return 1;
    }
    if (sZinniaBattleActive) {
        CopyAsciiToString(dst, "Lorekeeper");
        return 1;
    }
    return 0;
}

int Vitanum_CustomBattle_TrainerNameOverride(String *dst)
{
    if (!dst) return 0;
    if (sZeroBattleActive) {
        CopyAsciiToString(dst, "Zero");
        return 1;
    }
    if (sKaineBattleActive) {
        CopyAsciiToString(dst, "Kain\xC3\xA9");
        return 1;
    }
    if (sVictoriaBattleActive) {
        CopyAsciiToString(dst, "Victoria");
        return 1;
    }
    if (sSerraBattleActive) {
        CopyAsciiToString(dst, "Serra");
        return 1;
    }
    if (sZinniaBattleActive) {
        CopyAsciiToString(dst, "Zinnia");
        return 1;
    }
    return 0;
}

int Vitanum_CustomBattle_HasMessage(int trainerID, int msgType)
{
    (void)trainerID;
    if (sZeroBattleActive) {
        return (msgType == TRMSG_FIRST_DAMAGE || msgType == TRMSG_LAST_BATTLER || msgType == TRMSG_DEFEAT) ? 1 : 0;
    }
    if (sKaineBattleActive || sVictoriaBattleActive || sSerraBattleActive || sZinniaBattleActive) {
        return (msgType == TRMSG_LAST_BATTLER || msgType == TRMSG_DEFEAT) ? 1 : 0;
    }
    return 0;
}

int Vitanum_CustomBattle_LoadMessage(int trainerID, int msgType, String *dst)
{
    (void)trainerID;
    if (!dst) return 0;
    if (sZeroBattleActive) {
        switch (msgType) {
        case TRMSG_FIRST_DAMAGE:
            CopyAsciiToString(dst, "Tch. Annoying little brat.");
            return 1;
        case TRMSG_LAST_BATTLER:
            CopyAsciiToString(dst, "Quit screwing around, Mikhail!");
            return 1;
        case TRMSG_DEFEAT:
            CopyAsciiToString(dst, "\xE2\x80\xA6" "Dammit. Mikhail, you idiot.");
            return 1;
        default:
            return 0;
        }
    }
    if (sKaineBattleActive) {
        switch (msgType) {
        case TRMSG_LAST_BATTLER:
            CopyAsciiToString(dst, "Tch...");
            return 1;
        case TRMSG_DEFEAT:
            CopyAsciiToString(dst, "\xE2\x80\xA6");
            return 1;
        default:
            return 0;
        }
    }
    if (sVictoriaBattleActive) {
        switch (msgType) {
        case TRMSG_LAST_BATTLER:
            CopyAsciiToString(dst, "Alright-no holding back now!\nGallade, show them Apophyll's resolve!");
            return 1;
        case TRMSG_DEFEAT:
            CopyAsciiToString(dst, "Whoa... you really are the\nreal deal!");
            return 1;
        default:
            return 0;
        }
    }
    if (sSerraBattleActive) {
        switch (msgType) {
        case TRMSG_LAST_BATTLER:
            CopyAsciiToString(dst, "Beauty fades, yet frost endures.\nCome, Glaceon-show true poise.");
            return 1;
        case TRMSG_DEFEAT:
            CopyAsciiToString(dst, "So you've found success.\nHold on to it while you can.");
            return 1;
        default:
            return 0;
        }
    }
    if (sZinniaBattleActive) {
        switch (msgType) {
        case TRMSG_LAST_BATTLER:
            CopyAsciiToString(dst, "Haha! Now my blood's pumping!\nLet's soar, Salamence!");
            return 1;
        case TRMSG_DEFEAT:
            CopyAsciiToString(dst, "Aha\xE2\x80\xA6 So even in this sky,\nthe wind chooses someone else.");
            return 1;
        default:
            return 0;
        }
    }
    return 0;
}

static int IsSpearPillarHeader(int mapHeaderID)
{
    return mapHeaderID == MAP_HEADER_SPEAR_PILLAR
        || mapHeaderID == MAP_HEADER_SPEAR_PILLAR_DISTORTED
        || mapHeaderID == MAP_HEADER_SPEAR_PILLAR_DIALGA
        || mapHeaderID == MAP_HEADER_SPEAR_PILLAR_PALKIA;
}

void Vitanum_CustomMapData(void *fieldPtr)
{
    Vitanum_DialoguePortrait_Clear();
    if (!Vitanum_CustomContentEnabled()) return;
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f || !f->location || !f->mapHeaderData) return;

    const int header = f->location->mapHeaderID;
    sRebornFrontierActive = 0;
    Vitanum_HealLegacyLunarFloetta(f->saveData);
    VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;
    MapHeaderData *d = f->mapHeaderData;

    int prevHeader = -1;
    if (f->saveData) {
        FieldOverworldState *fos = SaveData_GetFieldOverworldState(f->saveData);
        if (fos) {
            Location *prevLoc = FieldOverworldState_GetPrevLocation(fos);
            if (prevLoc) prevHeader = prevLoc->mapHeaderID;
        }
    }

    if (header == MAP_HEADER_VERITY_CAVERN) {
        if (IsSkyPillarInteriorRealm(sPendingEmeraldRealm)) {
            sActiveEmeraldRealm = sPendingEmeraldRealm;
            sPendingEmeraldRealm = EMERALD_REALM_NONE;
            sInKainesSalvation = 0;
            sPendingKainesSalvation = 0;
            sSkyWarpPending = 0;
            d->localObjectEvents    = sCustomMapObjects;
            d->numLocalObjectEvents = 0;
            d->objectEvents         = sCustomMapObjects;
            d->numObjectEvents      = 0;
            d->numWarpEvents        = 0;
            d->objectViewX          = -1;
            d->objectViewZ          = -1;
            d->objectViewRadius     = -1;
            Vitanum_CustomBGM_SetSeamless(0);
            fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Sky Pillar %dF (14x14 Platinum dungeon)\n",
                sActiveEmeraldRealm - EMERALD_REALM_SKY_PILLAR_1F + 1);
            return;
        }
        if (IsSkyPillarInteriorRealm(sActiveEmeraldRealm) && prevHeader == MAP_HEADER_VERITY_CAVERN && !sPendingKainesSalvation) {
            /* Stay on current Sky Pillar interior floor across battle/menu reloads */
            sInKainesSalvation = 0;
            sSkyWarpPending = 0;
            d->localObjectEvents    = sCustomMapObjects;
            d->numLocalObjectEvents = 0;
            d->objectEvents         = sCustomMapObjects;
            d->numObjectEvents      = 0;
            d->numWarpEvents        = 0;
            d->objectViewX          = -1;
            d->objectViewZ          = -1;
            d->objectViewRadius     = -1;
            return;
        }
        sActiveEmeraldRealm = EMERALD_REALM_NONE;
        if (sPendingKainesSalvation || prevHeader == MAP_HEADER_FLOAROMA_MEADOW) {
            sInKainesSalvation = 1;
            if (vf) VarsFlags_SetFlag(vf, VITANUM_FLAG_IN_KAINES_SALVATION);
        } else if (prevHeader == MAP_HEADER_VERITY_CAVERN || prevHeader < 0) {
            sInKainesSalvation = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_IN_KAINES_SALVATION)) ? 1 : 0;
        } else {
            /* Entered from Lake Verity (or elsewhere): 100% vanilla Verity Cavern + Mesprit */
            sInKainesSalvation = 0;
            if (vf) VarsFlags_ClearFlag(vf, VITANUM_FLAG_IN_KAINES_SALVATION);
        }
        sPendingKainesSalvation = 0;
    } else {
        sInKainesSalvation = 0;
        if (vf) VarsFlags_ClearFlag(vf, VITANUM_FLAG_IN_KAINES_SALVATION);
    }

    /* Rebuilt Emerald Legendary Island Realm selection (keeps vanilla Fullmoon Island / Cresselia 100% untouched!) */
    if (header == MAP_HEADER_UNKNOWN_255) {
        if (sPendingEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT) {
            sActiveEmeraldRealm = EMERALD_REALM_SKY_PILLAR_EXT;
        } else if (sPendingEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE) {
            sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_ENTRANCE;
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT && prevHeader == MAP_HEADER_UNKNOWN_255) {
            sActiveEmeraldRealm = EMERALD_REALM_SKY_PILLAR_EXT;
        } else if (prevHeader == MAP_HEADER_FULLMOON_ISLAND_FOREST
            || prevHeader == MAP_HEADER_UNKNOWN_255) {
            sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_ENTRANCE;
        } else {
            sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_ENTRANCE; /* MAP_HEADER_UNKNOWN_255 is unused dummy in vanilla */
        }
        sPendingEmeraldRealm = EMERALD_REALM_NONE;
    } else if (header == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
        if (sPendingEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND) {
            sActiveEmeraldRealm = EMERALD_REALM_BIRTH_ISLAND;
        } else if (sPendingEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR) {
            sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_INTERIOR;
        } else if (sPendingEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F) {
            sActiveEmeraldRealm = EMERALD_REALM_SKY_PILLAR_6F;
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F && prevHeader == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
            sActiveEmeraldRealm = EMERALD_REALM_SKY_PILLAR_6F;
        } else if (prevHeader == MAP_HEADER_UNKNOWN_255 && sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE) {
            sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_INTERIOR;
        } else if (prevHeader != MAP_HEADER_FULLMOON_ISLAND_FOREST) {
            FILE *pf = fopen("birth-island-preview.enabled", "rb");
            FILE *mf = fopen("faraway-interior-preview.enabled", "rb");
            if (mf) {
                fclose(mf);
                if (pf) fclose(pf);
                sActiveEmeraldRealm = EMERALD_REALM_FARAWAY_INTERIOR;
            } else if (pf) {
                fclose(pf);
                sActiveEmeraldRealm = EMERALD_REALM_BIRTH_ISLAND;
            } else {
                sActiveEmeraldRealm = EMERALD_REALM_NONE;
            }
        }
        sPendingEmeraldRealm = EMERALD_REALM_NONE;
    } else {
        sActiveEmeraldRealm = EMERALD_REALM_NONE;
    }

    if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT) {
        sSkyWarpPending = 0;
        d->localObjectEvents    = sCustomMapObjects;
        d->numLocalObjectEvents = 0;
        d->objectEvents         = sCustomMapObjects;
        d->numObjectEvents      = 0;
        d->numWarpEvents        = 0;
        d->objectViewX          = -1;
        d->objectViewZ          = -1;
        d->objectViewRadius     = -1;
        Vitanum_CustomBGM_SetSeamless(0);
        fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Sky Pillar Exterior (2x2 64x64)\n");
        return;
    }

    if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F) {
        sSkyWarpPending = 0;
        u32 count = 0;
        /* Lorekeeper Zinnia on Sky Pillar 6F Apex summit sanctuary */
        ObjectEvent *zinnia = &sCustomMapObjects[count++];
        memset(zinnia, 0, sizeof(*zinnia));
        zinnia->localID      = ZINNIA_LOCAL_ID;
        zinnia->graphicsID   = OBJ_EVENT_GFX_CYNTHIA;
        zinnia->movementType = MOVEMENT_TYPE_LOOK_SOUTH;
        zinnia->trainerType  = 0;
        zinnia->hiddenFlag   = 0;
        zinnia->script       = VITANUM_SCRIPT_SKY_ZINNIA;
        zinnia->dir          = FACE_DOWN;
        zinnia->x            = ZINNIA_APEX_X;
        zinnia->z            = ZINNIA_APEX_Z;
        zinnia->y            = 64 * FX32_ONE;

        const int rayDone = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_RAYQUAZA_CAUGHT)) ? 1 : 0;
        if (!rayDone) {
            ObjectEvent *ray = &sCustomMapObjects[count++];
            memset(ray, 0, sizeof(*ray));
            ray->localID      = RAYQUAZA_LOCAL_ID;
            ray->graphicsID   = OBJ_EVENT_GFX_DIALGA; /* 64x64 native Platinum legendary billboard -> rayquaza_mmodel.nsbtx */
            ray->movementType = MOVEMENT_TYPE_LOOK_SOUTH;
            ray->trainerType  = 0;
            ray->hiddenFlag   = 0;
            ray->script       = VITANUM_SCRIPT_SKY_RAYQUAZA;
            ray->dir          = FACE_DOWN;
            ray->x            = RAYQUAZA_APEX_X;
            ray->z            = RAYQUAZA_APEX_Z;
            ray->y            = 64 * FX32_ONE;
        }
        d->localObjectEvents    = sCustomMapObjects;
        d->numLocalObjectEvents = count;
        d->objectEvents         = sCustomMapObjects;
        d->numObjectEvents      = count;
        d->numWarpEvents        = 0;
        d->objectViewX          = -1;
        d->objectViewZ          = -1;
        d->objectViewRadius     = -1;
        Vitanum_CustomBGM_SetSeamless(0);
        fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Sky Pillar 6F Apex (Zinnia + Rayquaza=%d)\n", !rayDone);
        return;
    }

    if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE) {
        sFarawayWarpPending = 0;
        sFarawayInteractCooldown = 0;
        d->localObjectEvents    = sCustomMapObjects;
        d->numLocalObjectEvents = 0;
        d->objectEvents         = sCustomMapObjects;
        d->numObjectEvents      = 0;
        d->numWarpEvents        = 0;
        d->objectViewX          = -1;
        d->objectViewZ          = -1;
        d->objectViewRadius     = -1;
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_FARAWAY_ISLAND);
        fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Faraway Island Entrance (2x2 64x64)\n");
        return;
    }

    if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR) {
        sMewIntroDone = 0;
        sMewX = 14;
        sMewZ = 19;
        sMewLastPX = -1;
        sMewLastPZ = -1;
        sMewGlideFrames = 0;
        sMewDir = DIR_SOUTH;
        sMewGoneThisVisit = 0;
        sFarawayWarpPending = 0;
        sFarawayInteractCooldown = 0;

        u32 count = 0;
        const int mewCaught = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_MEW_CAUGHT)) ? 1 : 0;
        if (!mewCaught) {
            ObjectEvent *mew = &sCustomMapObjects[count++];
            memset(mew, 0, sizeof(*mew));
            mew->localID      = MEW_LOCAL_ID;
            mew->graphicsID   = OBJ_EVENT_GFX_LADY;
            mew->movementType = MOVEMENT_TYPE_NONE;
            mew->trainerType  = 0;
            mew->hiddenFlag   = 0;
            mew->script       = VITANUM_SCRIPT_FARAWAY_MEW;
            mew->dir          = FACE_DOWN;
            mew->x            = sMewX;
            mew->z            = sMewZ;
            mew->y            = 32 * FX32_ONE;
        }
        d->localObjectEvents    = sCustomMapObjects;
        d->numLocalObjectEvents = count;
        d->objectEvents         = sCustomMapObjects;
        d->numObjectEvents      = count;
        d->numWarpEvents        = 0;
        d->objectViewX          = -1;
        d->objectViewZ          = -1;
        d->objectViewRadius     = -1;
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_FARAWAY_ISLAND);
        fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Faraway Island Interior (mew=%u, caught=%d)\n",
            (unsigned)count, mewCaught);
        return;
    }

    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND) {
        Vitanum_CustomBGM_SetSeamless(0);
        /* Clear vanilla Cresselia & warps on Birth Island (keep Cresselia's vanilla save flags untouched!) */
        sDeoxysPuzzleStage  = 0;
        sDeoxysStepCount    = 0;
        sDeoxysLastPlayerX  = -1;
        sDeoxysLastPlayerZ  = -1;
        sDeoxysAwakened     = 0;
        sBirthExitTriggered = 0;

        u32 count = 0;
        const int deoxysDone = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_DEOXYS_DEFEATED)) ? 1 : 0;
        if (!deoxysDone) {
            ObjectEvent *rock = &sCustomMapObjects[count++];
            memset(rock, 0, sizeof(*rock));
            rock->localID      = DEOXYS_ROCK_LOCAL_ID;
            rock->graphicsID   = OBJ_EVENT_GFX_SOCIALITE;
            rock->movementType = MOVEMENT_TYPE_NONE;
            rock->trainerType  = 0;
            rock->hiddenFlag   = 0;
            rock->script       = VITANUM_SCRIPT_BIRTH_TRIANGLE;
            rock->dir          = FACE_DOWN;
            rock->x            = sDeoxysRockCoords[0][0];
            rock->z            = sDeoxysRockCoords[0][1];
            rock->y            = 64 * FX32_ONE;

            ObjectEvent *deoxys = &sCustomMapObjects[count++];
            memset(deoxys, 0, sizeof(*deoxys));
            deoxys->localID      = DEOXYS_LOCAL_ID;
            deoxys->graphicsID   = OBJ_EVENT_GFX_LADY;
            deoxys->movementType = MOVEMENT_TYPE_NONE;
            deoxys->trainerType  = 0;
            deoxys->hiddenFlag   = 0;
            deoxys->script       = 0;
            deoxys->dir          = FACE_DOWN;
            deoxys->x            = 15;
            deoxys->z            = 3;
            deoxys->y            = 64 * FX32_ONE;
        }
        d->localObjectEvents    = sCustomMapObjects;
        d->numLocalObjectEvents = count;
        d->objectEvents         = sCustomMapObjects;
        d->numObjectEvents      = count;
        d->numWarpEvents        = 0;
        d->objectViewX          = -1;
        d->objectViewZ          = -1;
        d->objectViewRadius     = -1;
        fprintf(stderr, "[custom_enc] Loaded Emerald Realm: Birth Island (Deoxys objects=%u, done=%d)\n",
            (unsigned)count, deoxysDone);
        return;
    }

    /* Wire native Floaroma Meadow cave entrance warp[5] at (27, 21) -> Kaine's Salvation */
    if (header == MAP_HEADER_FLOAROMA_MEADOW && d->numWarpEvents < 31) {
        u32 wn = d->numWarpEvents;
        if (d->warpEvents && wn > 0) {
            memcpy(sCustomWarpEvents, d->warpEvents, wn * sizeof(WarpEvent));
        }
        WarpEvent *grottoWarp = &sCustomWarpEvents[wn];
        memset(grottoWarp, 0, sizeof(*grottoWarp));
        grottoWarp->x            = 27;
        grottoWarp->z            = 21;
        grottoWarp->destHeaderID = MAP_HEADER_VERITY_CAVERN;
        grottoWarp->destWarpID   = 0;
        d->warpEvents    = sCustomWarpEvents;
        d->numWarpEvents = wn + 1;
        fprintf(stderr, "[custom_enc] Wired Floaroma Meadow warp[%u] at (27, 21) -> Kaine's Salvation\n", (unsigned)wn);
    }

    /* Redirect Kaine's Salvation exit warp[0] back to Floaroma Meadow warp[5] at (27, 21) */
    if (sInKainesSalvation && d->numWarpEvents > 0 && d->numWarpEvents <= 32) {
        memcpy(sCustomWarpEvents, d->warpEvents, d->numWarpEvents * sizeof(WarpEvent));
        sCustomWarpEvents[0].destHeaderID = MAP_HEADER_FLOAROMA_MEADOW;
        sCustomWarpEvents[0].destWarpID   = FLOAROMA_GROTTO_WARP_ID;
        d->warpEvents = sCustomWarpEvents;
    }

    const int accordHere = sAccordCutsceneActive && IsSpearPillarHeader(header);
    const int postE4     = (vf && (SystemFlag_CheckGameCompleted(vf) || VarsFlags_CheckFlag(vf, VITANUM_FLAG_ACCORD_POST_CREDITS))) ? 1 : 0;
    const int arceusDone = (vf && (VarsFlags_CheckFlag(vf, FLAG_CAUGHT_ARCEUS) || VarsFlags_CheckFlag(vf, VITANUM_FLAG_ARCEUS_CLEARED))) ? 1 : 0;
    const int zeroDone   = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_ZERO_GIFT_RECEIVED)) ? 1 : 0;
    const int kaineDone  = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_KAINE_GIFT_RECEIVED)) ? 1 : 0;
    const int forceBoss  = sDevForceBossSpawn;
    sDevForceBossSpawn   = 0;

    sZeroOverworldActive  = (!accordHere) && IsSpearPillarHeader(header) && (forceBoss || (postE4 && arceusDone && !zeroDone));
    sKaineOverworldActive = (!accordHere) && sInKainesSalvation && (forceBoss || (postE4 && !kaineDone));
    sRebornFrontierActive = (header == MAP_HEADER_BATTLE_FRONTIER) ? 1 : 0;

    if (accordHere) {
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_PEAK_WIND);
    } else if (sInKainesSalvation) {
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_CAVE_KAINE);
    } else {
        Vitanum_CustomBGM_SetSeamless(0);
    }

    if (!accordHere && !sZeroOverworldActive && !sInKainesSalvation && !sRebornFrontierActive) return;

    u32 count = d->numLocalObjectEvents;
    if (count > 61) count = 61;
    if (accordHere) {
        /* Clear Spear Pillar story/boss NPCs during the solitary Accord post-credits stinger */
        count = 0;
        ObjectEvent *accord = &sCustomMapObjects[count++];
        memset(accord, 0, sizeof(*accord));
        accord->localID      = ACCORD_LOCAL_ID;
        accord->graphicsID   = OBJ_EVENT_GFX_SOCIALITE;
        accord->movementType = MOVEMENT_TYPE_NONE;
        accord->trainerType  = 0;
        accord->hiddenFlag   = 0;
        accord->script       = 0;
        accord->dir          = FACE_UP;
        accord->x            = 31;
        accord->z            = 55;

        ObjectEvent *celebi = &sCustomMapObjects[count++];
        memset(celebi, 0, sizeof(*celebi));
        celebi->localID      = CELEBI_LOCAL_ID;
        celebi->graphicsID   = OBJ_EVENT_GFX_LADY;
        celebi->movementType = MOVEMENT_TYPE_NONE;
        celebi->trainerType  = 0;
        celebi->hiddenFlag   = 0;
        celebi->script       = 0;
        celebi->dir          = FACE_UP;
        celebi->x            = 31;
        celebi->z            = 56;
        fprintf(stderr, "[custom_enc] Spawned Accord & Celebi for Mt. Coronet Peak post-credits cutscene\n");
    } else if (sInKainesSalvation) {
        /* Kaine's Salvation never spawns Lake Verity's Mesprit or Prof. Rowan (keeping their vanilla flags untouched!) */
        count = 0;
    } else {
        if (d->localObjectEvents && count > 0) {
            memcpy(sCustomMapObjects, d->localObjectEvents, count * sizeof(ObjectEvent));
        }
    }

    if (sZeroOverworldActive) {
        ObjectEvent *zero = &sCustomMapObjects[count];
        memset(zero, 0, sizeof(*zero));
        zero->localID      = ZERO_LOCAL_ID;
        zero->graphicsID   = OBJ_EVENT_GFX_CYNTHIA;
        zero->movementType = MOVEMENT_TYPE_LOOK_NORTH;
        zero->trainerType  = 0;
        zero->hiddenFlag   = 0;
        zero->script       = VITANUM_SCRIPT_ZERO_SPEAR_PILLAR;
        zero->dir          = FACE_UP;
        zero->x            = ZERO_SPEAR_PILLAR_X;
        zero->z            = ZERO_SPEAR_PILLAR_Z;
        count++;
        fprintf(stderr, "[custom_enc] Spawned Zero on Spear Pillar (map=%d) at (%d, %d) facing North\n",
            header, ZERO_SPEAR_PILLAR_X, ZERO_SPEAR_PILLAR_Z);
    } else if (sKaineOverworldActive) {
        ObjectEvent *kaine = &sCustomMapObjects[count];
        memset(kaine, 0, sizeof(*kaine));
        kaine->localID      = KAINE_LOCAL_ID;
        kaine->graphicsID   = OBJ_EVENT_GFX_CYNTHIA;
        kaine->movementType = MOVEMENT_TYPE_LOOK_NORTH;
        kaine->trainerType  = 0;
        kaine->hiddenFlag   = 0;
        kaine->script       = VITANUM_SCRIPT_KAINE_LUNAR_CAVE;
        kaine->dir          = FACE_UP;
        kaine->x            = KAINE_LUNAR_CAVE_X;
        kaine->z            = KAINE_LUNAR_CAVE_Z;
        kaine->y            = 16 * FX32_ONE;
        count++;
        fprintf(stderr, "[custom_enc] Spawned Kaine in Kaine's Salvation (map=%d) at (%d, %d) facing North\n",
            header, KAINE_LUNAR_CAVE_X, KAINE_LUNAR_CAVE_Z);
    } else if (sRebornFrontierActive) {
        ObjectEvent *victoria = &sCustomMapObjects[count++];
        memset(victoria, 0, sizeof(*victoria));
        victoria->localID      = VICTORIA_LOCAL_ID;
        victoria->graphicsID   = OBJ_EVENT_GFX_CYNTHIA; /* unused in Battle Frontier */
        victoria->movementType = MOVEMENT_TYPE_LOOK_SOUTH;
        victoria->trainerType  = 0;
        victoria->hiddenFlag   = 0;
        victoria->script       = VITANUM_SCRIPT_VICTORIA_BF;
        victoria->dir          = FACE_DOWN;
        victoria->x            = VICTORIA_BF_X;
        victoria->z            = VICTORIA_BF_Z;

        ObjectEvent *serra = &sCustomMapObjects[count++];
        memset(serra, 0, sizeof(*serra));
        serra->localID      = SERRA_LOCAL_ID;
        serra->graphicsID   = OBJ_EVENT_GFX_SOCIALITE; /* unused in Battle Frontier */
        serra->movementType = MOVEMENT_TYPE_LOOK_SOUTH;
        serra->trainerType  = 0;
        serra->hiddenFlag   = 0;
        serra->script       = VITANUM_SCRIPT_SERRA_BF;
        serra->dir          = FACE_DOWN;
        serra->x            = SERRA_BF_X;
        serra->z            = SERRA_BF_Z;

        ObjectEvent *accord = &sCustomMapObjects[count++];
        memset(accord, 0, sizeof(*accord));
        accord->localID      = ACCORD_LOCAL_ID;
        accord->graphicsID   = OBJ_EVENT_GFX_LADY; /* unused in Battle Frontier */
        accord->movementType = MOVEMENT_TYPE_LOOK_SOUTH;
        accord->trainerType  = 0;
        accord->hiddenFlag   = 0;
        accord->script       = VITANUM_SCRIPT_ACCORD_BF;
        accord->dir          = FACE_DOWN;
        accord->x            = ACCORD_BF_X;
        accord->z            = ACCORD_BF_Z;
        fprintf(stderr, "[custom_enc] Spawned Victoria (%d,%d), Serra (%d,%d) & Accord (%d,%d) in Battle Frontier (total objs=%u)\n",
            VICTORIA_BF_X, VICTORIA_BF_Z, SERRA_BF_X, SERRA_BF_Z, ACCORD_BF_X, ACCORD_BF_Z, (unsigned)count);
    }

    d->localObjectEvents    = sCustomMapObjects;
    d->numLocalObjectEvents = count;
    d->objectEvents         = sCustomMapObjects;
    d->numObjectEvents      = count;
    d->objectViewX          = -1;
    d->objectViewZ          = -1;
    d->objectViewRadius     = -1;
}

/* ============================================================================
 * Shared Party Builder Specs (Zero + Kaine + Lunar Floetta)
 * ============================================================================ */
typedef struct {
    u16 species;
    u8 form;
    u8 level;
    u8 ivAll;
    u16 item;
    u16 moves[4];
    const char *nickname;
} CustomMonSpec;

static const CustomMonSpec sZeroParty[6] = {
    { SPECIES_DRAGONITE, 0, 95, 31, ITEM_LUM_BERRY,
      { MOVE_OUTRAGE, MOVE_FIRE_PUNCH, MOVE_EXTREME_SPEED, MOVE_DRAGON_DANCE }, NULL },
    { SPECIES_KINGDRA, 0, 95, 31, ITEM_LEFTOVERS,
      { MOVE_DRACO_METEOR, MOVE_HYDRO_PUMP, MOVE_ICE_BEAM, MOVE_RAIN_DANCE }, NULL },
    { SPECIES_FLYGON, 0, 95, 31, ITEM_CHOICE_BAND,
      { MOVE_EARTHQUAKE, MOVE_OUTRAGE, MOVE_STONE_EDGE, MOVE_U_TURN }, NULL },
    { SPECIES_ALTARIA, 0, 95, 31, ITEM_LEFTOVERS,
      { MOVE_DRAGON_PULSE, MOVE_FLAMETHROWER, MOVE_ICE_BEAM, MOVE_ROOST }, NULL },
    { SPECIES_GARCHOMP, 0, 95, 31, ITEM_YACHE_BERRY,
      { MOVE_EARTHQUAKE, MOVE_OUTRAGE, MOVE_FIRE_FANG, MOVE_SWORDS_DANCE }, NULL },
    { SPECIES_SALAMENCE, 1, 100, 31, ITEM_LIFE_ORB,
      { MOVE_DRACO_METEOR, MOVE_FLAMETHROWER, MOVE_EARTHQUAKE, MOVE_OUTRAGE }, "Mikhail" },
};

static const CustomMonSpec sKaineParty[6] = {
    { SPECIES_ABSOL, 0, 72, 31, ITEM_SCOPE_LENS,
      { MOVE_NIGHT_SLASH, MOVE_PSYCHO_CUT, MOVE_SUCKER_PUNCH, MOVE_SWORDS_DANCE }, NULL },
    { SPECIES_WEAVILE, 0, 73, 31, ITEM_FOCUS_SASH,
      { MOVE_ICE_PUNCH, MOVE_NIGHT_SLASH, MOVE_BRICK_BREAK, MOVE_ICE_SHARD }, NULL },
    { SPECIES_FROSLASS, 0, 73, 31, ITEM_WISE_GLASSES,
      { MOVE_ICE_BEAM, MOVE_SHADOW_BALL, MOVE_THUNDERBOLT, MOVE_DESTINY_BOND }, NULL },
    { SPECIES_GARDEVOIR, 0, 74, 31, ITEM_LEFTOVERS,
      { MOVE_PSYCHIC, MOVE_THUNDERBOLT, MOVE_SHADOW_BALL, MOVE_CALM_MIND }, NULL },
    { SPECIES_GALLADE, 0, 75, 31, ITEM_EXPERT_BELT,
      { MOVE_CLOSE_COMBAT, MOVE_PSYCHO_CUT, MOVE_LEAF_BLADE, MOVE_NIGHT_SLASH }, NULL },
    /* Ace: Lunar Floetta (Eternal Flower Floette backport: BST 551, Grass/Psychic, Light of Ruin) */
    { SPECIES_CELEBI, 1, 76, 31, ITEM_LIFE_ORB,
      { MOVE_PSYCHO_BOOST, MOVE_ENERGY_BALL, MOVE_MOONLIGHT, MOVE_CALM_MIND }, NULL },
};

static void PopulateCustomMon(Pokemon *mon, const CustomMonSpec *sp, u32 pid, int isGift)
{
    Pokemon_InitWith(mon, sp->species, sp->level, sp->ivAll, TRUE, pid, OTID_NOT_SHINY, 0);
    if (sp->form != 0) {
        u8 form = sp->form;
        Pokemon_SetValue(mon, MON_DATA_FORM, &form);
        if (sp->species == SPECIES_CELEBI && sp->form == 1) {
            u8 gender = GENDER_FEMALE;
            u8 ball = ITEM_PREMIER_BALL;
            charcode_t baseNick[11];
            Pokemon_SetValue(mon, MON_DATA_GENDER, &gender);
            Pokemon_SetValue(mon, MON_DATA_POKEBALL, &ball);
            /* Store 7-char fallback in BoxPokemon.nickname with hasNickname=0 so
             * Vitanum_CustomMon_WriteName renders full "Lunar Floetta" cleanly everywhere. */
            AsciiToCharCodes("Floetta", baseNick, 11);
            Pokemon_SetValue(mon, MON_DATA_NICKNAME, baseNick);
            u8 hasNick = 0;
            Pokemon_SetValue(mon, MON_DATA_HAS_NICKNAME, &hasNick);
        }
    }
    if (!isGift) {
        u16 held = sp->item;
        Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &held);
    } else {
        charcode_t ot[8];
        u8 otGender = GENDER_FEMALE;
        AsciiToCharCodes("Kain\xC3\xA9", ot, 8);
        Pokemon_SetValue(mon, MON_DATA_OT_NAME, ot);
        Pokemon_SetValue(mon, MON_DATA_OT_GENDER, &otGender);
    }
    for (int m = 0; m < 4; ++m) {
        Pokemon_SetMoveSlot(mon, sp->moves[m], m);
    }
    if (sp->nickname) {
        charcode_t nick[12];
        AsciiToCharCodes(sp->nickname, nick, sizeof(nick) / sizeof(nick[0]));
        Pokemon_SetValue(mon, MON_DATA_NICKNAME_AND_FLAG, nick);
    }
    Pokemon_CalcLevelAndStats(mon);
}

static int IsZeroAceOnlyTest(void)
{
    FILE *f = fopen("zero-ace-only.enabled", "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

static FieldBattleDTO *BuildZeroBattleDTO(FieldSystem *fieldSystem)
{
    RadarChain_Clear(fieldSystem->chain);
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_TRAINER);
    FieldBattleDTO_Init(dto, fieldSystem);

    dto->background = BACKGROUND_MOUNTAIN;
    dto->terrain    = TERRAIN_MOUNTAIN;
    dto->trainerIDs[BATTLER_ENEMY_1] = TRAINER_CHAMPION_CYNTHIA;
    dto->trainerIDs[BATTLER_ENEMY_2] = 0;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    const int aceOnly = IsZeroAceOnlyTest();
    Trainer *tr = &dto->trainer[BATTLER_ENEMY_1];
    memset(tr, 0, sizeof(*tr));
    tr->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    tr->header.trainerType = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.sprite      = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.partySize   = aceOnly ? 2 : 6;
    tr->header.items[0]    = ITEM_FULL_RESTORE;
    tr->header.items[1]    = ITEM_FULL_RESTORE;
    tr->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT;
    tr->header.battleType  = BATTLE_TYPE_SINGLES;
    AsciiToCharCodes("Zero", tr->name, TRAINER_NAME_LEN + 1);

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    if (aceOnly) {
        CustomMonSpec lead = sZeroParty[0];
        lead.level = 5;
        PopulateCustomMon(mon, &lead, 0x5A455200u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);

        CustomMonSpec ace = sZeroParty[5];
        ace.level = 5;
        PopulateCustomMon(mon, &ace, 0x5A455205u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    } else {
        for (int i = 0; i < 6; ++i) {
            PopulateCustomMon(mon, &sZeroParty[i], 0x5A455200u + (u32)i * 0x13579u, 0);
            Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
        }
    }
    Heap_Free(mon);
    return dto;
}

static int IsKaineAceOnlyTest(void)
{
    FILE *f = fopen("kaine-ace-only.enabled", "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

static FieldBattleDTO *BuildKaineBattleDTO(FieldSystem *fieldSystem)
{
    RadarChain_Clear(fieldSystem->chain);
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_TRAINER);
    FieldBattleDTO_Init(dto, fieldSystem);

    dto->background = BACKGROUND_CAVE_3;
    dto->terrain    = TERRAIN_CAVE;
    dto->trainerIDs[BATTLER_ENEMY_1] = TRAINER_CHAMPION_CYNTHIA;
    dto->trainerIDs[BATTLER_ENEMY_2] = 0;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    const int aceOnly = IsKaineAceOnlyTest();
    Trainer *tr = &dto->trainer[BATTLER_ENEMY_1];
    memset(tr, 0, sizeof(*tr));
    tr->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    tr->header.trainerType = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.sprite      = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.partySize   = aceOnly ? 2 : 6;
    tr->header.items[0]    = ITEM_FULL_RESTORE;
    tr->header.items[1]    = ITEM_FULL_RESTORE;
    tr->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT;
    tr->header.battleType  = BATTLE_TYPE_SINGLES;
    AsciiToCharCodes("Kain\xC3\xA9", tr->name, TRAINER_NAME_LEN + 1);

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    if (aceOnly) {
        /* Fast opt-in verification mode: 1 low-level lead + Ace Lunar Floetta so we can
         * verify TRMSG_LAST_BATTLER ("Tch..."), Lunar Floetta sprite, win, and gift! */
        CustomMonSpec lead = sKaineParty[0];
        lead.level = 5;
        PopulateCustomMon(mon, &lead, 0x4B414900u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);

        CustomMonSpec ace = sKaineParty[5];
        ace.level = 5;
        PopulateCustomMon(mon, &ace, 0x4B414905u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    } else {
        for (int i = 0; i < 6; ++i) {
            PopulateCustomMon(mon, &sKaineParty[i], 0x4B414900u + (u32)i * 0x2468Bu, 0);
            Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
        }
    }
    Heap_Free(mon);
    return dto;
}

/* ============================================================================
 * Shared Overworld Message Window Helper
 * ============================================================================ */
typedef struct {
    int state;
    int page;
    u8 printerID;
    int waitFrames;
    int battleResult;
    MapObject *npcObj;
    MapObject *celebiObj;
    SysTask *animTask;
    OverworldAnimManager *emoteAnim;
    Window msgWindow;
    String *msgStr;
    int windowOpen;
    int giftDest; /* 0 = none/already claimed, 1 = party, 2 = pc box */
    int fromRunningField;
    int isSerra;
    int isRematch;
    int portraitId;
    Location returnLoc;
} CustomEncounterTaskEnv;

static int IsCustomNarratorLine(const char *text)
{
    if (!text) return 1;
    return (strncmp(text, "You received", 12) == 0
         || strncmp(text, "Your party", 10) == 0
         || strncmp(text, "Sent ", 5) == 0
         || strncmp(text, "A mysterious", 12) == 0
         || strncmp(text, "The mysterious", 14) == 0);
}

static void CustomOpenMsg(CustomEncounterTaskEnv *env, FieldSystem *f, const char *text)
{
    if (env->portraitId != VITANUM_PORTRAIT_NONE) {
        if (IsCustomNarratorLine(text)) {
            Vitanum_DialoguePortrait_SetCustom(VITANUM_PORTRAIT_NONE);
        } else {
            Vitanum_DialoguePortrait_SetCustom(env->portraitId);
        }
    }
    const Options *opts = SaveData_GetOptions(f->saveData);
    if (!env->windowOpen) {
        if (f->unk_04 && f->unk_04->mapPopup) {
            MapNamePopUp_Hide(f->unk_04->mapPopup);
        }
        if (f->signpost) {
            Signpost_DoCommand(f, SIGNPOST_CMD_REMOVE);
        }
        Bg_SetOffset(f->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_X, 0);
        Bg_SetOffset(f->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_Y, 0);
        Bg_SetPriority(BG_LAYER_MAIN_3, 0);
        Bg_ToggleLayer(BG_LAYER_MAIN_3, TRUE);
        FieldMessage_LoadTextPalettes(PAL_LOAD_MAIN_BG, TRUE);
        FieldMessage_AddWindow(f->bgConfig, &env->msgWindow, BG_LAYER_MAIN_3);
        FieldMessage_DrawWindow(&env->msgWindow, opts);
        env->windowOpen = 1;
    } else {
        FieldMessage_ClearWindow(&env->msgWindow);
    }
    if (!env->msgStr) env->msgStr = String_Init(256, HEAP_ID_FIELD2);
    CopyAsciiToString(env->msgStr, text);
    env->printerID = FieldMessage_PrintWithParams(&env->msgWindow, env->msgStr, FONT_MESSAGE, 1, TRUE, FALSE);
    Window_CopyToVRAM(&env->msgWindow);
    Bg_CopyTilemapBufferToVRAM(f->bgConfig, BG_LAYER_MAIN_3);
}

static void CustomCloseMsg(CustomEncounterTaskEnv *env)
{
    Vitanum_DialoguePortrait_Clear();
    if (env->windowOpen) {
        Window_EraseMessageBox(&env->msgWindow, FALSE);
        Window_Remove(&env->msgWindow);
        env->windowOpen = 0;
    }
    if (env->msgStr) {
        String_Free(env->msgStr);
        env->msgStr = NULL;
    }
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

/* ============================================================================
 * Zero Spear Pillar FieldTask (North-facing Intro -> Turn -> Battle -> Bagon Egg)
 * ============================================================================ */
static const char *const sZeroPreNorthLines[] = {
    "\xE2\x80\xA6Great. Another damn ruin.",
    "It's freezing up here, and I don't\neven know where the hell I am.",
};

static const char *const sZeroPreTurnLines[] = {
    "What are you staring at?",
    "Are you another disciple?",
    "Whatever, I don't need to know,\nget ready.",
};

static const char *const sZeroPostWinLines[] = {
    "\xE2\x80\xA6",
    "Yeah, yeah, you won. Happy now?",
    "Mikhail's worn out, and I'm not\nin the mood to waste more time here.",
    "Don't get cocky just because you\nbeat me once.",
};

static const char *const sZeroGiftIntroLine =
    "Here. Take this egg. Mikhail found\nit somewhere, and I don't want it.";

static int GivePlayerMikhailBagonEgg(FieldSystem *f)
{
    if (!f || !f->saveData) return 0;
    VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
    if (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_ZERO_GIFT_RECEIVED)) {
        return 0; /* Already gifted once */
    }

    Pokemon *egg = Pokemon_New(HEAP_ID_FIELD2);
    if (!egg) return 0;
    Pokemon_Init(egg);

    TrainerInfo *trainer = SaveData_GetTrainerInfo(f->saveData);
    int metLoc = MapHeader_GetMapLabelTextID(f->location ? f->location->mapHeaderID : MAP_HEADER_SPEAR_PILLAR);
    Egg_CreateEgg(egg, SPECIES_BAGON, 1, trainer, 3, metLoc);

    u8 form = 1; /* Mikhail snow-white & champagne-gold colorway (persists across hatch & evolutions!) */
    u8 iv = 31;
    u8 hatchCycles = 10; /* Faster than Bagon's vanilla 40 cycles while staying a proper Egg */
    u8 fateful = 1;
    Pokemon_SetValue(egg, MON_DATA_FORM, &form);
    Pokemon_SetValue(egg, MON_DATA_HP_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_ATK_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_DEF_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_SPEED_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_SPATK_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_SPDEF_IV, &iv);
    Pokemon_SetValue(egg, MON_DATA_FRIENDSHIP, &hatchCycles);
    Pokemon_SetValue(egg, MON_DATA_FATEFUL_ENCOUNTER, &fateful);
    Pokemon_SetMoveSlot(egg, MOVE_DRAGON_DANCE, 0);
    Pokemon_SetMoveSlot(egg, MOVE_HYDRO_PUMP, 1);
    Pokemon_SetMoveSlot(egg, MOVE_DRAGON_RUSH, 2);
    Pokemon_SetMoveSlot(egg, MOVE_RAGE, 3);

    int dest = 0;
    Party *party = SaveData_GetParty(f->saveData);
    if (party && Party_GetCurrentCount(party) < MAX_PARTY_SIZE) {
        if (Party_AddPokemon(party, egg)) {
            dest = 1;
        }
    }
    if (dest == 0) {
        PCBoxes *boxes = SaveData_GetPCBoxes(f->saveData);
        if (boxes && PCBoxes_TryStoreBoxMon(boxes, Pokemon_GetBoxPokemon(egg))) {
            dest = 2;
        }
    }
    Heap_Free(egg);

    if (dest != 0 && vf) {
        VarsFlags_SetFlag(vf, VITANUM_FLAG_ZERO_GIFT_RECEIVED);
        fprintf(stderr, "[custom_enc] Gifted Mikhail Bagon Egg (form=1, dest=%d: 1=Party, 2=PC Box)\n", dest);
    }
    return dest;
}

static BOOL FieldTask_ZeroEncounter(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);

    switch (env->state) {
    case 0: /* Keep Zero facing North toward the Spear Pillar ruins for her first 2 lines */
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (env->npcObj) {
            ov5_021ECDFC(env->npcObj, DIR_NORTH);
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        env->page = 0;
        CustomOpenMsg(env, f, sZeroPreNorthLines[0]);
        env->state = 1;
        break;

    case 1: /* Wait for north-facing line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 2;
        }
        break;

    case 2: /* Advance north-facing lines, then turn to notice the player */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sZeroPreNorthLines) / sizeof(sZeroPreNorthLines[0]))) {
                CustomOpenMsg(env, f, sZeroPreNorthLines[env->page]);
                env->state = 1;
            } else {
                if (env->npcObj) {
                    int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
                    ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
                }
                env->page = 0;
                CustomOpenMsg(env, f, sZeroPreTurnLines[0]);
                env->state = 3;
            }
        }
        break;

    case 3: /* Wait for turned confrontation line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 4;
        }
        break;

    case 4: /* Advance confrontation lines -> launch battle */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sZeroPreTurnLines) / sizeof(sZeroPreTurnLines[0]))) {
                CustomOpenMsg(env, f, sZeroPreTurnLines[env->page]);
                env->state = 3;
            } else {
                CustomCloseMsg(env);
                env->state = 5;
            }
        }
        break;

    case 5: {
        fprintf(stderr, "[custom_enc] Launching Zero Boss Battle (BGM=0x%X)\n", (unsigned)VITANUM_BGM_BATTLE_ZERO);
        sZeroBattleActive = 1;
        FieldBattleDTO *dto = BuildZeroBattleDTO(f);
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 6;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_CHAMPION_CYNTHIA, VITANUM_BGM_BATTLE_ZERO, &env->battleResult);
        return FALSE;
    }

    case 6:
        sZeroBattleActive = 0;
        if (CheckPlayerWonBattle(env->battleResult)) {
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            env->page = 0;
            CustomOpenMsg(env, f, sZeroPostWinLines[0]);
            env->state = 7;
        } else {
            CustomCloseMsg(env);
            Heap_Free(env);
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        break;

    case 7: /* Wait for post-battle line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 8;
        }
        break;

    case 8: /* Advance post-battle lines, then offer Mikhail Bagon Egg if unclaimed */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sZeroPostWinLines) / sizeof(sZeroPostWinLines[0]))) {
                CustomOpenMsg(env, f, sZeroPostWinLines[env->page]);
                env->state = 7;
            } else {
                VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
                if (!vf || !VarsFlags_CheckFlag(vf, VITANUM_FLAG_ZERO_GIFT_RECEIVED)) {
                    CustomOpenMsg(env, f, sZeroGiftIntroLine);
                    env->state = 9;
                } else {
                    CustomCloseMsg(env);
                    FieldTransition_FadeOut(task);
                    env->state = 13;
                    return FALSE;
                }
            }
        }
        break;

    case 9: /* Wait for Egg handoff line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 10;
        }
        break;

    case 10: /* Grant Mikhail Bagon Egg and show confirmation with authentic Platinum fanfare */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            env->giftDest = GivePlayerMikhailBagonEgg(f);
            if (env->giftDest == 1) {
                Sound_PlayFanfare(SEQ_FANFA4_sseq);
                CustomOpenMsg(env, f, "You received a mysterious Egg!\nThe Egg was added to your party.");
                env->state = 11;
            } else if (env->giftDest == 2) {
                Sound_PlayFanfare(SEQ_FANFA4_sseq);
                CustomOpenMsg(env, f, "You received a mysterious Egg!\nIt was sent to a PC Box.");
                env->state = 11;
            } else {
                CustomCloseMsg(env);
                MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                env->state = 15;
            }
        }
        break;

    case 11: /* Wait for Egg received confirmation text & SEQ_FANFA4 fanfare */
        if (FieldMessage_FinishedPrinting(env->printerID) && !Sound_IsBGMPausedByFanfare()) {
            env->state = 12;
        }
        break;

    case 12: /* Dismiss confirmation & fade out as Zero departs Spear Pillar */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            FieldTransition_FadeOut(task);
            env->state = 13;
            return FALSE;
        }
        break;

    case 13: /* Remove Zero during fade-out (non-rematchable) & fade back in */
        if (env->npcObj) {
            MapObject_SetHidden(env->npcObj, TRUE);
            MapObject_Delete(env->npcObj);
            env->npcObj = NULL;
        }
        FieldTransition_FadeIn(task);
        env->state = 14;
        return FALSE;

    case 14:
        MapObjectMan_UnpauseAllMovement(f->mapObjMan);
        env->state = 15;
        break;

    case 15:
        CustomCloseMsg(env);
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

/* ============================================================================
 * Kaine Lunar Tear Cave FieldTask (Verbatim Script + '?' Emote + Gift)
 * ============================================================================ */
static const char *const sKainePreNorthLines[] = {
    "\xE2\x80\xA6",
    "Where the hell am I?",
    "Emil? Nier?",
    "Goddamnit\xE2\x80\xA6",
};

static const char *const sKainePreTurnLines[] = {
    "Holy-",
    "Who are you? How did you get here?",
};

static const char *const sKainePostWinLines[] = {
    "\xE2\x80\xA6",
    "Whatever",
    "Something's not right here.",
    "I'd rather spend my time figuring\nthat out than wasting it with you.",
    "Here.",
};

static int GivePlayerLunarFloetta(FieldSystem *f)
{
    if (!f || !f->saveData) return 0;
    VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
    if (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_KAINE_GIFT_RECEIVED)) {
        return 0; /* Already gifted once */
    }

    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    if (!mon) return 0;
    PopulateCustomMon(mon, &sKaineParty[5], 0x4C554E41u, 1);
    Vitanum_StampGiftMetData(mon, VITANUM_METLOC_KAINES_SALVATION, sKaineParty[5].level);

    int dest = 0;
    Party *party = SaveData_GetParty(f->saveData);
    if (party && Party_GetCurrentCount(party) < MAX_PARTY_SIZE) {
        if (Party_AddPokemon(party, mon)) {
            dest = 1;
        }
    }
    if (dest == 0) {
        PCBoxes *boxes = SaveData_GetPCBoxes(f->saveData);
        if (boxes && PCBoxes_TryStoreBoxMon(boxes, Pokemon_GetBoxPokemon(mon))) {
            dest = 2;
        }
    }
    Heap_Free(mon);

    if (dest != 0 && vf) {
        VarsFlags_SetFlag(vf, VITANUM_FLAG_KAINE_GIFT_RECEIVED);
        fprintf(stderr, "[custom_enc] Gifted Lunar Floetta (dest=%d: 1=Party, 2=PC Box)\n", dest);
    }
    return dest;
}

static BOOL FieldTask_KaineEncounter(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);

    switch (env->state) {
    case 0: /* Pause movement, KEEP Kaine facing North wall during first 4 lines */
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (env->npcObj) {
            ov5_021ECDFC(env->npcObj, DIR_NORTH);
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        env->page = 0;
        CustomOpenMsg(env, f, sKainePreNorthLines[0]);
        env->state = 1;
        break;

    case 1: /* Wait for north-facing line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 2;
        }
        break;

    case 2: /* Advance through north-facing lines */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sKainePreNorthLines) / sizeof(sKainePreNorthLines[0]))) {
                CustomOpenMsg(env, f, sKainePreNorthLines[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                /* Pop '?' question mark emote above Kaine's head! */
                env->waitFrames = 0;
                if (env->npcObj) {
                    env->emoteAnim = ov5_021F5D8C(env->npcObj, 1, 1, 0);
                }
                env->state = 3;
            }
        }
        break;

    case 3: /* Wait for '?' emote bounce to complete, then turn around to face player! */
        env->waitFrames++;
        if ((env->emoteAnim && ov5_021F5C4C(env->emoteAnim) == 1) || env->waitFrames >= 42) {
            if (env->emoteAnim) {
                OverworldAnimManager_Finish(env->emoteAnim);
                env->emoteAnim = NULL;
            }
            if (env->npcObj) {
                int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
                ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
            }
            env->page = 0;
            CustomOpenMsg(env, f, sKainePreTurnLines[0]);
            env->state = 4;
        }
        break;

    case 4: /* Wait for turned confrontation line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 5;
        }
        break;

    case 5: /* Advance through confrontation lines -> launch battle */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sKainePreTurnLines) / sizeof(sKainePreTurnLines[0]))) {
                CustomOpenMsg(env, f, sKainePreTurnLines[env->page]);
                env->state = 4;
            } else {
                CustomCloseMsg(env);
                env->state = 6;
            }
        }
        break;

    case 6: { /* Launch Moonlit VS Cut-In + Kaine Battle with SEAMLESS Kaine / Salvation BGM! */
        fprintf(stderr, "[custom_enc] Launching Kaine Boss Battle (seamless BGM=0x%X)\n", (unsigned)VITANUM_BGM_CAVE_KAINE);
        sKaineBattleActive = 1;
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_CAVE_KAINE);
        FieldBattleDTO *dto = BuildKaineBattleDTO(f);
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 7;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_CHAMPION_CYNTHIA, VITANUM_BGM_CAVE_KAINE, &env->battleResult);
        return FALSE;
    }

    case 7: /* Returned from battle */
        sKaineBattleActive = 0;
        if (CheckPlayerWonBattle(env->battleResult)) {
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            env->page = 0;
            CustomOpenMsg(env, f, sKainePostWinLines[0]);
            env->state = 8;
        } else {
            CustomCloseMsg(env);
            if (env->emoteAnim) {
                OverworldAnimManager_Finish(env->emoteAnim);
                env->emoteAnim = NULL;
            }
            Heap_Free(env);
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        break;

    case 8: /* Wait for post-battle line to finish printing */
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 9;
        }
        break;

    case 9: /* Advance post-battle lines, then hand over Lunar Floetta */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sKainePostWinLines) / sizeof(sKainePostWinLines[0]))) {
                CustomOpenMsg(env, f, sKainePostWinLines[env->page]);
                env->state = 8;
            } else {
                env->giftDest = GivePlayerLunarFloetta(f);
                if (env->giftDest == 1) {
                    Sound_PlayFanfare(SEQ_FANFA4_sseq);
                    CustomOpenMsg(env, f, "You received Lunar Floetta!\nLunar Floetta joined your party.");
                    env->state = 10;
                } else if (env->giftDest == 2) {
                    Sound_PlayFanfare(SEQ_FANFA4_sseq);
                    CustomOpenMsg(env, f, "You received Lunar Floetta!\nIt was sent to a PC Box.");
                    env->state = 10;
                } else {
                    VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
                    CustomCloseMsg(env);
                    if (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_KAINE_GIFT_RECEIVED)) {
                        FieldTransition_FadeOut(task);
                        env->state = 12;
                        return FALSE;
                    }
                    MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                    env->state = 14;
                }
            }
        }
        break;

    case 10: /* Wait for gift confirmation text & SEQ_FANFA4 fanfare */
        if (FieldMessage_FinishedPrinting(env->printerID) && !Sound_IsBGMPausedByFanfare()) {
            env->state = 11;
        }
        break;

    case 11: /* Dismiss gift confirmation & fade out as Kaine leaves the cave */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            FieldTransition_FadeOut(task);
            env->state = 12;
            return FALSE;
        }
        break;

    case 12: /* Remove Kaine during fade-out (non-rematchable) & fade back in */
        if (env->npcObj) {
            MapObject_SetHidden(env->npcObj, TRUE);
            MapObject_Delete(env->npcObj);
            env->npcObj = NULL;
        }
        FieldTransition_FadeIn(task);
        env->state = 13;
        return FALSE;

    case 13:
        MapObjectMan_UnpauseAllMovement(f->mapObjMan);
        env->state = 14;
        break;

    case 14:
        CustomCloseMsg(env);
        if (env->emoteAnim) {
            OverworldAnimManager_Finish(env->emoteAnim);
            env->emoteAnim = NULL;
        }
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

/* ============================================================================
 * Accord + Celebi Post-Credits Stinger (Mt. Coronet Peak / Spear Pillar)
 * Triggers once right after Elite 4 + Credits, or on demand via Dev Menu.
 * ============================================================================ */
static const char *const sAccordPeakLines[] = {
    "So this is a potential branch?",
    "Interesting!",
    "I should check what else got pulled\nhere, just in case.",
    "Don't want any issues with broken\ntimelines, do we now?",
};

static const char *const sAccordCameraLines[] = {
    "Oh and you watching~",
    "You've beaten the Elite 4 Champion,\nbut that's only half the battle for now!",
    "I hope I will see you again soon~",
};

static const MapObjectAnimCmd sAccordEnterAnim[] = {
    { MOVEMENT_ACTION_WALK_NORMAL_NORTH, 9 },
    { MOVEMENT_ACTION_DELAY_15, 1 },
    { MOVEMENT_ACTION_END, 0 },
};

static const MapObjectAnimCmd sAccordLeaveAnim[] = {
    { MOVEMENT_ACTION_WALK_NORMAL_NORTH, 11 },
    { MOVEMENT_ACTION_SET_INVISIBLE, 1 },
    { MOVEMENT_ACTION_END, 0 },
};

static const MapObjectAnimCmd sCelebiEnterAnim[] = {
    { MOVEMENT_ACTION_WALK_NORMAL_NORTH, 10 },
    { MOVEMENT_ACTION_DELAY_8, 1 },
    { MOVEMENT_ACTION_FACE_WEST, 1 },
    { MOVEMENT_ACTION_DELAY_8, 1 },
    { MOVEMENT_ACTION_FACE_EAST, 1 },
    { MOVEMENT_ACTION_DELAY_8, 1 },
    { MOVEMENT_ACTION_FACE_NORTH, 1 },
    { MOVEMENT_ACTION_END, 0 },
};

static const MapObjectAnimCmd sCelebiLeaveAnim[] = {
    { MOVEMENT_ACTION_WALK_FAST_NORTH, 11 },
    { MOVEMENT_ACTION_SET_INVISIBLE, 1 },
    { MOVEMENT_ACTION_END, 0 },
};

static void AccordSetPlayerHidden(FieldSystem *f, int hidden)
{
    if (!f || !f->playerAvatar) return;
    MapObject *pObj = PlayerAvatar_GetMapObject(f->playerAvatar);
    if (pObj) {
        MapObject_SetHidden(pObj, hidden);
    }
}

static BOOL FieldTask_AccordPostCredits(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);

    switch (env->state) {
    case 0:
        if (env->fromRunningField) {
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(16);
            FieldTransition_FadeOutAndFinishMap(task);
        }
        env->state = 1;
        return FALSE;

    case 1: /* Switch to lonely Mt. Coronet Peak (Spear Pillar) dead-centered at (31, 46) with ONLY ambient wind */
        sAccordCutsceneActive = 1;
        Sound_StopWaveOutAndSequences();
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_PEAK_WIND);
        FieldBGM_PlayForMapHeader(f, MAP_HEADER_SPEAR_PILLAR);
        Vitanum_CustomBGM_TryPlay(VITANUM_BGM_PEAK_WIND);
        FieldTask_ChangeMapToLocation(task, MAP_HEADER_SPEAR_PILLAR, WARP_ID_NONE, 31, 46, FACE_UP);
        env->state = 2;
        return FALSE;

    case 2: /* Hide player, Accord, & Celebi before starting 3D map so peak starts completely empty */
        AccordSetPlayerHidden(f, TRUE);
        env->npcObj    = MapObjMan_LocalMapObjByIndex(f->mapObjMan, ACCORD_LOCAL_ID);
        env->celebiObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, CELEBI_LOCAL_ID);
        if (env->npcObj)    MapObject_SetHidden(env->npcObj, TRUE);
        if (env->celebiObj) MapObject_SetHidden(env->celebiObj, TRUE);
        FieldTransition_StartMap(task);
        env->state = 3;
        return FALSE;

    case 3: /* Re-assert visibility & fade smoothly from black (no location banner) */
        AccordSetPlayerHidden(f, TRUE);
        env->npcObj    = MapObjMan_LocalMapObjByIndex(f->mapObjMan, ACCORD_LOCAL_ID);
        env->celebiObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, CELEBI_LOCAL_ID);
        if (env->npcObj)    MapObject_SetHidden(env->npcObj, TRUE);
        if (env->celebiObj) MapObject_SetHidden(env->celebiObj, TRUE);
        FieldTransition_FadeIn(task);
        env->waitFrames = 0;
        env->state = 4;
        return FALSE;

    case 4: /* Quiet wind establishing beat on empty peak before Accord walks in from off-screen South */
        if (++env->waitFrames < 36) return FALSE;
        if (env->npcObj) {
            MapObject_SetHidden(env->npcObj, FALSE);
            env->animTask = MapObject_StartAnimation(env->npcObj, sAccordEnterAnim);
        }
        env->state = 5;
        break;

    case 5: /* Wait for Accord to walk to center of Spear Pillar */
        if (!env->animTask || MapObject_HasAnimationEnded(env->animTask)) {
            if (env->animTask) {
                MapObject_FinishAnimation(env->animTask);
                env->animTask = NULL;
            }
            env->page = 0;
            CustomOpenMsg(env, f, sAccordPeakLines[0]);
            env->state = 6;
        }
        break;

    case 6:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 7;
        }
        break;

    case 7: /* Advance Accord's branch investigation lines */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sAccordPeakLines) / sizeof(sAccordPeakLines[0]))) {
                if (env->npcObj) {
                    if (env->page == 2) ov5_021ECDFC(env->npcObj, DIR_WEST);
                    else if (env->page == 3) ov5_021ECDFC(env->npcObj, DIR_EAST);
                }
                CustomOpenMsg(env, f, sAccordPeakLines[env->page]);
                env->state = 6;
            } else {
                CustomCloseMsg(env);
                if (env->npcObj) ov5_021ECDFC(env->npcObj, DIR_SOUTH);
                env->waitFrames = 0;
                env->state = 8;
            }
        }
        break;

    case 8: /* Beat facing directly South toward the viewer */
        if (++env->waitFrames < 16) return FALSE;
        env->page = 0;
        CustomOpenMsg(env, f, sAccordCameraLines[0]);
        env->state = 9;
        break;

    case 9:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 10;
        }
        break;

    case 10: /* Advance Accord's 4th-wall address to the player */
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sAccordCameraLines) / sizeof(sAccordCameraLines[0]))) {
                CustomOpenMsg(env, f, sAccordCameraLines[env->page]);
                env->state = 9;
            } else {
                CustomCloseMsg(env);
                env->waitFrames = 0;
                env->state = 11;
            }
        }
        break;

    case 11: /* Brief pause, then Accord walks off North into the peak */
        if (++env->waitFrames < 14) return FALSE;
        if (env->npcObj) {
            env->animTask = MapObject_StartAnimation(env->npcObj, sAccordLeaveAnim);
        }
        env->state = 12;
        break;

    case 12: /* Wait for Accord to leave, then a beat of wind before Celebi follows */
        if (env->animTask) {
            if (MapObject_HasAnimationEnded(env->animTask)) {
                MapObject_FinishAnimation(env->animTask);
                env->animTask = NULL;
                if (env->npcObj) MapObject_SetHidden(env->npcObj, TRUE);
                env->waitFrames = 0;
            }
            return FALSE;
        }
        if (++env->waitFrames < 48) return FALSE;
        if (env->celebiObj) {
            MapObject_SetHidden(env->celebiObj, FALSE);
            env->animTask = MapObject_StartAnimation(env->celebiObj, sCelebiEnterAnim);
        }
        env->state = 13;
        break;

    case 13: /* Wait for Celebi to float in & look around, then play Celebi's cry */
        if (!env->animTask || MapObject_HasAnimationEnded(env->animTask)) {
            if (env->animTask) {
                MapObject_FinishAnimation(env->animTask);
                env->animTask = NULL;
            }
            Sound_PlayPokemonCry(SPECIES_CELEBI, 0);
            env->waitFrames = 0;
            env->state = 14;
        }
        break;

    case 14: /* Let Celebi's cry resonate, then dart North following Accord */
        if (++env->waitFrames < 28) return FALSE;
        if (env->celebiObj) {
            env->animTask = MapObject_StartAnimation(env->celebiObj, sCelebiLeaveAnim);
        }
        env->state = 15;
        break;

    case 15: /* Wait for Celebi to leave, fade out wind & screen */
        if (env->animTask) {
            if (MapObject_HasAnimationEnded(env->animTask)) {
                MapObject_FinishAnimation(env->animTask);
                env->animTask = NULL;
                if (env->celebiObj) MapObject_SetHidden(env->celebiObj, TRUE);
                Vitanum_CustomBGM_SetSeamless(0);
                Vitanum_CustomBGM_Stop(30);
                env->waitFrames = 0;
            }
            return FALSE;
        }
        if (++env->waitFrames < 36) return FALSE;
        FieldTransition_FadeOutAndFinishMap(task);
        env->state = 16;
        return FALSE;

    case 16: /* Cut back to Twinleaf 2F (post-E4) or saved prior location (Dev Menu replay) */
        sAccordCutsceneActive = 0;
        {
            VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
            if (vf) {
                VarsFlags_SetFlag(vf, VITANUM_FLAG_ACCORD_POST_CREDITS);
                if (!env->fromRunningField) {
                    /* Ensure post-Elite-4 bedroom spawn never re-triggers the start-of-game Barry intro */
                    VarsFlags_SetFlag(vf, 371); /* FLAG_HIDE_TWINLEAF_TOWN_PLAYER_HOUSE_2F_RIVAL */
                    u16 *rivalState = VarsFlags_GetVarAddress(vf, 16549); /* VAR_PLAYER_HOUSE_RIVAL_STATE */
                    if (rivalState && *rivalState == 0) *rivalState = 1;
                }
            }
        }
        if (env->fromRunningField && env->returnLoc.mapHeaderID > 0) {
            FieldTask_ChangeMapByLocation(task, &env->returnLoc);
        } else {
            FieldTask_ChangeMapToLocation(task, MAP_HEADER_TWINLEAF_TOWN_PLAYER_HOUSE_2F, WARP_ID_NONE, 4, 6, FACE_UP);
        }
        env->state = 17;
        return FALSE;

    case 17: /* Restore player sprite, start destination BGM, fade back in */
        AccordSetPlayerHidden(f, FALSE);
        {
            int dstMap = (env->fromRunningField && env->returnLoc.mapHeaderID > 0)
                ? env->returnLoc.mapHeaderID
                : MAP_HEADER_TWINLEAF_TOWN_PLAYER_HOUSE_2F;
            FieldBGM_PlayForMapHeader(f, dstMap);
        }
        FieldTransition_StartMapAndFadeIn(task);
        env->state = 18;
        return FALSE;

    case 18:
        AccordSetPlayerHidden(f, FALSE);
        CustomCloseMsg(env);
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

int Vitanum_TryStartAccordPostCredits(FieldTask *task, int fromRunningField)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    if (!task) return 0;
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    if (!f || !f->saveData) return 0;
    VarsFlags *vf = SaveData_GetVarsFlags(f->saveData);
    if (!fromRunningField && vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_ACCORD_POST_CREDITS)) {
        return 0; /* Already viewed after a previous Elite 4 clear */
    }
    CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
    if (!env) return 0;
    memset(env, 0, sizeof(*env));
    env->fromRunningField = fromRunningField;
    fprintf(stderr, "[custom_enc] Launching Accord + Celebi Post-Credits Cutscene (fromField=%d)\n", fromRunningField);
    FieldTask_InitJump(task, FieldTask_AccordPostCredits, env);
    return 1;
}

void Vitanum_LaunchAccordPostCreditsFromField(FieldSystem *f)
{
    if (!Vitanum_CustomContentEnabled()) return;
    if (!f || FieldSystem_IsRunningTask(f)) return;
    CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
    if (!env) return;
    memset(env, 0, sizeof(*env));
    env->fromRunningField = 1;
    if (f->location) {
        env->returnLoc = *f->location;
    }
    fprintf(stderr, "[custom_enc] Launching Accord + Celebi Post-Credits Cutscene from Dev Menu (return map=%d)\n",
        env->returnLoc.mapHeaderID);
    FieldSystem_CreateTask(f, FieldTask_AccordPostCredits, env);
}

/* ============================================================================
 * Birth Island 11-Step Deoxys Triangle Puzzle & Fateful Wild Deoxys Encounter
 * Exact Emerald ROM (BPEE 0x5B33E0 / 0x5B33F6) coordinate & step-limit logic.
 * ============================================================================ */
typedef struct {
    int state;
    int waitFrames;
    int fromX;
    int fromZ;
    int toX;
    int toZ;
    int targetDir;
    int battleResult;
    MapObject *rockObj;
    MapObject *deoxysObj;
} BirthTriangleEnv;

static void BirthSetObjTileLerp(MapObject *obj, int fromX, int fromZ, int toX, int toZ, int frame, int total, fx32 yFx)
{
    if (!obj || total <= 0) return;
    fx32 x0 = ((fromX << 4) + 8) * FX32_ONE;
    fx32 z0 = ((fromZ << 4) + 8) * FX32_ONE;
    fx32 x1 = ((toX   << 4) + 8) * FX32_ONE;
    fx32 z1 = ((toZ   << 4) + 8) * FX32_ONE;
    VecFx32 pos;
    pos.x = x0 + (fx32)(((s64)(x1 - x0) * frame) / total);
    pos.y = yFx;
    pos.z = z0 + (fx32)(((s64)(z1 - z0) * frame) / total);
    MapObject_SetPos(obj, &pos);
}

static void PlaceObjTileAtY(MapObject *obj, int x, int yHalfTiles, int z, int dir)
{
    if (!obj) return;
    MapObject_SetPosDirFromCoords(obj, x, yHalfTiles, z, dir);
    MapObject_SetXPrev(obj, x);
    MapObject_SetYPrev(obj, yHalfTiles);
    MapObject_SetZPrev(obj, z);
}

static void BirthPlaceObjTile(MapObject *obj, int x, int z, int dir)
{
    PlaceObjTileAtY(obj, x, 8, z, dir);
}

static BOOL FieldTask_BirthIslandTriangle(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    BirthTriangleEnv *env = FieldTask_GetEnv(task);

    switch (env->state) {
    case 0:
        if (!env->rockObj) {
            env->rockObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_ROCK_LOCAL_ID);
        }
        if (sDeoxysPuzzleStage < 10) {
            int cur = sDeoxysPuzzleStage;
            int nxt = cur + 1;
            env->fromX = sDeoxysRockCoords[cur][0];
            env->fromZ = sDeoxysRockCoords[cur][1];
            env->toX   = sDeoxysRockCoords[nxt][0];
            env->toZ   = sDeoxysRockCoords[nxt][1];
            env->targetDir = DeoxysStageDir(nxt);
            sDeoxysPuzzleStage = nxt;
            sDeoxysStepCount = 0;
            if (env->rockObj) {
                ov5_021ECDFC(env->rockObj, env->targetDir);
            }
            Vitanum_CustomSFX_Play("sfx/deoxys_triangle_beep.ogg");
            fprintf(stderr, "[birth_island] Triangle stage %d -> %d (%d,%d) maxSteps=%u\n",
                cur, nxt, env->toX, env->toZ, (unsigned)sDeoxysMaxSteps[nxt - 1]);
            env->waitFrames = 0;
            env->state = 1;
        } else {
            /* Stage 10 final touch: authentic Emerald awakening hum & vertical sky descent! */
            sDeoxysAwakened = 1;
            Vitanum_CustomSFX_Play("sfx/deoxys_awaken.ogg");
            fprintf(stderr, "[birth_island] Triangle stage 10 solved! Awakening Deoxys from above...\n");
            env->waitFrames = 0;
            env->state = 10;
        }
        return FALSE;

    case 1: /* Smooth 18-frame glide across plateau to next coordinate */
        env->waitFrames++;
        BirthSetObjTileLerp(env->rockObj, env->fromX, env->fromZ, env->toX, env->toZ,
            env->waitFrames, 18, 64 * FX32_ONE);
        if (env->waitFrames >= 18) {
            BirthPlaceObjTile(env->rockObj, env->toX, env->toZ, env->targetDir);
            if (f->playerAvatar) {
                sDeoxysLastPlayerX = PlayerAvatar_GetXPos(f->playerAvatar);
                sDeoxysLastPlayerZ = PlayerAvatar_GetZPos(f->playerAvatar);
            }
            Heap_Free(env);
            return TRUE;
        }
        return FALSE;

    case 10: /* 24-frame blazing triangle pulse, then triangle vanishes */
        if (++env->waitFrames < 24) return FALSE;
        if (env->rockObj) {
            MapObject_SetHidden(env->rockObj, TRUE);
            BirthPlaceObjTile(env->rockObj, 0, 0, DIR_SOUTH);
        }
        env->waitFrames = 0;
        env->state = 14;
        return FALSE;

    case 14: /* 36-frame eerie pause on empty plateau while awakening hum builds (exact Emerald pacing!) */
        if (++env->waitFrames < 36) return FALSE;
        env->deoxysObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_LOCAL_ID);
        env->toX = 15;
        {
            int pz = f->playerAvatar ? PlayerAvatar_GetZPos(f->playerAvatar) : 11;
            env->toZ = (pz <= 9) ? 8 : 9;
        }
        if (env->deoxysObj) {
            /* Position Deoxys directly above the landing tile (NEVER through the northern tree!) */
            BirthPlaceObjTile(env->deoxysObj, env->toX, env->toZ, DIR_SOUTH);
            MapObject_SetHeightCalculationDisabled(env->deoxysObj, TRUE);
            BirthSetObjTileLerp(env->deoxysObj, env->toX, env->toZ, env->toX, env->toZ, 0, 1, 248 * FX32_ONE);
            MapObject_SetHidden(env->deoxysObj, FALSE);
        }
        env->waitFrames = 0;
        env->state = 11;
        return FALSE;

    case 11: /* 72-frame dramatic vertical descent STRAIGHT DOWN from outer space (Y=+248 -> Y=+64)! */
        env->waitFrames++;
        {
            fx32 yStart = 248 * FX32_ONE;
            fx32 yEnd   =  64 * FX32_ONE;
            fx32 yCur   = yStart + (fx32)(((s64)(yEnd - yStart) * env->waitFrames) / 72);
            BirthSetObjTileLerp(env->deoxysObj, env->toX, env->toZ, env->toX, env->toZ, 0, 1, yCur);
        }
        if (env->waitFrames >= 72) {
            if (env->deoxysObj) {
                MapObject_SetHeightCalculationDisabled(env->deoxysObj, FALSE);
                BirthPlaceObjTile(env->deoxysObj, env->toX, env->toZ, DIR_SOUTH);
            }
            env->waitFrames = 0;
            env->state = 15;
        }
        return FALSE;

    case 15: /* Brief beat after touchdown, then Deoxys cries! */
        if (++env->waitFrames < 18) return FALSE;
        Sound_PlayPokemonCry(SPECIES_DEOXYS, 0);
        env->waitFrames = 0;
        env->state = 12;
        return FALSE;

    case 12: /* Beat for Deoxys's cry before launching wild fateful legendary battle with TRUE Battle! Deoxys BGM */
        if (++env->waitFrames < 36) return FALSE;
        Vitanum_CustomSFX_Stop();
        env->state = 13;
        Encounter_NewFatefulVsSpeciesWithBGM(task, SPECIES_DEOXYS, 70, &env->battleResult, TRUE, VITANUM_BGM_BATTLE_DEOXYS);
        return FALSE;

    case 13: /* Post-battle resolution (catch/win/flee/whiteout) */
        if (env->battleResult == BATTLE_RESULT_LOSE || env->battleResult == BATTLE_RESULT_DRAW) {
            Heap_Free(env);
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        if (env->battleResult == BATTLE_RESULT_WIN || env->battleResult == BATTLE_RESULT_CAPTURED_MON) {
            VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;
            if (vf) {
                VarsFlags_SetFlag(vf, VITANUM_FLAG_DEOXYS_DEFEATED);
            }
            /* Deoxys was ALREADY hidden while the screen was black in Vitanum_OnBattleReturnBeforeFadeIn! */
            Heap_Free(env);
            return TRUE;
        }
        /* Player fled: Deoxys cries and ascends smoothly back up into space (never pops out!) */
        if (!env->deoxysObj) {
            env->deoxysObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_LOCAL_ID);
        }
        if (env->deoxysObj) {
            Sound_PlayPokemonCry(SPECIES_DEOXYS, 0);
            MapObject_SetHeightCalculationDisabled(env->deoxysObj, TRUE);
            env->waitFrames = 0;
            env->state = 16;
            return FALSE;
        }
        Heap_Free(env);
        return TRUE;

    case 16: /* Smooth 48-frame upward ascent back into the sky if player fled */
        env->waitFrames++;
        if (env->deoxysObj) {
            fx32 yStart =  64 * FX32_ONE;
            fx32 yEnd   = 248 * FX32_ONE;
            fx32 yCur   = yStart + (fx32)(((s64)(yEnd - yStart) * env->waitFrames) / 48);
            BirthSetObjTileLerp(env->deoxysObj, env->toX, env->toZ, env->toX, env->toZ, 0, 1, yCur);
        }
        if (env->waitFrames >= 48) {
            if (env->deoxysObj) {
                MapObject_SetHidden(env->deoxysObj, TRUE);
                MapObject_SetHeightCalculationDisabled(env->deoxysObj, FALSE);
                BirthPlaceObjTile(env->deoxysObj, 0, 0, DIR_SOUTH);
            }
            Heap_Free(env);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* Called by engine/src/encounter.c right after battle ends and map objects reload,
 * WHILE THE SCREEN IS STILL BLACK (before FieldTransition_FadeIn), so caught/defeated
 * legendaries (Deoxys, Mew, etc.) NEVER pop out of existence in front of the player! */
void Vitanum_OnBattleReturnBeforeFadeIn(void *fieldPtr, int resultMask)
{
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f || !f->mapObjMan) return;

    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND) {
        if (resultMask == BATTLE_RESULT_CAPTURED_MON || resultMask == BATTLE_RESULT_WIN) {
            MapObject *deox = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_LOCAL_ID);
            if (deox) {
                MapObject_SetHidden(deox, TRUE);
                BirthPlaceObjTile(deox, 0, 0, DIR_SOUTH);
            }
            MapObject *rock = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_ROCK_LOCAL_ID);
            if (rock) {
                MapObject_SetHidden(rock, TRUE);
                BirthPlaceObjTile(rock, 0, 0, DIR_SOUTH);
            }
        }
    } else if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR) {
        if (resultMask == BATTLE_RESULT_CAPTURED_MON || resultMask == BATTLE_RESULT_WIN) {
            sMewGoneThisVisit = 1;
            MapObject *mew = MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID);
            if (mew) {
                MapObject_SetHidden(mew, TRUE);
                PlaceObjTileAtY(mew, 0, 4, 0, DIR_SOUTH);
            }
        }
    }
}

static BOOL FieldTask_BirthIslandReset(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    BirthTriangleEnv *env = FieldTask_GetEnv(task);
    if (env->state == 0) {
        if (!env->rockObj) {
            env->rockObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_ROCK_LOCAL_ID);
        }
        if (env->rockObj) {
            ov5_021ECDFC(env->rockObj, DIR_SOUTH);
        }
        Sound_PlayEffect(SEQ_SE_DP_WALL_HIT2_sseq);
        env->state = 1;
        env->waitFrames = 0;
        return FALSE;
    }
    env->waitFrames++;
    BirthSetObjTileLerp(env->rockObj, env->fromX, env->fromZ, 15, 12, env->waitFrames, 16, 64 * FX32_ONE);
    if (env->waitFrames >= 16) {
        BirthPlaceObjTile(env->rockObj, 15, 12, DIR_SOUTH);
        if (f->playerAvatar) {
            sDeoxysLastPlayerX = PlayerAvatar_GetXPos(f->playerAvatar);
            sDeoxysLastPlayerZ = PlayerAvatar_GetZPos(f->playerAvatar);
        }
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

static BOOL FieldTask_BirthIslandExit(FieldTask *task)
{
    BirthTriangleEnv *env = FieldTask_GetEnv(task);
    if (env->state == 0) {
        Sound_PlayEffect(SEQ_SE_DP_TELE2_sseq);
        env->state = 1;
        sActiveEmeraldRealm = EMERALD_REALM_NONE;
        Vitanum_CustomBGM_SetSeamless(0);
        FieldTask_StartMapChangeFull(task, MAP_HEADER_CANALAVE_CITY, WARP_ID_NONE, 62, 754, FACE_UP);
        return FALSE;
    }
    Heap_Free(env);
    return TRUE;
}

typedef struct {
    int state;
    int targetMap;
    int targetRealm;
    int tx;
    int tz;
    int dir;
} EmeraldWarpEnv;

static BOOL FieldTask_EmeraldWarp(FieldTask *task)
{
    EmeraldWarpEnv *env = FieldTask_GetEnv(task);
    if (env->state == 0) {
        env->state = 1;
        if (env->targetRealm == EMERALD_REALM_NONE) {
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            sPendingEmeraldRealm = EMERALD_REALM_NONE;
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(20);
        } else {
            sPendingEmeraldRealm = env->targetRealm;
        }
        FieldTask_StartMapChangeFull(task, env->targetMap, WARP_ID_NONE, env->tx, env->tz, env->dir);
        return FALSE;
    }
    Heap_Free(env);
    return TRUE;
}

static void LaunchEmeraldWarp(FieldSystem *f, int targetMap, int targetRealm, int tx, int tz, int dir)
{
    EmeraldWarpEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
    if (!env) return;
    memset(env, 0, sizeof(*env));
    env->targetMap = targetMap;
    env->targetRealm = targetRealm;
    env->tx = tx;
    env->tz = tz;
    env->dir = dir;
    FieldSystem_CreateTask(f, FieldTask_EmeraldWarp, env);
}

/* Verbatim Pokemon Emerald Faraway Island weathered wooden sign (0x82C6D5A — Mr. Fuji's note) */
static const char *const sFarawaySignPages[] = {
    "The writing is fading as if it was\nwritten a long time ago" "\xE2\x80\xA6",
    "\"" "\xE2\x80\xA6" "ber, 6th day\nIf any human" "\xE2\x80\xA6" " sets foot here" "\xE2\x80\xA6" "\"",
    "\"again" "\xE2\x80\xA6" " et it be a kindhearted pers" "\xE2\x80\xA6" "\"",
    "\"" "\xE2\x80\xA6" "ith that hope, I depar" "\xE2\x80\xA6" "\"",
};

static BOOL FieldTask_FarawaySign(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        env->page = 0;
        CustomOpenMsg(env, f, sFarawaySignPages[0]);
        env->state = 1;
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < (int)(sizeof(sFarawaySignPages) / sizeof(sFarawaySignPages[0]))) {
                CustomOpenMsg(env, f, sFarawaySignPages[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                sFarawayInteractCooldown = 15;
                Heap_Free(env);
                return TRUE;
            }
        }
        break;
    }
    return FALSE;
}

static BOOL FieldTask_FarawayPierPrompt(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        CustomOpenMsg(env, f, "Return to Canalave City?\nPress A to depart, or B to stay.");
        env->state = 1;
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & PAD_BUTTON_A) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            sFarawayWarpPending = 1;
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            sPendingEmeraldRealm = EMERALD_REALM_NONE;
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(20);
            env->state = 3;
            FieldTask_StartMapChangeFull(task, MAP_HEADER_CANALAVE_CITY, WARP_ID_NONE, 62, 754, FACE_UP);
            return FALSE;
        }
        if (gSystem.pressedKeys & PAD_BUTTON_B) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            sFarawayInteractCooldown = 15;
            Heap_Free(env);
            return TRUE;
        }
        break;
    case 3:
        Heap_Free(env);
        return TRUE;
    }
    return FALSE;
}

/* Authentic Faraway Island Interior Mew Encounter (Verbatim "Myuu..." + Lv. 30 Fateful Wild Mew + Original Emerald Song 553) */
static BOOL FieldTask_FarawayMewEncounter(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (env->npcObj && f->playerAvatar) {
            int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
            ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
        }
        Sound_PlayPokemonCry(SPECIES_MEW, 0);
        CustomOpenMsg(env, f, "Myuu\xE2\x80\xA6");
        env->state = 1;
        break;
    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;
    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            CustomCloseMsg(env);
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            env->state = 3;
            Encounter_NewFatefulVsSpeciesWithBGM(task, SPECIES_MEW, 30, &env->battleResult, TRUE, VITANUM_BGM_BATTLE_MEW);
            return FALSE;
        }
        break;
    case 3:
        if (env->battleResult == BATTLE_RESULT_LOSE || env->battleResult == BATTLE_RESULT_DRAW) {
            Heap_Free(env);
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            Vitanum_CustomBGM_SetSeamless(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        Vitanum_CustomBGM_SetSeamless(VITANUM_BGM_FARAWAY_ISLAND);
        Vitanum_CustomBGM_TryPlay(VITANUM_BGM_FARAWAY_ISLAND);
        if (env->battleResult == BATTLE_RESULT_CAPTURED_MON) {
            VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;
            if (vf) VarsFlags_SetFlag(vf, VITANUM_FLAG_MEW_CAUGHT);
            sMewGoneThisVisit = 1;
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        /* Defeated or fled: hide Mew cleanly & show verbatim Emerald message */
        sMewGoneThisVisit = 1;
        if (!env->npcObj && f->mapObjMan) {
            env->npcObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID);
        }
        if (env->npcObj) {
            MapObject_SetHidden(env->npcObj, TRUE);
            PlaceObjTileAtY(env->npcObj, 0, 4, 0, DIR_SOUTH);
        }
        CustomOpenMsg(env, f, "The feeling of being watched faded\xE2\x80\xA6");
        env->state = 4;
        break;
    case 4:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 5;
        break;
    case 5:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            CustomCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            sFarawayInteractCooldown = 15;
            Heap_Free(env);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static int IsFarawayInteriorMewWalkable(int x, int z)
{
    /* Iconic Faraway Interior tall-grass clearing (Emerald x=7..19, y=7..16 -> Platinum X=8..20, Z=10..19) */
    if (x < 8 || x > 20 || z < 10 || z > 19) return 0;
    /* 4 native boulders inside the clearing: (10,13), (15,12), (19,12), (14,16) */
    if ((x == 10 && z == 13) || (x == 15 && z == 12) || (x == 19 && z == 12) || (x == 14 && z == 16)) return 0;
    /* Corner trees trimming the clearing edges */
    if (z == 10 && x == 8) return 0;
    if (z == 18 && (x <= 9 || x >= 19)) return 0;
    if (z == 19 && (x <= 11 || x >= 17)) return 0;
    return 1;
}

void Vitanum_EmeraldRealmFieldTick(void *fieldPtr)
{
    if (!Vitanum_CustomContentEnabled()) return;
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f || !f->runningFieldMap || !f->location || !f->playerAvatar) return;

    /* ---- 1. Birth Island (Deoxys + South Rock Climb + Mt. Coronet Space Rift Portal) ---- */
    if (sActiveEmeraldRealm == EMERALD_REALM_BIRTH_ISLAND) {
        if (f->location->mapHeaderID != MAP_HEADER_FULLMOON_ISLAND_FOREST) return;

        /* Keep Deoxys hidden until stage 10 awakens it */
        if (!sDeoxysAwakened && f->mapObjMan) {
            MapObject *deox = MapObjMan_LocalMapObjByIndex(f->mapObjMan, DEOXYS_LOCAL_ID);
            if (deox && !MapObject_IsHidden(deox)) {
                MapObject_SetHidden(deox, TRUE);
            }
        }

        if (FieldSystem_IsRunningTask(f)) return;

        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);
        int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);

        /* Interact with Mt. Coronet Space Rift Portal at (15, 23) to return to Sinnoh */
        if (!sBirthExitTriggered && (gSystem.pressedKeys & PAD_BUTTON_A)) {
            int fx = px + (pdir == DIR_EAST ? 1 : pdir == DIR_WEST ? -1 : 0);
            int fz = pz + (pdir == DIR_SOUTH ? 1 : pdir == DIR_NORTH ? -1 : 0);
            if (fx == 15 && fz == 23) {
                sBirthExitTriggered = 1;
                BirthTriangleEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
                if (env) {
                    memset(env, 0, sizeof(*env));
                    FieldSystem_CreateTask(f, FieldTask_BirthIslandExit, env);
                }
                return;
            }
        }

        if (sDeoxysLastPlayerX < 0) {
            sDeoxysLastPlayerX = px;
            sDeoxysLastPlayerZ = pz;
            return;
        }

        if (px != sDeoxysLastPlayerX || pz != sDeoxysLastPlayerZ) {
            int dx = px - sDeoxysLastPlayerX; if (dx < 0) dx = -dx;
            int dz = pz - sDeoxysLastPlayerZ; if (dz < 0) dz = -dz;
            sDeoxysLastPlayerX = px;
            sDeoxysLastPlayerZ = pz;

            if (sDeoxysPuzzleStage > 0 && sDeoxysPuzzleStage <= 10 && !sDeoxysAwakened) {
                sDeoxysStepCount += (dx + dz);
            }
        }
        return;
    }

    /* ---- 2. Faraway Island Entrance (2x2 64x64: Pier, Cliffs, Mr. Fuji Sign, Jungle Doorway) ---- */
    if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_ENTRANCE) {
        if (f->location->mapHeaderID != MAP_HEADER_UNKNOWN_255) return;
        if (sFarawayInteractCooldown > 0) sFarawayInteractCooldown--;
        if (FieldSystem_IsRunningTask(f) || sFarawayWarpPending) return;

        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);
        int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);

        /* Jungle opening warp at Emerald (22..23, 7) -> Platinum (38..39, 22) -> Faraway Interior! */
        if ((px == 38 || px == 39) && pz == 22) {
            sFarawayWarpPending = 1;
            int destX = (px == 38) ? 13 : 14;
            LaunchEmeraldWarp(f, MAP_HEADER_FULLMOON_ISLAND_FOREST, EMERALD_REALM_FARAWAY_INTERIOR, destX, 21, FACE_UP);
            return;
        }

        if (sFarawayInteractCooldown > 0) return;

        /* Pier boarding plank return at (29..30, 54) pressing A facing South (with prompt!) */
        if ((px == 29 || px == 30) && pz == 54 && pdir == DIR_SOUTH && (gSystem.pressedKeys & PAD_BUTTON_A)) {
            CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
            if (env) {
                memset(env, 0, sizeof(*env));
                FieldSystem_CreateTask(f, FieldTask_FarawayPierPrompt, env);
            }
            return;
        }

        /* Weathered wooden sign (Mr. Fuji's note) at Emerald (3, 32) -> Platinum (19, 47) */
        if (gSystem.pressedKeys & PAD_BUTTON_A) {
            int fx = px + (pdir == DIR_EAST ? 1 : pdir == DIR_WEST ? -1 : 0);
            int fz = pz + (pdir == DIR_SOUTH ? 1 : pdir == DIR_NORTH ? -1 : 0);
            if (fx == 19 && fz == 47) {
                CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
                if (env) {
                    memset(env, 0, sizeof(*env));
                    FieldSystem_CreateTask(f, FieldTask_FarawaySign, env);
                }
                return;
            }
        }
        return;
    }

    /* ---- 3. Faraway Island Interior (Mew Hide-and-Seek Tall Grass Sanctuary) ---- */
    if (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR) {
        if (f->location->mapHeaderID != MAP_HEADER_FULLMOON_ISLAND_FOREST) return;
        if (sFarawayInteractCooldown > 0) sFarawayInteractCooldown--;

        /* Advance any active smooth Mew glide through the tall grass at exact Y_INT = 32 (y=4 half-tiles!) */
        if (sMewGlideFrames > 0 && f->mapObjMan) {
            MapObject *mew = MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID);
            if (mew) {
                if (sMewGlideFrames == 1) {
                    MapObject_SetHeightCalculationDisabled(mew, TRUE);
                    ov5_021ECDFC(mew, sMewDir);
                }
                BirthSetObjTileLerp(mew, sMewFromX, sMewFromZ, sMewToX, sMewToZ,
                    sMewGlideFrames, 10, 32 * FX32_ONE);
                sMewGlideFrames++;
                if (sMewGlideFrames > 10) {
                    sMewX = sMewToX;
                    sMewZ = sMewToZ;
                    MapObject_SetHeightCalculationDisabled(mew, FALSE);
                    PlaceObjTileAtY(mew, sMewX, 4, sMewZ, sMewDir);
                    sMewGlideFrames = 0;
                }
            } else {
                sMewGlideFrames = 0;
            }
        }

        if (FieldSystem_IsRunningTask(f) || sFarawayWarpPending) return;

        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);
        int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);

        /* South exit doorway at Emerald (12..13, 19) -> Platinum (13..14, 22) -> Faraway Entrance! */
        if ((px == 13 || px == 14) && pz >= 22) {
            sFarawayWarpPending = 1;
            int destX = (px == 13) ? 38 : 39;
            LaunchEmeraldWarp(f, MAP_HEADER_UNKNOWN_255, EMERALD_REALM_FARAWAY_ENTRANCE, destX, 23, FACE_DOWN);
            return;
        }

        if (sMewGoneThisVisit) return;
        VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;
        if (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_MEW_CAUGHT)) return;

        /* Direct A-button fallback when facing Mew (in addition to native MapObject script hook!) */
        if (sFarawayInteractCooldown == 0 && sMewGlideFrames == 0 && (gSystem.pressedKeys & PAD_BUTTON_A)) {
            int fx = px + (pdir == DIR_EAST ? 1 : pdir == DIR_WEST ? -1 : 0);
            int fz = pz + (pdir == DIR_SOUTH ? 1 : pdir == DIR_NORTH ? -1 : 0);
            if (fx == sMewX && fz == sMewZ) {
                MapObject *mew = f->mapObjMan ? MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID) : NULL;
                CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
                if (env) {
                    memset(env, 0, sizeof(*env));
                    env->npcObj = mew;
                    FieldSystem_CreateTask(f, FieldTask_FarawayMewEncounter, env);
                }
                return;
            }
        }

        if (sMewLastPX < 0) {
            sMewLastPX = px;
            sMewLastPZ = pz;
            return;
        }

        if (px != sMewLastPX || pz != sMewLastPZ) {
            sMewLastPX = px;
            sMewLastPZ = pz;

            if (sMewGlideFrames > 0) return;

            /* First step inside clearing: Mew spots player, cries, and darts north into the tall grass! */
            if (!sMewIntroDone && pz <= 20) {
                sMewIntroDone = 1;
                Sound_PlayPokemonCry(SPECIES_MEW, 0);
                sMewFromX = sMewX; sMewFromZ = sMewZ;
                sMewToX = 14; sMewToZ = 15;
                sMewDir = DIR_NORTH;
                sMewGlideFrames = 1;
                return;
            }

            /* Authentic hide-and-seek AI: when player approaches within Manhattan dist <= 5,
             * Mew hops 1 tile away through the tall grass (dodging boulders until cornered!). */
            if (sMewIntroDone) {
                int curDist = (px > sMewX ? px - sMewX : sMewX - px) + (pz > sMewZ ? pz - sMewZ : sMewZ - pz);
                if (curDist >= 2 && curDist <= 5) {
                    static const int kDX[4] = { 0, 0, -1, 1 };
                    static const int kDZ[4] = { -1, 1, 0, 0 };
                    static const int kDir[4] = { DIR_NORTH, DIR_SOUTH, DIR_WEST, DIR_EAST };
                    int bestIdx = -1;
                    int bestScore = curDist * 10;
                    for (int i = 0; i < 4; ++i) {
                        int nx = sMewX + kDX[i];
                        int nz = sMewZ + kDZ[i];
                        if ((nx == px && nz == pz) || !IsFarawayInteriorMewWalkable(nx, nz)) continue;
                        int nd = (px > nx ? px - nx : nx - px) + (pz > nz ? pz - nz : nz - pz);
                        int score = nd * 10;
                        /* Slight preference to stay inside tall grass rows z=11..17 rather than outer rims */
                        if (nz >= 11 && nz <= 17 && nx >= 9 && nx <= 19) score += 3;
                        if (score > bestScore) {
                            bestScore = score;
                            bestIdx = i;
                        }
                    }
                    if (bestIdx >= 0) {
                        sMewFromX = sMewX; sMewFromZ = sMewZ;
                        sMewToX = sMewX + kDX[bestIdx];
                        sMewToZ = sMewZ + kDZ[bestIdx];
                        sMewDir = kDir[bestIdx];
                        sMewGlideFrames = 1;
                        Sound_PlayEffect(SEQ_SE_DP_ZUPO_sseq);
                    }
                }
            }
        }
        return;
    }

    /* ---- 4. Sky Pillar (Exterior <-> 1F <-> 2F <-> 3F <-> 4F <-> 5F <-> 6F Apex) ---- */
    if (sActiveEmeraldRealm >= EMERALD_REALM_SKY_PILLAR_EXT && sActiveEmeraldRealm <= EMERALD_REALM_SKY_PILLAR_6F) {
        if (FieldSystem_IsRunningTask(f) || sSkyWarpPending) return;
        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);

        if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_EXT && f->location->mapHeaderID == MAP_HEADER_UNKNOWN_255) {
            if (px == 32 && pz == 25) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_1F, 15, 21, FACE_UP);
                return;
            }
            if (px == 32 && pz == 35) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_SPEAR_PILLAR, EMERALD_REALM_NONE, 31, 52, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_1F && f->location->mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
            if ((px == 15 || px == 16) && pz == 22) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_UNKNOWN_255, EMERALD_REALM_SKY_PILLAR_EXT, 32, 26, FACE_DOWN);
                return;
            }
            if (px == 19 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_2F, 19, 11, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_2F && f->location->mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
            if (px == 19 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_1F, 19, 11, FACE_DOWN);
                return;
            }
            if (px == 12 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_3F, 12, 11, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_3F && f->location->mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
            if (px == 12 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_2F, 12, 11, FACE_DOWN);
                return;
            }
            if (px == 20 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_4F, 20, 11, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_4F && f->location->mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
            if (px == 20 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_3F, 20, 11, FACE_DOWN);
                return;
            }
            if (px == 12 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_5F, 12, 11, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_5F && f->location->mapHeaderID == MAP_HEADER_VERITY_CAVERN) {
            if (px == 12 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_4F, 12, 11, FACE_DOWN);
                return;
            }
            if (px == 19 && pz == 10) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_FULLMOON_ISLAND_FOREST, EMERALD_REALM_SKY_PILLAR_6F, 18, 19, FACE_DOWN);
                return;
            }
        } else if (sActiveEmeraldRealm == EMERALD_REALM_SKY_PILLAR_6F && f->location->mapHeaderID == MAP_HEADER_FULLMOON_ISLAND_FOREST) {
            if (px == 18 && pz == 18) {
                sSkyWarpPending = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_5F, 19, 11, FACE_DOWN);
                return;
            }
        }
    }
}

static const CustomMonSpec sVictoriaParty[6] = {
    { SPECIES_HARIYAMA, 0, 80, 31, ITEM_FLAME_ORB,
      { MOVE_FAKE_OUT, MOVE_CLOSE_COMBAT, MOVE_BULLET_PUNCH, MOVE_PAYBACK }, NULL },
    { SPECIES_POLIWRATH, 0, 81, 31, ITEM_LEFTOVERS,
      { MOVE_WATERFALL, MOVE_BRICK_BREAK, MOVE_ICE_PUNCH, MOVE_BULK_UP }, NULL },
    { SPECIES_HERACROSS, 0, 82, 31, ITEM_CHOICE_SCARF,
      { MOVE_MEGAHORN, MOVE_CLOSE_COMBAT, MOVE_STONE_EDGE, MOVE_NIGHT_SLASH }, NULL },
    { SPECIES_MEDICHAM, 0, 83, 31, ITEM_EXPERT_BELT,
      { MOVE_HI_JUMP_KICK, MOVE_ZEN_HEADBUTT, MOVE_ICE_PUNCH, MOVE_THUNDER_PUNCH }, NULL },
    { SPECIES_LUCARIO, 0, 84, 31, ITEM_LIFE_ORB,
      { MOVE_AURA_SPHERE, MOVE_FLASH_CANNON, MOVE_EXTREME_SPEED, MOVE_DARK_PULSE }, NULL },
    { SPECIES_GALLADE, 0, 85, 31, ITEM_SITRUS_BERRY,
      { MOVE_SWORDS_DANCE, MOVE_CLOSE_COMBAT, MOVE_PSYCHO_CUT, MOVE_LEAF_BLADE }, NULL },
};

static const CustomMonSpec sSerraParty[6] = {
    { SPECIES_ABOMASNOW, 0, 81, 31, ITEM_ICY_ROCK,
      { MOVE_BLIZZARD, MOVE_WOOD_HAMMER, MOVE_ICE_SHARD, MOVE_PROTECT }, NULL },
    { SPECIES_JYNX, 0, 82, 31, ITEM_FOCUS_SASH,
      { MOVE_LOVELY_KISS, MOVE_BLIZZARD, MOVE_PSYCHIC, MOVE_ENERGY_BALL }, NULL },
    { SPECIES_WALREIN, 0, 83, 31, ITEM_LEFTOVERS,
      { MOVE_SURF, MOVE_BLIZZARD, MOVE_PROTECT, MOVE_TOXIC }, NULL },
    { SPECIES_WEAVILE, 0, 84, 31, ITEM_LIFE_ORB,
      { MOVE_ICE_PUNCH, MOVE_NIGHT_SLASH, MOVE_BRICK_BREAK, MOVE_ICE_SHARD }, NULL },
    { SPECIES_FROSLASS, 0, 85, 31, ITEM_BRIGHTPOWDER,
      { MOVE_BLIZZARD, MOVE_SHADOW_BALL, MOVE_THUNDERBOLT, MOVE_DESTINY_BOND }, NULL },
    { SPECIES_GLACEON, 0, 86, 31, ITEM_WISE_GLASSES,
      { MOVE_BLIZZARD, MOVE_SIGNAL_BEAM, MOVE_SHADOW_BALL, MOVE_WATER_PULSE }, NULL },
};

static FieldBattleDTO *BuildRebornBattleDTO(FieldSystem *fieldSystem, int isSerra)
{
    RadarChain_Clear(fieldSystem->chain);
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_TRAINER);
    FieldBattleDTO_Init(dto, fieldSystem);

    dto->background = BACKGROUND_CITY;
    dto->terrain    = TERRAIN_BUILDING;
    dto->trainerIDs[BATTLER_ENEMY_1] = TRAINER_CHAMPION_CYNTHIA;
    dto->trainerIDs[BATTLER_ENEMY_2] = 0;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    Trainer *tr = &dto->trainer[BATTLER_ENEMY_1];
    memset(tr, 0, sizeof(*tr));
    tr->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    tr->header.trainerType = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.sprite      = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.partySize   = 6;
    tr->header.items[0]    = ITEM_FULL_RESTORE;
    tr->header.items[1]    = ITEM_FULL_RESTORE;
    tr->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT;
    tr->header.battleType  = BATTLE_TYPE_SINGLES;
    AsciiToCharCodes(isSerra ? "Serra" : "Victoria", tr->name, TRAINER_NAME_LEN + 1);

    const CustomMonSpec *specs = isSerra ? sSerraParty : sVictoriaParty;
    const u32 basePid = isSerra ? 0x53455200u : 0x56494300u;

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    for (int i = 0; i < 6; ++i) {
        PopulateCustomMon(mon, &specs[i], basePid + (u32)i * 0x13579u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    }
    Heap_Free(mon);
    return dto;
}

static u16 Vitanum_CurrentDayStamp(void)
{
    RTCDate date;
    GetCurrentDate(&date);
    u32 raw = ((u32)(date.year % 100) * 372u) + ((u32)date.month * 31u) + (u32)date.day;
    u16 stamp = (u16)((raw % 65534u) + 1u); /* always >= 1 so 0 means "never beaten" */
    return stamp;
}

static const char *const sVictoriaFirstPreLines[] = {
    "Wait-hold on! You're not from\nApophyll, are you?",
    "This isn't Reborn at all\xE2\x80\xA6\nSensei Kiki and the academy\xE2\x80\xA6",
    "Look, I don't know what pulled\nme here, or if you're involved.",
    "I don't want to jump to guesses,\nso show me your strength!",
    "If you're trustworthy,\nprove it in battle!",
};

static const char *const sVictoriaRematchPreLines[] = {
    "Back for another sparring match?\nMy team's been itching to train!",
    "No holding back, alright?\nLet's see how sharp you are!",
};

static const char *const sVictoriaFirstWinLines[] = {
    "\xE2\x80\xA6Okay. You're definitely not\nwith Team Meteor.",
    "Sorry if I got in your way.\nI tend to do that when I worry.",
    "Until I find a way back to Kiki\nand the students, I'll train here.",
    "Here-take this for the match!",
};

static const char *const sVictoriaRematchWinLines[] = {
    "Whew! Another great bout.\nYou really keep us on our toes!",
};

static const char *const sSerraFirstPreLines[] = {
    "\xE2\x80\xA6How quiet it is here.\nIt reminds me of the old estate.",
    "Back before everything changed\xE2\x80\xA6\nBennett\xE2\x80\xA6 Luna\xE2\x80\xA6",
    "I do hope the two of them are\ngetting along without me.",
    "Oh-forgive me. I was lost in\nthe past again.",
    "You have the eyes of a seasoned\nChallenger.",
    "Very well. Even without mirrors,\nlet us test you against the frost.",
};

static const char *const sSerraRematchPreLines[] = {
    "Oh, it's you again.\nCare for another quiet match?",
    "Let us begin. Show me your poise\nonce more.",
};

static const char *const sSerraFirstWinLines[] = {
    "So you've found success.\nHold on to it while you can.",
    "You remind me of someone who\nnever gave up, even in ruin.",
    "Please, accept a small token\nfor your effort.",
};

static const char *const sSerraRematchWinLines[] = {
    "Graceful as ever.\nYou haven't lost your edge at all.",
};

/* ============================================================================
 * Pokemon Reborn Battle Frontier FieldTask (Victoria & Serra, Rematch + 1/day Rare Candy)
 * ============================================================================ */
static BOOL FieldTask_RebornFrontierEncounter(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;
    const u16 dayVarId = env->isSerra ? VITANUM_VAR_SERRA_CANDY_DAY : VITANUM_VAR_VICTORIA_CANDY_DAY;
    u16 *dayVar = vf ? VarsFlags_GetVarAddress(vf, dayVarId) : NULL;

    const char *const *preLines = NULL;
    int preCount = 0;
    const char *const *winLines = NULL;
    int winCount = 0;
    if (env->isSerra) {
        if (env->isRematch) {
            preLines = sSerraRematchPreLines;
            preCount = (int)(sizeof(sSerraRematchPreLines) / sizeof(sSerraRematchPreLines[0]));
            winLines = sSerraRematchWinLines;
            winCount = (int)(sizeof(sSerraRematchWinLines) / sizeof(sSerraRematchWinLines[0]));
        } else {
            preLines = sSerraFirstPreLines;
            preCount = (int)(sizeof(sSerraFirstPreLines) / sizeof(sSerraFirstPreLines[0]));
            winLines = sSerraFirstWinLines;
            winCount = (int)(sizeof(sSerraFirstWinLines) / sizeof(sSerraFirstWinLines[0]));
        }
    } else {
        if (env->isRematch) {
            preLines = sVictoriaRematchPreLines;
            preCount = (int)(sizeof(sVictoriaRematchPreLines) / sizeof(sVictoriaRematchPreLines[0]));
            winLines = sVictoriaRematchWinLines;
            winCount = (int)(sizeof(sVictoriaRematchWinLines) / sizeof(sVictoriaRematchWinLines[0]));
        } else {
            preLines = sVictoriaFirstPreLines;
            preCount = (int)(sizeof(sVictoriaFirstPreLines) / sizeof(sVictoriaFirstPreLines[0]));
            winLines = sVictoriaFirstWinLines;
            winCount = (int)(sizeof(sVictoriaFirstWinLines) / sizeof(sVictoriaFirstWinLines[0]));
        }
    }

    switch (env->state) {
    case 0: {
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        env->isRematch = (dayVar && *dayVar != 0) ? 1 : 0;
        if (env->isSerra) {
            preLines = env->isRematch ? sSerraRematchPreLines : sSerraFirstPreLines;
        } else {
            preLines = env->isRematch ? sVictoriaRematchPreLines : sVictoriaFirstPreLines;
        }
        if (env->npcObj && f->playerAvatar) {
            int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
            ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        env->page = 0;
        CustomOpenMsg(env, f, preLines[0]);
        env->state = 1;
        break;
    }

    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 2;
        }
        break;

    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < preCount) {
                CustomOpenMsg(env, f, preLines[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                env->state = 3;
            }
        }
        break;

    case 3: {
        fprintf(stderr, "[custom_enc] Launching Reborn %s Battle (Lv.80-86, BGM=0x%X)\n",
            env->isSerra ? "Serra" : "Victoria", (unsigned)VITANUM_BGM_BATTLE_REBORN_GYM);
        if (env->isSerra) {
            sSerraBattleActive = 1;
            sVictoriaBattleActive = 0;
        } else {
            sVictoriaBattleActive = 1;
            sSerraBattleActive = 0;
        }
        FieldBattleDTO *dto = BuildRebornBattleDTO(f, env->isSerra);
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 4;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_CHAMPION_CYNTHIA, VITANUM_BGM_BATTLE_REBORN_GYM, &env->battleResult);
        return FALSE;
    }

    case 4:
        sVictoriaBattleActive = 0;
        sSerraBattleActive = 0;
        if (CheckPlayerWonBattle(env->battleResult)) {
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            env->page = 0;
            CustomOpenMsg(env, f, winLines[0]);
            env->state = 5;
        } else {
            CustomCloseMsg(env);
            Heap_Free(env);
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        break;

    case 5:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 6;
        }
        break;

    case 6:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < winCount) {
                CustomOpenMsg(env, f, winLines[env->page]);
                env->state = 5;
            } else {
                const u16 today = Vitanum_CurrentDayStamp();
                if (!dayVar || *dayVar != today) {
                    Bag *bag = f->saveData ? SaveData_GetBag(f->saveData) : NULL;
                    if (bag && Bag_TryAddItem(bag, ITEM_RARE_CANDY, 1, HEAP_ID_FIELD2)) {
                        if (dayVar) *dayVar = today;
                        Sound_PlayFanfare(SEQ_FANFA4_sseq);
                        CustomOpenMsg(env, f, "You obtained a Rare Candy!\nPut it in the Medicine Pocket.");
                        env->state = 7;
                    } else {
                        CustomOpenMsg(env, f, "Your Bag is full!\nClear space for a Rare Candy.");
                        env->state = 8;
                    }
                } else {
                    CustomOpenMsg(env, f, env->isSerra
                        ? "You already got today's Candy.\nReturn tomorrow for another."
                        : "I already gave today's Candy!\nCome back tomorrow for more.");
                    env->state = 8;
                }
            }
        }
        break;

    case 7:
        if (FieldMessage_FinishedPrinting(env->printerID) && !Sound_IsBGMPausedByFanfare()) {
            env->state = 9;
        }
        break;

    case 8:
        if (FieldMessage_FinishedPrinting(env->printerID)) {
            env->state = 9;
        }
        break;

    case 9:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            if (env->npcObj) {
                ov5_021ECDFC(env->npcObj, DIR_SOUTH);
            }
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ============================================================================
 * Accord Persistent Post-E4 Event-Item Distributor (Battle Frontier Plaza)
 * Grants all 4 vanilla Platinum distribution event items + unlocks their
 * SystemVars distribution flags (excludes Jirachi / Deoxys / Mew).
 * ============================================================================ */
typedef struct {
    u16 itemID;
    u16 distEvent;
    const char *msg;
} AccordEventItemSpec;

static const AccordEventItemSpec sAccordEventItems[4] = {
    { ITEM_MEMBER_CARD, DISTRIBUTION_EVENT_DARKRAI, "You received the Member Card!\nPut it in the Key Items Pocket." },
    { ITEM_OAKS_LETTER, DISTRIBUTION_EVENT_SHAYMIN, "You received Oak's Letter!\nPut it in the Key Items Pocket." },
    { ITEM_SECRET_KEY,  DISTRIBUTION_EVENT_ROTOM,   "You received the Secret Key!\nPut it in the Key Items Pocket." },
    { ITEM_AZURE_FLUTE, DISTRIBUTION_EVENT_ARCEUS,  "You received the Azure Flute!\nPut it in the Key Items Pocket." },
};

void Vitanum_CustomEnc_NotifyArceusCleared(void *saveDataPtr)
{
    SaveData *save = (SaveData *)saveDataPtr;
    if (!save) return;
    VarsFlags *vf = SaveData_GetVarsFlags(save);
    if (vf) {
        VarsFlags_SetFlag(vf, VITANUM_FLAG_ARCEUS_CLEARED);
        fprintf(stderr, "[custom_enc] Arceus beaten/captured -> set VITANUM_FLAG_ARCEUS_CLEARED (Zero unlocked at Spear Pillar!)\n");
    }
}

static BOOL FieldTask_AccordEventItems(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    SaveData *save = f->saveData;
    Bag *bag = save ? SaveData_GetBag(save) : NULL;
    VarsFlags *vf = save ? SaveData_GetVarsFlags(save) : NULL;

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        if (env->npcObj && f->playerAvatar) {
            int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
            ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        /* Always ensure all 4 Platinum distribution event magic flags are enabled */
        if (vf) {
            for (int i = 0; i < 4; ++i) {
                SystemVars_SetDistributionEventMagic(vf, (enum DistributionEvent)sAccordEventItems[i].distEvent);
            }
            if (SystemVars_GetShayminEventState(vf) == 0) {
                SystemVars_SetShayminEventState(vf, 1);
            }
        }
        /* Check if player still needs any of the 4 Key Items */
        env->page = 0;
        {
            int missing = 0;
            if (bag) {
                for (int i = 0; i < 4; ++i) {
                    if (!Bag_CanRemoveItem(bag, sAccordEventItems[i].itemID, 1, HEAP_ID_FIELD2)) {
                        missing++;
                    }
                }
            }
            env->isRematch = (missing == 0) ? 1 : 0;
        }
        if (env->isRematch) {
            CustomOpenMsg(env, f, "Ah, we meet again!\nYour records look all caught up.");
            env->state = 10;
        } else {
            CustomOpenMsg(env, f, "Ah, we meet again!\nLet me check my suitcase\xE2\x80\xA6");
            env->state = 1;
        }
        break;

    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;

    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomOpenMsg(env, f, "These keys belong to this branch.\nHold on to them for me!");
            env->state = 3;
        }
        break;

    case 3:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 4;
        break;

    case 4:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            /* Advance env->page to next missing event item */
            while (env->page < 4 && bag && Bag_CanRemoveItem(bag, sAccordEventItems[env->page].itemID, 1, HEAP_ID_FIELD2)) {
                env->page++;
            }
            if (env->page < 4 && bag) {
                if (Bag_TryAddItem(bag, sAccordEventItems[env->page].itemID, 1, HEAP_ID_FIELD2)) {
                    Sound_PlayFanfare(SEQ_FANFA4_sseq);
                    CustomOpenMsg(env, f, sAccordEventItems[env->page].msg);
                    env->page++;
                    env->state = 5;
                } else {
                    CustomOpenMsg(env, f, "Your Key Items Pocket is full!\nCome back once you have space.");
                    env->state = 12;
                }
            } else {
                Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
                CustomOpenMsg(env, f, "Try Canalave's inn, Route 224,\nEterna Galactic, and Spear Pillar.");
                env->state = 12;
            }
        }
        break;

    case 5:
        if (FieldMessage_FinishedPrinting(env->printerID) && !Sound_IsBGMPausedByFanfare()) {
            env->state = 4;
        }
        break;

    case 10:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 11;
        break;

    case 11:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomOpenMsg(env, f, "Canalave's inn, Route 224, Eterna,\nand Spear Pillar all await you!");
            env->state = 12;
        }
        break;

    case 12:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 13;
        break;

    case 13:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            CustomCloseMsg(env);
            if (env->npcObj) {
                ov5_021ECDFC(env->npcObj, DIR_SOUTH);
            }
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ============================================================================
 * Sky Pillar 6F Apex: Lorekeeper Zinnia Battle & Catchable Lv. 70 Rayquaza
 * ============================================================================ */
static const CustomMonSpec sZinniaParty[6] = {
    { SPECIES_ALTARIA, 0, 80, 31, ITEM_LEFTOVERS,
      { MOVE_DRAGON_PULSE, MOVE_FLAMETHROWER, MOVE_ICE_BEAM, MOVE_ROOST }, NULL },
    { SPECIES_FLYGON, 0, 81, 31, ITEM_CHOICE_SCARF,
      { MOVE_EARTHQUAKE, MOVE_OUTRAGE, MOVE_STONE_EDGE, MOVE_U_TURN }, NULL },
    { SPECIES_KINGDRA, 0, 82, 31, ITEM_LUM_BERRY,
      { MOVE_DRACO_METEOR, MOVE_SURF, MOVE_ICE_BEAM, MOVE_DRAGON_DANCE }, NULL },
    { SPECIES_DRAGONITE, 0, 83, 31, ITEM_YACHE_BERRY,
      { MOVE_OUTRAGE, MOVE_FIRE_PUNCH, MOVE_EXTREME_SPEED, MOVE_DRAGON_DANCE }, NULL },
    { SPECIES_AERODACTYL, 0, 84, 31, ITEM_FOCUS_SASH,
      { MOVE_STONE_EDGE, MOVE_EARTHQUAKE, MOVE_CRUNCH, MOVE_AERIAL_ACE }, NULL },
    /* Ace Salamence (form == 0: vanilla Salamence, distinct from Zero's form == 1 Mikhail!) */
    { SPECIES_SALAMENCE, 0, 86, 31, ITEM_LIFE_ORB,
      { MOVE_OUTRAGE, MOVE_DRACO_METEOR, MOVE_EARTHQUAKE, MOVE_FIRE_BLAST }, NULL },
};

static FieldBattleDTO *BuildZinniaBattleDTO(FieldSystem *fieldSystem)
{
    RadarChain_Clear(fieldSystem->chain);
    FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_TRAINER);
    FieldBattleDTO_Init(dto, fieldSystem);

    dto->background = BACKGROUND_MOUNTAIN;
    dto->terrain    = TERRAIN_MOUNTAIN;
    dto->trainerIDs[BATTLER_ENEMY_1] = TRAINER_CHAMPION_CYNTHIA;
    dto->trainerIDs[BATTLER_ENEMY_2] = 0;
    dto->trainerIDs[BATTLER_PLAYER_2] = 0;

    Trainer *tr = &dto->trainer[BATTLER_ENEMY_1];
    memset(tr, 0, sizeof(*tr));
    tr->header.monDataType = TRDATATYPE_WITH_MOVES_AND_ITEM;
    tr->header.trainerType = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.sprite      = TRAINER_CLASS_CHAMPION_CYNTHIA;
    tr->header.partySize   = 6;
    tr->header.items[0]    = ITEM_FULL_RESTORE;
    tr->header.items[1]    = ITEM_FULL_RESTORE;
    tr->header.aiMask      = AI_FLAG_BASIC | AI_FLAG_EVAL_ATTACK | AI_FLAG_EXPERT;
    tr->header.battleType  = BATTLE_TYPE_SINGLES;
    AsciiToCharCodes("Zinnia", tr->name, TRAINER_NAME_LEN + 1);

    Party_InitWithCapacity(dto->parties[BATTLER_ENEMY_1], MAX_PARTY_SIZE);
    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    for (int i = 0; i < 6; ++i) {
        PopulateCustomMon(mon, &sZinniaParty[i], 0x5A494E00u + (u32)i * 0x13579u, 0);
        Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], mon);
    }
    Heap_Free(mon);
    return dto;
}

static const char *const sZinniaFirstPreLines[] = {
    "Well, well! Look who made it\nall the way up to the roof!",
    "Not many Trainers have the guts\nto climb the Sky Pillar.",
    "The wind feels different up here\xE2\x80\xA6\nthe stars aren't quite the same.",
    "Still, a tower built for the sky\nonly calls to one dragon.",
    "Haha\xE2\x80\xA6 Standing up here always\nmakes me think of Aster.",
    "My little Whismur stayed below.\nShe's never liked the heights.",
    "Rayquaza only answers a Trainer\nstrong enough to face the sky.",
    "Come on then! Let's see if\nyou've got what it takes!",
};

static const char *const sZinniaFirstWinLines[] = {
    "\xE2\x80\xA6Haha. Yeah, you're the real\ndeal, all right.",
    "I used to think I had to carry\neverything by myself.",
    "Looks like there are still\nTrainers worth trusting out here.",
    "Go on. Rayquaza is waiting right\nbehind me. Don't keep it waiting!",
};

static const char *const sZinniaRematchPreLines[] = {
    "Back up on the roof again?\nHaha, the sky never gets old!",
    "All right, let's go another\nround! Don't hold back on me!",
};

static const char *const sZinniaRematchWinLines[] = {
    "Hah! Still just as sharp, huh?\nAster and I'll keep wandering.",
};

static BOOL FieldTask_SkyPillarZinnia(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;

    const char *const *preLines = env->isRematch ? sZinniaRematchPreLines : sZinniaFirstPreLines;
    const int preCount = env->isRematch
        ? (int)(sizeof(sZinniaRematchPreLines) / sizeof(sZinniaRematchPreLines[0]))
        : (int)(sizeof(sZinniaFirstPreLines) / sizeof(sZinniaFirstPreLines[0]));
    const char *const *winLines = env->isRematch ? sZinniaRematchWinLines : sZinniaFirstWinLines;
    const int winCount = env->isRematch
        ? (int)(sizeof(sZinniaRematchWinLines) / sizeof(sZinniaRematchWinLines[0]))
        : (int)(sizeof(sZinniaFirstWinLines) / sizeof(sZinniaFirstWinLines[0]));

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        env->isRematch = (vf && VarsFlags_CheckFlag(vf, VITANUM_FLAG_ZINNIA_BEATEN)) ? 1 : 0;
        preLines = env->isRematch ? sZinniaRematchPreLines : sZinniaFirstPreLines;
        if (env->npcObj && f->playerAvatar) {
            int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
            ov5_021ECDFC(env->npcObj, OppositeDir(pdir));
        }
        Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
        env->page = 0;
        CustomOpenMsg(env, f, preLines[0]);
        env->state = 1;
        break;

    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;

    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < preCount) {
                CustomOpenMsg(env, f, preLines[env->page]);
                env->state = 1;
            } else {
                CustomCloseMsg(env);
                env->state = 3;
            }
        }
        break;

    case 3: {
        fprintf(stderr, "[custom_enc] Launching Lorekeeper Zinnia Battle (Lv.80-86, BGM=0x%X)\n",
            (unsigned)VITANUM_BGM_BATTLE_ZINNIA);
        sZinniaBattleActive = 1;
        FieldBattleDTO *dto = BuildZinniaBattleDTO(f);
        if (dto) dto->fieldWeather = 0;
        GameRecords_IncrementRecordValue(SaveData_GetGameRecords(f->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
        env->state = 4;
        Encounter_NewCustom(task, dto, ENCEFF_CUTIN_CHAMPION_CYNTHIA, VITANUM_BGM_BATTLE_ZINNIA, &env->battleResult);
        return FALSE;
    }

    case 4:
        sZinniaBattleActive = 0;
        if (CheckPlayerWonBattle(env->battleResult)) {
            if (vf) VarsFlags_SetFlag(vf, VITANUM_FLAG_ZINNIA_BEATEN);
            MapObjectMan_PauseAllMovement(f->mapObjMan);
            env->page = 0;
            CustomOpenMsg(env, f, winLines[0]);
            env->state = 5;
        } else {
            CustomCloseMsg(env);
            Heap_Free(env);
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        break;

    case 5:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 6;
        break;

    case 6:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            Sound_PlayEffect(SEQ_SE_DP_SELECT78_sseq);
            env->page++;
            if (env->page < winCount) {
                CustomOpenMsg(env, f, winLines[env->page]);
                env->state = 5;
            } else {
                CustomCloseMsg(env);
                if (env->npcObj) ov5_021ECDFC(env->npcObj, DIR_SOUTH);
                MapObjectMan_UnpauseAllMovement(f->mapObjMan);
                Heap_Free(env);
                return TRUE;
            }
        }
        break;
    }
    return FALSE;
}

static BOOL FieldTask_SkyPillarRayquaza(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    CustomEncounterTaskEnv *env = FieldTask_GetEnv(task);
    VarsFlags *vf = f->saveData ? SaveData_GetVarsFlags(f->saveData) : NULL;

    switch (env->state) {
    case 0:
        MapObjectMan_PauseAllMovement(f->mapObjMan);
        Sound_PlayPokemonCry(SPECIES_RAYQUAZA, 0);
        CustomOpenMsg(env, f, "Gyaoooh!!");
        env->state = 1;
        break;

    case 1:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 2;
        break;

    case 2:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            CustomCloseMsg(env);
            RadarChain_Clear(f->chain);
            FieldBattleDTO *dto = FieldBattleDTO_New(HEAP_ID_FIELD2, BATTLE_TYPE_WILD_MON);
            FieldBattleDTO_Init(dto, f);
            dto->fieldWeather = 0;
            dto->background = BACKGROUND_MOUNTAIN;
            dto->terrain    = TERRAIN_MOUNTAIN;
            Pokemon *ray = Pokemon_New(HEAP_ID_FIELD2);
            if (ray) {
                u8 fateful = 1;
                Pokemon_InitWith(ray, SPECIES_RAYQUAZA, 70, 0, FALSE, 0, OTID_NOT_SHINY, 0);
                Pokemon_SetValue(ray, MON_DATA_FATEFUL_ENCOUNTER, &fateful);
                Pokemon_SetMoveSlot(ray, MOVE_FLY, 0);
                Pokemon_SetMoveSlot(ray, MOVE_REST, 1);
                Pokemon_SetMoveSlot(ray, MOVE_EXTREME_SPEED, 2);
                Pokemon_SetMoveSlot(ray, MOVE_OUTRAGE, 3);
                Pokemon_CalcLevelAndStats(ray);
                Party_AddPokemon(dto->parties[BATTLER_ENEMY_1], ray);
                Heap_Free(ray);
            }
            fprintf(stderr, "[custom_enc] Launching Wild Lv.70 Fateful Rayquaza Battle (BGM=0x%X)\n",
                (unsigned)VITANUM_BGM_BATTLE_RAYQUAZA);
            env->state = 3;
            Encounter_NewCustom(task, dto, ENCEFF_CUTIN_LEGENDARY, VITANUM_BGM_BATTLE_RAYQUAZA, &env->battleResult);
            return FALSE;
        }
        break;

    case 3:
        if (env->battleResult == BATTLE_RESULT_LOSE || env->battleResult == BATTLE_RESULT_DRAW) {
            Heap_Free(env);
            sActiveEmeraldRealm = EMERALD_REALM_NONE;
            Vitanum_CustomBGM_SetSeamless(0);
            Vitanum_CustomBGM_Stop(0);
            FieldTask_InitJump(task, FieldTask_BlackOutFromBattle, NULL);
            return FALSE;
        }
        if (env->battleResult == BATTLE_RESULT_CAPTURED_MON || env->battleResult == BATTLE_RESULT_WIN) {
            if (vf) VarsFlags_SetFlag(vf, VITANUM_FLAG_RAYQUAZA_CAUGHT);
            if (!env->npcObj && f->mapObjMan) {
                env->npcObj = MapObjMan_LocalMapObjByIndex(f->mapObjMan, RAYQUAZA_LOCAL_ID);
            }
            if (env->npcObj) {
                MapObject_SetHidden(env->npcObj, TRUE);
                PlaceObjTileAtY(env->npcObj, 0, 8, 0, DIR_SOUTH);
            }
            if (env->battleResult == BATTLE_RESULT_WIN) {
                CustomOpenMsg(env, f, "Rayquaza soared off into\nthe ozone layer\xE2\x80\xA6");
                env->state = 4;
                break;
            }
        }
        MapObjectMan_UnpauseAllMovement(f->mapObjMan);
        Heap_Free(env);
        return TRUE;

    case 4:
        if (FieldMessage_FinishedPrinting(env->printerID)) env->state = 5;
        break;

    case 5:
        if (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B)) {
            CustomCloseMsg(env);
            MapObjectMan_UnpauseAllMovement(f->mapObjMan);
            Heap_Free(env);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

int Vitanum_CustomScript(void *fieldPtr, unsigned script, void *object)
{
    if (!Vitanum_CustomContentEnabled()) return 0;
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f) return 0;

    if (script == VITANUM_SCRIPT_BIRTH_TRIANGLE) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        BirthTriangleEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->rockObj = (MapObject *)object;
        if (sDeoxysPuzzleStage > 0 && sDeoxysPuzzleStage <= 10 && !sDeoxysAwakened) {
            int maxSteps = sDeoxysMaxSteps[sDeoxysPuzzleStage - 1];
            if (sDeoxysStepCount > maxSteps) {
                int fromStage = sDeoxysPuzzleStage;
                int taken = sDeoxysStepCount;
                sDeoxysPuzzleStage = 0;
                sDeoxysStepCount = 0;
                env->fromX = sDeoxysRockCoords[fromStage][0];
                env->fromZ = sDeoxysRockCoords[fromStage][1];
                fprintf(stderr, "[birth_island] Step limit exceeded at stage %d (%d > max %d) -> resetting triangle!\n",
                    fromStage, taken, maxSteps);
                FieldSystem_CreateTask(f, FieldTask_BirthIslandReset, env);
                return 1;
            }
        }
        FieldSystem_CreateTask(f, FieldTask_BirthIslandTriangle, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_ZERO_SPEAR_PILLAR) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Zero on Spear Pillar!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->portraitId = VITANUM_PORTRAIT_ZERO;
        FieldSystem_CreateTask(f, FieldTask_ZeroEncounter, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_FARAWAY_MEW) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Mew in Faraway Island Interior!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        FieldSystem_CreateTask(f, FieldTask_FarawayMewEncounter, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_KAINE_LUNAR_CAVE) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Kaine in Lunar Tear Cave!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->portraitId = VITANUM_PORTRAIT_KAINE;
        FieldSystem_CreateTask(f, FieldTask_KaineEncounter, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_VICTORIA_BF || script == VITANUM_SCRIPT_SERRA_BF) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        const int isSerra = (script == VITANUM_SCRIPT_SERRA_BF) ? 1 : 0;
        fprintf(stderr, "[custom_enc] Player interacted with %s in Battle Frontier!\n",
            isSerra ? "Serra" : "Victoria");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->isSerra = isSerra;
        env->portraitId = isSerra ? VITANUM_PORTRAIT_SERRA : VITANUM_PORTRAIT_VICTORIA;
        FieldSystem_CreateTask(f, FieldTask_RebornFrontierEncounter, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_ACCORD_BF) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Accord (Event Items) in Battle Frontier!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        FieldSystem_CreateTask(f, FieldTask_AccordEventItems, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_SKY_ZINNIA) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Lorekeeper Zinnia on Sky Pillar 6F Apex!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        env->portraitId = VITANUM_PORTRAIT_ZINNIA;
        FieldSystem_CreateTask(f, FieldTask_SkyPillarZinnia, env);
        return 1;
    }

    if (script == VITANUM_SCRIPT_SKY_RAYQUAZA) {
        if (FieldSystem_IsRunningTask(f)) return 1;
        fprintf(stderr, "[custom_enc] Player interacted with Rayquaza on Sky Pillar 6F Apex!\n");
        CustomEncounterTaskEnv *env = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*env));
        if (!env) return 1;
        memset(env, 0, sizeof(*env));
        env->npcObj = (MapObject *)object;
        FieldSystem_CreateTask(f, FieldTask_SkyPillarRayquaza, env);
        return 1;
    }

    return 0;
}

/* ============================================================================
 * Opt-in Live Showcase Driver & Synchronized Video/Audio Recorder
 * ONLY active when local scratch file "zero-demo.enabled" or "kaine-demo.enabled"
 * exists in guest dir. Zero effect on normal gameplay or releases.
 * ============================================================================ */
static int sDemoMode = -1; /* 0 = off, 1 = zero, 2 = kaine, 3 = birth_island */
static int sDemoSpawnChecked = 0;
static int sDemoWarped = 0;
static int sDemoRecording = 0;
static int sDemoDone = 0;
static u32 sDemoTick = 0;
static volatile u64 sDemoAudioSamples = 0;
static Location sDemoSpawnLoc;
static FILE *sDemoVidFile = NULL;
static FILE *sDemoTsFile = NULL;
static FILE *sDemoAudFile = NULL;
static int sDemoSnapshotsSaved = 0;
static unsigned sBirthDemoBtn = 0;
static int sBirthDemoIdx = 0;
static int sBirthDemoCooldown = 0;
static int sBirthDemoHold = 0;
static u32 sBirthAwakenedTick = 0;
static int sBirthSnapMask = 0;

int Vitanum_ZeroDemoEnabled(void)
{
    if (sDemoMode < 0) {
        FILE *fvp = fopen("portrait-demo.enabled", "rb");
        if (fvp) {
            fclose(fvp);
            sDemoMode = 9;
            fprintf(stderr, "[portrait-demo] opt-in VS Dialogue Portrait + Options Menu verification enabled\n");
        } else {
        FILE *fdr = fopen("devroom-demo.enabled", "rb");
        if (fdr) {
            fclose(fdr);
            sDemoMode = 8;
            fprintf(stderr, "[devroom-demo] opt-in Dev Room Gallery + PC Music + Route 206 Cycling Road check enabled\n");
        } else {
        FILE *fsn = fopen("snow-demo.enabled", "rb");
        if (fsn) {
            fclose(fsn);
            sDemoMode = 7;
            fprintf(stderr, "[snow-demo] opt-in Route 208 + Snow routes + Tester Modal verification enabled\n");
        } else {
        FILE *fsp = fopen("skypillar-demo.enabled", "rb");
        if (fsp) {
            fclose(fsp);
            sDemoMode = 6;
            fprintf(stderr, "[skypillar-demo] opt-in Sky Pillar + Zinnia + Rayquaza verification enabled\n");
        } else {
        FILE *fr = fopen("reborn-demo.enabled", "rb");
        if (fr) {
            fclose(fr);
            sDemoMode = 5;
            fprintf(stderr, "[reborn-demo] opt-in Battle Frontier Victoria & Serra verification enabled\n");
        } else {
        FILE *ff = fopen("faraway-demo.enabled", "rb");
        if (ff) {
            fclose(ff);
            sDemoMode = 4;
            fprintf(stderr, "[faraway-demo] opt-in Faraway Island verification enabled\n");
        } else {
        FILE *fb = fopen("birth-demo.enabled", "rb");
        if (fb) {
            fclose(fb);
            sDemoMode = 3;
            fprintf(stderr, "[birth-demo] opt-in Birth Island Deoxys puzzle showcase enabled\n");
        } else {
            FILE *fk = fopen("kaine-demo.enabled", "rb");
            if (fk) {
                fclose(fk);
                sDemoMode = 2;
                fprintf(stderr, "[kaine-demo] opt-in Lunar Tear Cave Kaine showcase enabled\n");
            } else {
                FILE *fz = fopen("zero-demo.enabled", "rb");
                if (fz) {
                    fclose(fz);
                    sDemoMode = 1;
                    fprintf(stderr, "[zero-demo] opt-in Spear Pillar Zero showcase enabled\n");
                } else {
                    sDemoMode = 0;
                }
            }
        }
        }
        }
        }
        }
        }
        }
    }
    return sDemoMode != 0;
}

static void DemoPrepareSave(SaveData *save)
{
    if (!save) return;
    VarsFlags *vf = SaveData_GetVarsFlags(save);
    if (vf) {
        if (sDemoMode == 1) {
            VarsFlags_SetFlag(vf, 453);
            VarsFlags_SetFlag(vf, 456);
            VarsFlags_SetFlag(vf, 457);
            VarsFlags_SetFlag(vf, 458);
            u16 *v = VarsFlags_GetVarAddress(vf, 16536);
            if (v && *v < 2) *v = 2;
        } else if (sDemoMode == 2) {
            /* Hide Mesprit & Rowan for clean Lunar Tear Cave Kaine showcase */
            VarsFlags_SetFlag(vf, 479);
            VarsFlags_SetFlag(vf, 662);
            VarsFlags_ClearFlag(vf, VITANUM_FLAG_KAINE_GIFT_RECEIVED);
            Options_SetBattleStyle(SaveData_GetOptions(save), (enum OptionsBattleStyle)1);
        } else if (sDemoMode == 3) {
            VarsFlags_ClearFlag(vf, VITANUM_FLAG_DEOXYS_DEFEATED);
        } else if (sDemoMode == 9) {
            Vitanum_SetActiveQoLMask(Vitanum_GetActiveQoLMask() | VITANUM_QOL_BAG_HMS);
            SystemVars_SetPlayerStarter(vf, SPECIES_PIPLUP);
            TrainerInfo *ti9 = SaveData_GetTrainerInfo(save);
            if (ti9) {
                TrainerInfo_SetBadge(ti9, BADGE_ID_COAL);
                TrainerInfo_SetBadge(ti9, BADGE_ID_FOREST);
                TrainerInfo_SetBadge(ti9, BADGE_ID_COBBLE);
                TrainerInfo_SetBadge(ti9, BADGE_ID_FEN);
                TrainerInfo_SetBadge(ti9, BADGE_ID_RELIC);
            }
            Bag *bag = SaveData_GetBag(save);
            if (bag) {
                Bag_TryAddItem(bag, ITEM_HM02, 1, HEAP_ID_FIELD2);
                Bag_TryAddItem(bag, ITEM_HM05, 1, HEAP_ID_FIELD2);
                Bag_TryAddItem(bag, ITEM_HM03, 1, HEAP_ID_FIELD2);
            }
            FieldOverworldState_SetWeather(SaveData_GetFieldOverworldState(save), OVERWORLD_WEATHER_FOG);
        }
    }
    Party *party = SaveData_GetParty(save);
    if (party && Party_GetCurrentCount(party) == 0) {
        Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
        if (mon) {
            TrainerInfo *ti = SaveData_GetTrainerInfo(save);
            u32 otId = ti ? TrainerInfo_ID(ti) : 0;
            Pokemon_InitWith(mon, SPECIES_EMPOLEON, 95, 31, FALSE, 0, OTID_SET, otId);
            if (ti) {
                charcode_t otName[8];
                TrainerInfo_Name(ti);
                Pokemon_SetValue(mon, MON_DATA_OT_NAME, (void *)TrainerInfo_Name(ti));
                (void)otName;
            }
            Pokemon_SetMoveSlot(mon, MOVE_SURF, 0);
            Pokemon_SetMoveSlot(mon, MOVE_ICE_BEAM, 1);
            Pokemon_SetMoveSlot(mon, MOVE_FLASH_CANNON, 2);
            Pokemon_SetMoveSlot(mon, MOVE_GRASS_KNOT, 3);
            Pokemon_CalcLevelAndStats(mon);
            Party_AddPokemon(party, mon);

            Pokemon_InitWith(mon, SPECIES_LUCARIO, 95, 31, FALSE, 0, OTID_SET, otId);
            if (ti) {
                Pokemon_SetValue(mon, MON_DATA_OT_NAME, (void *)TrainerInfo_Name(ti));
            }
            Pokemon_SetMoveSlot(mon, MOVE_AURA_SPHERE, 0);
            Pokemon_SetMoveSlot(mon, MOVE_CLOSE_COMBAT, 1);
            Pokemon_SetMoveSlot(mon, MOVE_EXTREME_SPEED, 2);
            Pokemon_SetMoveSlot(mon, MOVE_SHADOW_BALL, 3);
            Pokemon_CalcLevelAndStats(mon);
            Party_AddPokemon(party, mon);
            Heap_Free(mon);
        }
    } else if (party) {
        Party_HealAllMembers(party);
    }
}

const Location *Vitanum_ZeroDemoContinue(void *fieldPtr)
{
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!f || sDemoSpawnChecked || !Vitanum_ZeroDemoEnabled()) return NULL;
    sDemoSpawnChecked = 1;
    sDemoWarped = 1;
    DemoPrepareSave(f->saveData);
    if (sDemoMode == 8) {
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_UNKNOWN_324, WARP_ID_NONE, 15, 14, FACE_UP);
    } else if (sDemoMode == 7) {
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_ROUTE_208, WARP_ID_NONE, 427, 722, FACE_UP);
    } else if (sDemoMode == 4) {
        sPendingEmeraldRealm = EMERALD_REALM_FARAWAY_ENTRANCE;
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_UNKNOWN_255, WARP_ID_NONE, 19, 48, FACE_UP);
    } else if (sDemoMode == 3) {
        sPendingEmeraldRealm = EMERALD_REALM_BIRTH_ISLAND;
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_FULLMOON_ISLAND_FOREST, WARP_ID_NONE, 15, 16, FACE_UP);
    } else if (sDemoMode == 2) {
        sPendingKainesSalvation = 1;
        sDevForceBossSpawn = 1;
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_VERITY_CAVERN, WARP_ID_NONE, 14, 14, FACE_UP);
    } else {
        sDevForceBossSpawn = 1;
        Location_Set(&sDemoSpawnLoc, MAP_HEADER_SPEAR_PILLAR, WARP_ID_NONE, 31, 52, FACE_UP);
    }
    return &sDemoSpawnLoc;
}

typedef struct { int state; int targetMap; int x; int z; } DemoWarpEnv;
static BOOL DemoWarpTask(FieldTask *task)
{
    DemoWarpEnv *w = FieldTask_GetEnv(task);
    if (!w->state) {
        w->state = 1;
        FieldTask_StartMapChangeFull(task, w->targetMap, WARP_ID_NONE, w->x, w->z, FACE_UP);
        return FALSE;
    }
    Heap_Free(w);
    return TRUE;
}

static BOOL DemoWildBattleTask(FieldTask *task)
{
    int *st = (int *)FieldTask_GetEnv(task);
    if (*st == 0) {
        *st = 1;
        Encounter_NewFatefulVsSpeciesWithBGM(task, SPECIES_STARLY, 5, NULL, FALSE, SEQ_BA_TOWER_sseq);
        return FALSE;
    }
    Heap_Free(st);
    return TRUE;
}

static BOOL DemoOpenOptionsTask(FieldTask *task)
{
    FieldSystem *f = FieldTask_GetFieldSystem(task);
    int *st = (int *)FieldTask_GetEnv(task);
    if (*st == 0) {
        FieldTransition_FadeOut(task);
        *st = 1;
        return FALSE;
    }
    if (*st == 1) {
        FieldTransition_FinishMap(task);
        *st = 2;
        return FALSE;
    }
    if (*st == 2) {
        extern void *FieldSystem_OpenOptionsMenu(FieldSystem *fieldSystem);
        FieldSystem_OpenOptionsMenu(f);
        *st = 3;
        return FALSE;
    }
    if (!FieldSystem_IsRunningApplication(f)) {
        Heap_Free(st);
        return TRUE;
    }
    return FALSE;
}

void Vitanum_ZeroDemoFieldTick(void *fieldPtr)
{
    FieldSystem *f = (FieldSystem *)fieldPtr;
    if (!Vitanum_ZeroDemoEnabled() || sDemoDone || !f || !f->runningFieldMap || !f->location) return;

    const int targetMap = (sDemoMode == 9) ? MAP_HEADER_FULLMOON_ISLAND_FOREST
                        : (sDemoMode == 8) ? MAP_HEADER_UNKNOWN_324
                        : (sDemoMode == 7) ? MAP_HEADER_ROUTE_208
                        : (sDemoMode == 6) ? MAP_HEADER_UNKNOWN_255
                        : (sDemoMode == 5) ? MAP_HEADER_BATTLE_FRONTIER
                        : (sDemoMode == 4) ? MAP_HEADER_UNKNOWN_255
                        : (sDemoMode == 3) ? MAP_HEADER_FULLMOON_ISLAND_FOREST
                        : (sDemoMode == 2) ? MAP_HEADER_VERITY_CAVERN : MAP_HEADER_SPEAR_PILLAR;
    const int targetX   = (sDemoMode == 9) ? 16 : (sDemoMode == 8) ? 15 : (sDemoMode == 7) ? 427 : (sDemoMode == 6) ? 32 : (sDemoMode == 5) ? 48 : (sDemoMode == 4) ? 19 : (sDemoMode == 3) ? 15 : (sDemoMode == 2) ? 14 : 31;
    const int targetZ   = (sDemoMode == 9) ? 16 : (sDemoMode == 8) ? 14 : (sDemoMode == 7) ? 722 : (sDemoMode == 6) ? 32 : (sDemoMode == 5) ? 47 : (sDemoMode == 4) ? 48 : (sDemoMode == 3) ? 16 : (sDemoMode == 2) ? 14 : 52;

    if (!sDemoWarped) {
        if (FieldSystem_IsRunningTask(f)) return;
        sDemoWarped = 1;
        DemoPrepareSave(f->saveData);
        if (sDemoMode == 9) {
            Vitanum_SetDialoguePortraitMode(2); /* Start in RIGHT mode */
        } else if (sDemoMode == 6) {
            sPendingEmeraldRealm = EMERALD_REALM_SKY_PILLAR_EXT;
        } else if (sDemoMode == 4) {
            sPendingEmeraldRealm = EMERALD_REALM_FARAWAY_ENTRANCE;
        } else if (sDemoMode == 3) {
            sPendingEmeraldRealm = EMERALD_REALM_BIRTH_ISLAND;
        }
        if (f->location->mapHeaderID != targetMap) {
            DemoWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
            if (w) {
                w->state = 0;
                w->targetMap = targetMap;
                w->x = targetX;
                w->z = targetZ;
                FieldSystem_CreateTask(f, DemoWarpTask, w);
                fprintf(stderr, "[demo] warping to map %d (%d, %d)\n", targetMap, targetX, targetZ);
            }
            return;
        }
    }
    if (!sDemoRecording && f->location->mapHeaderID == targetMap && !FieldSystem_IsRunningTask(f)) {
        sDemoRecording = 1;
        sDemoTick = 0;
        sBirthDemoIdx = 0;
        sBirthDemoBtn = 0;
        sBirthDemoCooldown = 25;
        sBirthAwakenedTick = 0;
        sBirthSnapMask = 0;
        fprintf(stderr, "[demo] arrived at map %d; starting live capture!\n", targetMap);
    }

    if (sDemoMode == 9 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        FieldOverworldState_SetWeather(SaveData_GetFieldOverworldState(f->saveData),
            (sDemoTick < 220) ? OVERWORLD_WEATHER_FOG : FieldOverworldState_GetWeather(SaveData_GetFieldOverworldState(f->saveData)));
        return;
    }

    if (sDemoMode == 8 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        static int sDrStage = 0;
        extern void Vitanum_DevRoomOpenSheetForDemo(int idx);
        extern void Vitanum_DevRoomOpenJukeForDemo(int playTrackIdx);
        extern void Vitanum_DevRoomCloseUIForDemo(void);
        if (!FieldSystem_IsRunningTask(f)) {
            if (sDemoTick >= 40 && sDrStage == 0) {
                sDrStage = 1;
                Vitanum_DevRoomOpenSheetForDemo(0); /* Zero full trainer sheet */
            } else if (sDemoTick >= 85 && sDrStage == 1) {
                sDrStage = 2;
                Vitanum_DevRoomOpenSheetForDemo(8); /* Rina Tennoji full trainer sheet */
            } else if (sDemoTick >= 130 && sDrStage == 2) {
                sDrStage = 3;
                Vitanum_DevRoomOpenSheetForDemo(2); /* Accord overworld sheet */
            } else if (sDemoTick >= 175 && sDrStage == 3) {
                sDrStage = 4;
                Vitanum_DevRoomOpenJukeForDemo(121); /* PC Music Player playing Battle! Champion Cynthia! */
            } else if (sDemoTick >= 225 && sDrStage == 4) {
                sDrStage = 5;
                Vitanum_DevRoomCloseUIForDemo();
                DemoWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
                if (w) { w->state = 0; w->targetMap = MAP_HEADER_ROUTE_206; w->x = 305; w->z = 620; FieldSystem_CreateTask(f, DemoWarpTask, w); }
            }
        }
        return;
    }

    if (sDemoMode == 7 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        static int sSnowStage = 0;
        if (!FieldSystem_IsRunningTask(f)) {
            if (sDemoTick >= 115 && sSnowStage == 0) {
                sSnowStage = 1;
                DemoWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
                if (w) { w->state = 0; w->targetMap = MAP_HEADER_ROUTE_216; w->x = 334; w->z = 401; FieldSystem_CreateTask(f, DemoWarpTask, w); }
            } else if (sDemoTick >= 265 && sSnowStage == 1) {
                sSnowStage = 2;
                DemoWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
                if (w) { w->state = 0; w->targetMap = MAP_HEADER_ROUTE_217; w->x = 305; w->z = 334; FieldSystem_CreateTask(f, DemoWarpTask, w); }
            } else if (sDemoTick >= 375 && sSnowStage == 2) {
                sSnowStage = 3;
                DemoWarpEnv *w = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*w));
                if (w) { w->state = 0; w->targetMap = MAP_HEADER_SNOWPOINT_CITY; w->x = 366; w->z = 199; FieldSystem_CreateTask(f, DemoWarpTask, w); }
            } else if (sDemoTick >= 480 && sSnowStage == 3) {
                sSnowStage = 4;
                extern void Vitanum_DevToolsDumpTesterScreens(void);
                Vitanum_DevToolsDumpTesterScreens();
            }
        }
        return;
    }

    if (sDemoMode == 6 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        static int sSkyDemoStage = 0;
        if (!FieldSystem_IsRunningTask(f)) {
            if (sDemoTick >= 80 && sSkyDemoStage == 0) {
                sSkyDemoStage = 1;
                LaunchEmeraldWarp(f, MAP_HEADER_VERITY_CAVERN, EMERALD_REALM_SKY_PILLAR_1F, 15, 21, FACE_UP);
            } else if (sDemoTick >= 180 && sSkyDemoStage == 1) {
                sSkyDemoStage = 2;
                /* Arrive right in front of the 3D stone staircase on 6F Lower Terrace! */
                LaunchEmeraldWarp(f, MAP_HEADER_FULLMOON_ISLAND_FOREST, EMERALD_REALM_SKY_PILLAR_6F, 14, 19, FACE_UP);
            } else if (sDemoTick >= 290 && sSkyDemoStage == 2) {
                sSkyDemoStage = 3;
                /* Move onto upper summit right in front of Zinnia & Rayquaza! */
                LaunchEmeraldWarp(f, MAP_HEADER_FULLMOON_ISLAND_FOREST, EMERALD_REALM_SKY_PILLAR_6F, 16, 16, FACE_UP);
            }
        }
        return;
    }

    if (sDemoMode == 4 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        static int sFarDemoWarpedInt = 0;
        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);
        if (sDemoTick == 50 || sDemoTick == 95 || sDemoTick == 320 || sDemoTick == 360 || sDemoTick == 500 || sDemoTick == 535 || sDemoTick == 620 || sDemoTick == 700) {
            MapObject *mew = (sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR && f->mapObjMan)
                ? MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID) : NULL;
            int my = mew ? MapObject_GetY(mew) : -1;
            int mpy = mew ? (int)(MapObject_GetPosY(mew) / FX32_ONE) : -1;
            fprintf(stderr, "[faraway-demo] t=%u map=%d realm=%d player=(%d,%d) task=%d mew=(%d,%d) mewY=%d posY=%d\n",
                (unsigned)sDemoTick, f->location->mapHeaderID, sActiveEmeraldRealm, px, pz,
                (int)FieldSystem_IsRunningTask(f), sMewX, sMewZ, my, mpy);
        }
        if (sDemoTick >= 370 && !sFarDemoWarpedInt && !FieldSystem_IsRunningTask(f)) {
            sFarDemoWarpedInt = 1;
            LaunchEmeraldWarp(f, MAP_HEADER_FULLMOON_ISLAND_FOREST, EMERALD_REALM_FARAWAY_INTERIOR, 14, 21, FACE_UP);
        }
        /* For clean deterministic Mew prompt capture: once player enters tall grass around t=620,
         * park Mew 1 tile north of player so pressing A at t=660 proves "Myuu..." prompt renders! */
        if (sDemoTick == 640 && sActiveEmeraldRealm == EMERALD_REALM_FARAWAY_INTERIOR && f->mapObjMan) {
            MapObject *mew = MapObjMan_LocalMapObjByIndex(f->mapObjMan, MEW_LOCAL_ID);
            if (mew) {
                sMewGlideFrames = 0;
                sMewX = px;
                sMewZ = pz - 1;
                PlaceObjTileAtY(mew, sMewX, 4, sMewZ, DIR_SOUTH);
            }
        }
        return;
    }

    if (sDemoMode == 3 && sDemoRecording && !sDemoDone && f->playerAvatar) {
        if (sDeoxysAwakened) {
            sBirthDemoBtn = 0;
            sBirthDemoHold = 0;
            if (sBirthAwakenedTick == 0) sBirthAwakenedTick = sDemoTick;
            return;
        }
        if (FieldSystem_IsRunningTask(f)) {
            sBirthDemoBtn = 0;
            sBirthDemoHold = 0;
            sBirthDemoCooldown = 4;
            return;
        }
        if (sBirthDemoHold > 0) {
            sBirthDemoHold--;
            return; /* Keep holding current pulse (e.g., PAD_BUTTON_A) without overwriting! */
        }
        if (sBirthDemoCooldown > 0) {
            sBirthDemoCooldown--;
            sBirthDemoBtn = 0;
            return;
        }
        static const struct { s8 tx, tz, dir, pressA, xFirst, nextStage; } kBirthWaypoints[] = {
            /* Part 1: Touch Stage 0, then walk 5 steps (> max 4) to prove authentic Emerald reset! */
            { 15, 13, DIR_NORTH, 1, 0,  1 },
            { 18, 13, DIR_EAST,  0, 1, -1 },
            { 18, 15, DIR_SOUTH, 0, 0, -1 }, /* Exceeds max 4 -> resets rock to (15,12) stage 0! */
            /* Part 2: Exact 11-step shortest-path Emerald ROM solution! */
            { 15, 13, DIR_NORTH, 1, 1,  1 }, /* Stage 0 -> 1: (11,14), max=4 */
            { 12, 14, DIR_WEST,  1, 1,  2 }, /* Leg 1 (4 steps):  Stage 1 -> 2: (15,8),  max=8 */
            { 15,  9, DIR_NORTH, 1, 0,  3 }, /* Leg 2 (8 steps):  Stage 2 -> 3: (19,14), max=8 (MAROON) */
            { 18, 14, DIR_EAST,  1, 1,  4 }, /* Leg 3 (8 steps):  Stage 3 -> 4: (12,11), max=8 */
            { 13, 11, DIR_WEST,  1, 1,  5 }, /* Leg 4 (8 steps):  Stage 4 -> 5: (18,11), max=4 */
            { 17, 11, DIR_EAST,  1, 1,  6 }, /* Leg 5 (4 steps):  Stage 5 -> 6: (15,14), max=4 (CRIMSON) */
            { 16, 14, DIR_WEST,  1, 1,  7 }, /* Leg 6 (4 steps):  Stage 6 -> 7: (11,14), max=4 */
            { 12, 14, DIR_WEST,  1, 1,  8 }, /* Leg 7 (4 steps):  Stage 7 -> 8: (19,14), max=6 */
            { 18, 14, DIR_EAST,  1, 1,  9 }, /* Leg 8 (6 steps):  Stage 8 -> 9: (15,15), max=3 (BLAZING!) */
            { 15, 14, DIR_SOUTH, 1, 1, 10 }, /* Leg 9 (3 steps):  Stage 9 -> 10: (15,10), max=3 */
            { 15, 11, DIR_NORTH, 1, 0, 11 }, /* Leg 10 (3 steps): Stage 10 SOLVED -> DEOXYS DESCENDS! */
        };
        const int nWps = (int)(sizeof(kBirthWaypoints) / sizeof(kBirthWaypoints[0]));
        if (sBirthDemoIdx >= nWps) {
            sBirthDemoBtn = 0;
            return;
        }
        /* If this waypoint's A-press already advanced the puzzle to nextStage, move cleanly to next waypoint! */
        if (kBirthWaypoints[sBirthDemoIdx].pressA && kBirthWaypoints[sBirthDemoIdx].nextStage > 0
            && sDeoxysPuzzleStage == kBirthWaypoints[sBirthDemoIdx].nextStage) {
            fprintf(stderr, "[birth-demo] wp=%d DONE -> stage=%d\n", sBirthDemoIdx, sDeoxysPuzzleStage);
            sBirthDemoIdx++;
            sBirthDemoBtn = 0;
            sBirthDemoCooldown = 2;
            return;
        }
        int px = PlayerAvatar_GetXPos(f->playerAvatar);
        int pz = PlayerAvatar_GetZPos(f->playerAvatar);
        int pdir = PlayerAvatar_GetFacingDir(f->playerAvatar);
        MapObject *pObj = PlayerAvatar_GetMapObject(f->playerAvatar);
        int moving = pObj ? MapObject_IsMoving(pObj) : 0;

        int tx = kBirthWaypoints[sBirthDemoIdx].tx;
        int tz = kBirthWaypoints[sBirthDemoIdx].tz;
        int wantDir = kBirthWaypoints[sBirthDemoIdx].dir;
        int wantA   = kBirthWaypoints[sBirthDemoIdx].pressA;
        int xFirst  = kBirthWaypoints[sBirthDemoIdx].xFirst;

        if (px == tx && pz == tz) {
            if (moving) {
                sBirthDemoBtn = 0;
            } else if (wantA && pdir != wantDir) {
                /* 1-tick tap turns player in place cleanly without stepping onto an adjacent tile! */
                sBirthDemoBtn = (wantDir == DIR_NORTH) ? PAD_KEY_UP
                              : (wantDir == DIR_SOUTH) ? PAD_KEY_DOWN
                              : (wantDir == DIR_WEST)  ? PAD_KEY_LEFT : PAD_KEY_RIGHT;
                sBirthDemoHold = 1;
                sBirthDemoCooldown = 5;
            } else if (wantA) {
                /* Hold A for 4 ticks so 30Hz field interaction cleanly catches the edge! */
                sBirthDemoBtn = PAD_BUTTON_A;
                sBirthDemoHold = 4;
                sBirthDemoCooldown = 6;
            } else {
                fprintf(stderr, "[birth-demo] wp=%d reached (%d,%d) stage=%d steps=%d\n",
                    sBirthDemoIdx, px, pz, sDeoxysPuzzleStage, sDeoxysStepCount);
                sBirthDemoBtn = 0;
                sBirthDemoIdx++;
                sBirthDemoCooldown = 4;
            }
        } else {
            unsigned key = 0;
            if (xFirst) {
                if (px < tx) key = PAD_KEY_RIGHT;
                else if (px > tx) key = PAD_KEY_LEFT;
                else if (pz < tz) key = PAD_KEY_DOWN;
                else if (pz > tz) key = PAD_KEY_UP;
            } else {
                if (pz < tz) key = PAD_KEY_DOWN;
                else if (pz > tz) key = PAD_KEY_UP;
                else if (px < tx) key = PAD_KEY_RIGHT;
                else if (px > tx) key = PAD_KEY_LEFT;
            }
            sBirthDemoBtn = key;
        }
    }
}

unsigned Vitanum_ZeroDemoButtons(unsigned physical)
{
    if (!Vitanum_ZeroDemoEnabled()) return physical;
    if (!sDemoRecording) {
        if (!sDemoWarped) {
            static u32 sBootTick = 0;
            sBootTick++;
            if ((sBootTick % 30) < 4) return PAD_BUTTON_A;
        }
        return 0;
    }
    if (sDemoDone) return 0;

    u32 t = sDemoTick++;

    if (sDemoMode == 9) {
        /* 20: Open Start Menu (X), 60: Open Party (slot 0 = Pokemon on fresh save!)
         * 130: Click Empoleon (A) -> context menu shows DEFOG & FLY!
         * 170: Down to DEFOG, 195: Press A -> HM Cut-In plays in full 16:9! */
        if (t >= 20  && t < 24)  return PAD_BUTTON_X;
        if (t >= 60  && t < 64)  return PAD_BUTTON_A;
        if (t >= 130 && t < 134) return PAD_BUTTON_A;
        if (t >= 170 && t < 174) return PAD_KEY_DOWN; /* -> Surf */
        if (t >= 184 && t < 188) return PAD_KEY_DOWN; /* -> Defog */
        if (t >= 200 && t < 204) return PAD_BUTTON_A; /* Activate Defog! */
        if (t >= 280 && t < 284) return PAD_BUTTON_A; /* Dismiss "EMPOLEON used Defog!" -> HM Cut-In! */
        if (t >= 480) {
            sDemoDone = 1;
            FILE *done = fopen("portrait-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[portrait-demo] BAG+BADGE Defog + 16:9 HM Cut-In verification complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 8) {
        if (t >= 310 && t < 390) return PAD_KEY_DOWN; /* Walk/slide south along Cycling Road */
        if (t >= 410) {
            sDemoDone = 1;
            FILE *done = fopen("devroom-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[devroom-demo] Dev Room + Cycling Road check complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 7) {
        if (t >= 70  && t < 105) return PAD_KEY_LEFT;
        if (t >= 220 && t < 255) return PAD_KEY_LEFT;
        if (t >= 495) {
            sDemoDone = 1;
            FILE *done = fopen("snow-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[snow-demo] Route 208 + Snow routes + Tester Modal capture complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 6) {
        /* 0..75: Sky Pillar Exterior -> 80..175: 1F -> 180..285: 6F Lower Terrace & 3D Staircase ->
         * 290..410: 6F Upper Summit (Zinnia & Rayquaza) -> 420+: Zinnia dialogue (8 lines) -> Battle! */
        if (t >= 420 && t < 880 && ((t - 420) % 45) < 5) return PAD_BUTTON_A;
        if (t >= 1120) {
            sDemoDone = 1;
            FILE *done = fopen("skypillar-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[skypillar-demo] Sky Pillar + Zinnia + Rayquaza verification complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 5) {
        /* 0..35: capture Battle Frontier courtyard from (48,47) showing symmetrical Victoria (43,47) & Serra (53,47)!
         * 40..72: walk 4 tiles left to (44,47) facing LEFT directly at Victoria (43,47) -> press A -> battle! */
        if (t >= 40  && t < 72)  return PAD_KEY_LEFT;
        if (t >= 90  && t < 96)  return PAD_BUTTON_A;
        if (t >= 170 && t < 176) return PAD_BUTTON_A;
        if (t >= 250 && t < 256) return PAD_BUTTON_A;
        if (t >= 330 && t < 336) return PAD_BUTTON_A;
        if (t >= 410 && t < 416) return PAD_BUTTON_A;
        if (t >= 800) {
            sDemoDone = 1;
            FILE *done = fopen("reborn-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[reborn-demo] Battle Frontier verification complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 4) {
        if (t >= 30  && t < 50)  return PAD_KEY_UP;
        if (t >= 60  && t < 64)  return PAD_BUTTON_A;
        if (t >= 110 && t < 114) return PAD_BUTTON_A;
        if (t >= 155 && t < 159) return PAD_BUTTON_A;
        if (t >= 200 && t < 204) return PAD_BUTTON_A;
        if (t >= 245 && t < 249) return PAD_BUTTON_A;
        if (t >= 290 && t < 315) return PAD_KEY_LEFT;
        if (t >= 330 && t < 355) return PAD_KEY_RIGHT;
        if (t >= 485 && t < 510) return PAD_KEY_UP;
        if (t >= 545 && t < 615) return PAD_KEY_UP;
        if (t >= 660 && t < 664) return PAD_BUTTON_A;
        if (t >= 715) {
            sDemoDone = 1;
            FILE *done = fopen("faraway-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[faraway-demo] verification complete!\n");
        }
        return 0;
    }

    if (sDemoMode == 3) {
        /* Finish cleanly ~10 seconds after Deoxys battle starts (or safety cap at 3600 ticks) */
        if ((sDeoxysAwakened && sBirthAwakenedTick > 0 && (t - sBirthAwakenedTick) >= 920) || t >= 3800) {
            sDemoDone = 1;
            if (sDemoVidFile) { fclose(sDemoVidFile); sDemoVidFile = NULL; }
            if (sDemoTsFile)  { fclose(sDemoTsFile);  sDemoTsFile = NULL; }
            FILE *done = fopen("birth-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[birth-demo] Deoxys puzzle + battle showcase complete (ticks=%u)!\n", (unsigned)t);
            return 0;
        }
        return sBirthDemoBtn;
    }

    if (sDemoMode == 2) {
        /* Kaine Lunar Tear Cave full end-to-end showcase timeline:
         *   0..60    : Stand in Lunar Tear Cave (14,14), Kaine facing north at (14,9)
         *   60..140  : Hold UP to walk 4 tiles north to (14,10) behind Kaine
         *   165..171 : Press A -> "..."
         *   235..241 : Press A -> "Where the hell am I?"
         *   315..321 : Press A -> "Emil? Nier?"
         *   395..401 : Press A -> "Goddamnit..."
         *   475..481 : Press A -> '?' emote pops above Kaine -> she turns -> "Holy-"
         *   585..591 : Press A -> "Who are you? How did you get here?"
         *   680..686 : Press A -> Moonlit VS Cut-In -> Kaine 5-frame battle -> Absol sent out!
         *   1360+    : If kaine-ace-only.enabled: mash A every 45 ticks to 1-shot Absol -> see
         *              "Tch..." + Lunar Floetta front sprite -> 1-shot Floetta -> win -> post-battle
         *              verbatim lines -> receive Lunar Floetta into party! */
        if (t >= 60  && t < 140) return PAD_KEY_UP;
        if (t >= 165 && t < 171) return PAD_BUTTON_A;
        if (t >= 235 && t < 241) return PAD_BUTTON_A;
        if (t >= 315 && t < 321) return PAD_BUTTON_A;
        if (t >= 395 && t < 401) return PAD_BUTTON_A;
        if (t >= 475 && t < 481) return PAD_BUTTON_A;
        if (t >= 585 && t < 591) return PAD_BUTTON_A;
        if (t >= 680 && t < 686) return PAD_BUTTON_A;

        if (t >= 1360 && t < 3500) {
            /* Advance battle menus (Fight -> Surf -> KO Absol -> see "Tch..." & Lunar Floetta ->
             * KO Lunar Floetta -> win -> post-battle verbatim lines -> receive Lunar Floetta!) */
            if (((t - 1360) % 48) < 5) return PAD_BUTTON_A;
        }
        /* At t=3520, open Start menu -> Pokemon Party to show Lunar Floetta's icon in party! */
        if (t >= 3520 && t < 3526) return PAD_BUTTON_X;
        if (t >= 3570 && t < 3576) return PAD_BUTTON_A;
        if (t >= 3720) {
            sDemoDone = 1;
            if (sDemoVidFile) { fclose(sDemoVidFile); sDemoVidFile = NULL; }
            if (sDemoTsFile)  { fclose(sDemoTsFile);  sDemoTsFile = NULL; }
            FILE *done = fopen("kaine-demo.done", "wb");
            if (done) { fprintf(done, "done\n"); fclose(done); }
            fprintf(stderr, "[kaine-demo] showcase capture complete!\n");
        }
        return 0;
    }

    /* Zero Spear Pillar showcase timeline */
    if (t >= 70  && t < 185) return PAD_KEY_UP;
    if (t >= 220 && t < 226) return PAD_BUTTON_A;
    if (t >= 340 && t < 346) return PAD_BUTTON_A;
    if (t >= 460 && t < 466) return PAD_BUTTON_A;
    if (t >= 580 && t < 586) return PAD_BUTTON_A;
    if (t >= 1350) {
        sDemoDone = 1;
        if (sDemoVidFile) { fclose(sDemoVidFile); sDemoVidFile = NULL; }
        if (sDemoTsFile)  { fclose(sDemoTsFile);  sDemoTsFile = NULL; }
        FILE *done = fopen("zero-demo.done", "wb");
        if (done) { fprintf(done, "done\n"); fclose(done); }
        fprintf(stderr, "[zero-demo] showcase capture complete!\n");
    }
    return 0;
}

void Vitanum_ZeroDemoRecordAudio(const int16_t *stereoInterleaved, int numFrames)
{
    if (!sDemoRecording || !stereoInterleaved || numFrames <= 0) return;
    if (sDemoDone) {
        if (sDemoAudFile) { fclose(sDemoAudFile); sDemoAudFile = NULL; }
        return;
    }
    if (!sDemoAudFile) {
        const char *afn = (sDemoMode == 3) ? "birth-demo-audio.pcm"
                        : (sDemoMode == 2) ? "kaine-demo-audio.pcm" : "zero-demo-audio.pcm";
        sDemoAudFile = fopen(afn, "wb");
    }
    if (sDemoAudFile) {
        fwrite(stereoInterleaved, sizeof(int16_t) * 2, (size_t)numFrames, sDemoAudFile);
        sDemoAudioSamples += (u64)numFrames;
    }
}

int Vitanum_ZeroDemoShouldCaptureFrame(void)
{
    if (!sDemoRecording || sDemoDone) return 0;
    u32 stride = (sDemoMode == 3) ? 3u : 6u;
    return ((sDemoTick % stride) == 0) ? 1 : 0;
}

void Vitanum_ZeroDemoRecordFrame(const u8 *rgba960x544)
{
    if (!sDemoRecording || sDemoDone || !rgba960x544) return;

    if (sDemoMode == 9) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 155)      snapId = 0; /* Party Menu showing BAG+BADGE DEFOG! */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 315) snapId = 1; /* 16:9 HM Cut-In frame A! */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 340) snapId = 2; /* 16:9 HM Cut-In frame B! */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 445) snapId = 3; /* After Defog — fog cleared! */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "portrait-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 8) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 25)  snapId = 0; /* Dev Room live with PC + Custom NPCs */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 65)  snapId = 1; /* Zero Sprite Sheet Viewer */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 110) snapId = 2; /* Rina Tennoji Sprite Sheet Viewer */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 155) snapId = 3; /* Accord Overworld Sprite Sheet Viewer */
        else if (!(sBirthSnapMask & (1 << 4)) && sDemoTick >= 205) snapId = 4; /* Dev Room PC Music Player */
        else if (!(sBirthSnapMask & (1 << 5)) && sDemoTick >= 295) snapId = 5; /* Route 206 Cycling Road still */
        else if (!(sBirthSnapMask & (1 << 6)) && sDemoTick >= 360) snapId = 6; /* Route 206 Cycling Road moving */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "devroom-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 7) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 25)  snapId = 0; /* Route 208 still #1 */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 60)  snapId = 1; /* Route 208 still #2 */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 90)  snapId = 2; /* Route 208 walking */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 170) snapId = 3; /* Route 216 still #1 */
        else if (!(sBirthSnapMask & (1 << 4)) && sDemoTick >= 210) snapId = 4; /* Route 216 still #2 */
        else if (!(sBirthSnapMask & (1 << 5)) && sDemoTick >= 240) snapId = 5; /* Route 216 walking */
        else if (!(sBirthSnapMask & (1 << 6)) && sDemoTick >= 320) snapId = 6; /* Route 217 still #1 */
        else if (!(sBirthSnapMask & (1 << 7)) && sDemoTick >= 360) snapId = 7; /* Route 217 still #2 */
        else if (!(sBirthSnapMask & (1 << 8)) && sDemoTick >= 430) snapId = 8; /* Snowpoint still #1 */
        else if (!(sBirthSnapMask & (1 << 9)) && sDemoTick >= 470) snapId = 9; /* Snowpoint still #2 */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "snow-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 6) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 30)   snapId = 0; /* Sky Pillar Exterior (golden sand, NO spawn rock, portal on sand, small grey rocks) */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 145) snapId = 1; /* Sky Pillar 1F Interior (Spear Pillar stone, real stairs, small grey rocks) */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 255) snapId = 2; /* Sky Pillar 6F Lower Terrace & 3D Stone Staircase! */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 380) snapId = 3; /* Sky Pillar 6F Upper Summit (clear sky, Spear columns, Zinnia & Rayquaza!) */
        else if (!(sBirthSnapMask & (1 << 4)) && sDemoTick >= 460) snapId = 4; /* Zinnia rewritten 2-line dialogue on 6F Apex! */
        else if (!(sBirthSnapMask & (1 << 5)) && sDemoTick >= 1060) snapId = 5; /* Zinnia live battle (Lv.80 Altaria)! */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "skypillar-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 5) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 20)  snapId = 0; /* Battle Frontier plaza with Victoria & Serra! */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 155) snapId = 1; /* Victoria dialogue box! */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 540) snapId = 2; /* Victoria VS mugshot / battle intro! */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 720) snapId = 3; /* Victoria live in-battle Lv.80 Hariyama! */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "reborn-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 4) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 90)  snapId = 0; /* Sign prompt open! */
        else if (!(sBirthSnapMask & (1 << 1)) && sDemoTick >= 358) snapId = 1; /* After closing sign & walking right! */
        else if (!(sBirthSnapMask & (1 << 2)) && sDemoTick >= 535) snapId = 2; /* Interior right after Mew dash to (14,15)! */
        else if (!(sBirthSnapMask & (1 << 3)) && sDemoTick >= 625) snapId = 3; /* Interior walking deep in tall grass! */
        else if (!(sBirthSnapMask & (1 << 4)) && sDemoTick >= 690) snapId = 4; /* Mew "Myuu..." prompt open! */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "faraway-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
        return;
    }

    if (sDemoMode == 3) {
        int snapId = -1;
        if (!(sBirthSnapMask & (1 << 0)) && sDemoTick >= 15) snapId = 0; /* Stage 0 obsidian */
        else if (!(sBirthSnapMask & (1 << 1)) && sDeoxysPuzzleStage == 3) snapId = 1; /* Stage 3 maroon */
        else if (!(sBirthSnapMask & (1 << 2)) && sDeoxysPuzzleStage == 6) snapId = 2; /* Stage 6 crimson */
        else if (!(sBirthSnapMask & (1 << 3)) && sDeoxysPuzzleStage == 9) snapId = 3; /* Stage 9 blazing scarlet */
        else if (!(sBirthSnapMask & (1 << 4)) && sDeoxysAwakened && sBirthAwakenedTick > 0 && (sDemoTick - sBirthAwakenedTick) >= 102) snapId = 4; /* Deoxys mid-sky drop! */
        else if (!(sBirthSnapMask & (1 << 5)) && sDeoxysAwakened && sBirthAwakenedTick > 0 && (sDemoTick - sBirthAwakenedTick) >= 145) snapId = 5; /* Deoxys landed in front of Lucas! */
        else if (!(sBirthSnapMask & (1 << 6)) && sDeoxysAwakened && sBirthAwakenedTick > 0 && (sDemoTick - sBirthAwakenedTick) >= 520) snapId = 6; /* Wild Lv. 70 Deoxys in battle! */
        if (snapId >= 0) {
            sBirthSnapMask |= (1 << snapId);
            char fn[64];
            snprintf(fn, sizeof(fn), "birth-demo-key-%02d.rgba", snapId);
            FILE *kf = fopen(fn, "wb");
            if (kf) {
                fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                fclose(kf);
                sDemoSnapshotsSaved++;
            }
        }
    } else if (sDemoMode == 2) {
        /* Capture keyframes across every single beat of Kaine's encounter & Lunar Floetta battle */
        static const u32 kKaineKeys[] = {
            42, 498, 768, 960,
            1860, 1920, 1980, 2040, 2100, 2190, 2280, 2400,
            2520, 2640, 2760, 2880, 3000, 3120, 3240, 3360, 3480, 3660
        };
        for (unsigned i = 0; i < sizeof(kKaineKeys) / sizeof(kKaineKeys[0]); ++i) {
            if (sDemoTick >= kKaineKeys[i] && sDemoTick < kKaineKeys[i] + 6) {
                char fn[64];
                snprintf(fn, sizeof(fn), "kaine-demo-key-%04u.rgba", (unsigned)kKaineKeys[i]);
                FILE *kf = fopen(fn, "wb");
                if (kf) {
                    fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                    fclose(kf);
                    sDemoSnapshotsSaved++;
                }
            }
        }
    } else {
        static const u32 kKeyframes[] = { 48, 195, 294, 414, 534, 624, 648, 666, 750, 840, 930, 1050, 1170, 1290 };
        for (unsigned i = 0; i < sizeof(kKeyframes) / sizeof(kKeyframes[0]); ++i) {
            if (sDemoTick >= kKeyframes[i] && sDemoTick < kKeyframes[i] + 3) {
                char fn[64];
                snprintf(fn, sizeof(fn), "zero-demo-key-%04u.rgba", (unsigned)kKeyframes[i]);
                FILE *kf = fopen(fn, "wb");
                if (kf) {
                    fwrite(rgba960x544, 1, 960 * 544 * 4, kf);
                    fclose(kf);
                    sDemoSnapshotsSaved++;
                }
            }
        }
    }

    if (!sDemoVidFile) {
        const char *vfn = (sDemoMode == 3) ? "birth-demo-video.rgb"
                        : (sDemoMode == 2) ? "kaine-demo-video.rgb" : "zero-demo-video.rgb";
        const char *tfn = (sDemoMode == 3) ? "birth-demo-ts.txt"
                        : (sDemoMode == 2) ? "kaine-demo-ts.txt" : "zero-demo-ts.txt";
        sDemoVidFile = fopen(vfn, "wb");
        sDemoTsFile  = fopen(tfn, "wb");
    }
    if (!sDemoVidFile) return;

    static u8 frameBuf[480 * 272 * 3];
    u8 *dst = frameBuf;
    for (int y = 0; y < 272; ++y) {
        int sy = 543 - (y * 2);
        const u8 *src = rgba960x544 + (size_t)sy * 960u * 4u;
        for (int x = 0; x < 480; ++x) {
            const u8 *p = src + (size_t)(x * 2) * 4u;
            *dst++ = p[0];
            *dst++ = p[1];
            *dst++ = p[2];
        }
    }
    fwrite(frameBuf, 1, sizeof(frameBuf), sDemoVidFile);
    if (sDemoTsFile) {
        fprintf(sDemoTsFile, "%u %llu\n", (unsigned)sDemoTick, (unsigned long long)sDemoAudioSamples);
    }
}
