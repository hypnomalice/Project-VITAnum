/* ============================================================================
 * Project VITAnum: Important Trainer VS Dialogue Portraits (Style 1: Clean Bust)
 * Displays the speaking important character cleanly behind the overworld
 * dialogue box on LEFT or RIGHT (configurable in Options -> VS PORTRAIT).
 *
 * Portrait sources (all decoded directly at runtime, zero extra ROM patches):
 *  - Clean 96x64 Official VS Mugshots (field_encounteffect.narc): 6 Gym/E4
 *  - Clean 96x64 Custom Boss VS Mugshots (assets/custom/): 5 Custom Bosses
 *  - Official 80x80 Trainer Sprites (trfgra.narc): 12 cut-off VS trainers +
 *    Cyrus, Mars, Jupiter, Saturn, Cheryl, Riley, Marley, Buck, Mira (21)
 *  - Official 64x128 Intro Portraits (demo/intro/intro.narc): Prof. Rowan,
 *    Barry, Lucas, Dawn (4)
 *
 * Enabled in both Dev and Tester VPKs (configurable via Options -> VS PORTRAIT).
 * ============================================================================ */

#include "constants/charcode.h"
#include "cyrus_portrait_data.h"
#include "looker_portrait_data.h"
#include "vita_ui_icons_data.h"
#include "narc.h"
#include "private_mod_detect.h"

void Vitanum_CopyVitaScreenIndicators(void *dst1536)
{
    if (dst1536) {
        memcpy(dst1536, sVitaTouchIndicatorTiles, sizeof(sVitaTouchIndicatorTiles));
    }
}

const void *Vitanum_GetVitaIntroButtonPatch(int idx, u16 *outTileId)
{
    if (idx < 0 || idx >= (int)(sizeof(sVitaIntroButtonPatches) / sizeof(sVitaIntroButtonPatches[0]))) {
        return NULL;
    }
    if (outTileId) *outTileId = sVitaIntroButtonPatches[idx].tileId;
    return sVitaIntroButtonPatches[idx].bytes;
}

#define VITANUM_PORTRAIT_TEX_W     96
#define VITANUM_PORTRAIT_TEX_H     80
#define VITANUM_PORTRAIT_SHAD_W    104
#define VITANUM_PORTRAIT_SHAD_H    88

enum VitanumDialoguePortraitID {
    VITANUM_PORTRAIT_NONE = 0,
    /* Clean Official 96x64 VS Mugshots (6) */
    VITANUM_PORTRAIT_GARDENIA,
    VITANUM_PORTRAIT_CRASHER_WAKE,
    VITANUM_PORTRAIT_MAYLENE,
    VITANUM_PORTRAIT_CANDICE,
    VITANUM_PORTRAIT_VOLKNER,
    VITANUM_PORTRAIT_FLINT,
    /* Official 80x80 Trainer Sprites — Cut-off VS Roster (12) */
    VITANUM_PORTRAIT_ROARK,
    VITANUM_PORTRAIT_FANTINA,
    VITANUM_PORTRAIT_BYRON,
    VITANUM_PORTRAIT_AARON,
    VITANUM_PORTRAIT_BERTHA,
    VITANUM_PORTRAIT_LUCIAN,
    VITANUM_PORTRAIT_CYNTHIA,
    VITANUM_PORTRAIT_DARACH,
    VITANUM_PORTRAIT_THORTON,
    VITANUM_PORTRAIT_DAHLIA,
    VITANUM_PORTRAIT_ARGENTA,
    VITANUM_PORTRAIT_PALMER,
    /* Official 80x80 Trainer Sprites — Story & Stat Trainers (9) */
    VITANUM_PORTRAIT_CYRUS,
    VITANUM_PORTRAIT_MARS,
    VITANUM_PORTRAIT_JUPITER,
    VITANUM_PORTRAIT_SATURN,
    VITANUM_PORTRAIT_CHERYL,
    VITANUM_PORTRAIT_RILEY,
    VITANUM_PORTRAIT_MARLEY,
    VITANUM_PORTRAIT_BUCK,
    VITANUM_PORTRAIT_MIRA,
    /* Official 64x128 Intro Portraits (4) + Looker (1) */
    VITANUM_PORTRAIT_ROWAN,
    VITANUM_PORTRAIT_BARRY,
    VITANUM_PORTRAIT_LUCAS,
    VITANUM_PORTRAIT_DAWN,
    VITANUM_PORTRAIT_LOOKER,
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_portraits_enum.inc"
#endif
    VITANUM_PORTRAIT_COUNT,
    /* Direct trainer-class battle sprite IDs for ALL-characters scope (200 + TrainerClass) */
    VITANUM_PORTRAIT_CLASS_BASE = 200,
    VITANUM_PORTRAIT_CLASS_MAX  = 320
};

enum PortraitSourceKind {
    PSRC_VS_NARC = 0,        /* field_encounteffect.narc 96x64 VS mugshot (64x64 + 32x64) */
    PSRC_VS_NARC_DARACH = 1, /* field_encounteffect.narc 96x64 Darach+Caitlin 8-OAM NCER */
    PSRC_TRFGRA_SCAN = 2,    /* trfgra.narc member 4 (160x80 scan, left 80x80) */
    PSRC_TRFGRA_FRAME = 3,   /* trfgra.narc member 0 specific frame */
    PSRC_INTRO_64X128 = 4,   /* demo/intro/intro.narc 64x128 portrait cropped to 64x80 */
    PSRC_EMBEDDED_96X64 = 5, /* Embedded native 96x64 4bpp VS bust portrait */
    PSRC_EMBEDDED_80X80 = 6, /* Embedded native 80x80 4bpp Platinum battle trainer sprite */
};

typedef struct OfficialPortraitEntry {
    int gfxId;
    int portraitId;
    int kind;
    int arg0; /* PSRC_VS_NARC: nclr | PSRC_TRFGRA_*: trainerClass | PSRC_INTRO: ncgr */
    int arg1; /* PSRC_VS_NARC: ncgr | PSRC_TRFGRA_FRAME: frameIdx | PSRC_INTRO: nclr */
    int arg2; /* PSRC_INTRO: cropTopY */
    int isMajor; /* 1 = MAJOR scope & ALL scope, 0 = ALL scope only */
} OfficialPortraitEntry;

static const OfficialPortraitEntry sOfficialPortraits[] = {
    /* 18 Official Gym Leaders, Elite Four, Champion & Frontier Brains (MAJOR) */
    { OBJ_EVENT_GFX_ROARK,        VITANUM_PORTRAIT_ROARK,        PSRC_TRFGRA_SCAN,   62,   0, 0, 1 },
    { OBJ_EVENT_GFX_GARDENIA,     VITANUM_PORTRAIT_GARDENIA,     PSRC_TRFGRA_SCAN,   74,   0, 0, 1 },
    { OBJ_EVENT_GFX_CRASHER_WAKE, VITANUM_PORTRAIT_CRASHER_WAKE, PSRC_TRFGRA_SCAN,   75,   0, 0, 1 },
    { OBJ_EVENT_GFX_MAYLENE,      VITANUM_PORTRAIT_MAYLENE,      PSRC_TRFGRA_SCAN,   76,   0, 0, 1 },
    { OBJ_EVENT_GFX_FANTINA,      VITANUM_PORTRAIT_FANTINA,      PSRC_TRFGRA_SCAN,   77,   0, 0, 1 },
    { OBJ_EVENT_GFX_CANDICE,      VITANUM_PORTRAIT_CANDICE,      PSRC_TRFGRA_SCAN,   78,   0, 0, 1 },
    { OBJ_EVENT_GFX_BYRON,        VITANUM_PORTRAIT_BYRON,        PSRC_TRFGRA_SCAN,   64,   0, 0, 1 },
    { OBJ_EVENT_GFX_VOLKNER,      VITANUM_PORTRAIT_VOLKNER,      PSRC_TRFGRA_SCAN,   79,   0, 0, 1 },
    { OBJ_EVENT_GFX_AARON,        VITANUM_PORTRAIT_AARON,        PSRC_TRFGRA_FRAME,  65,   7, 0, 1 },
    { OBJ_EVENT_GFX_BERTHA,       VITANUM_PORTRAIT_BERTHA,       PSRC_TRFGRA_SCAN,   66,   0, 0, 1 },
    { OBJ_EVENT_GFX_FLINT,        VITANUM_PORTRAIT_FLINT,        PSRC_TRFGRA_SCAN,   67,   0, 0, 1 },
    { OBJ_EVENT_GFX_LUCIAN,       VITANUM_PORTRAIT_LUCIAN,       PSRC_TRFGRA_SCAN,   68,   0, 0, 1 },
    { OBJ_EVENT_GFX_CYNTHIA,      VITANUM_PORTRAIT_CYNTHIA,      PSRC_TRFGRA_SCAN,   69,   0, 0, 1 },
    { OBJ_EVENT_GFX_DARACH,       VITANUM_PORTRAIT_DARACH,       PSRC_TRFGRA_SCAN,  102,   0, 0, 1 },
    { OBJ_EVENT_GFX_THORTON,      VITANUM_PORTRAIT_THORTON,      PSRC_TRFGRA_SCAN,  100,   0, 0, 1 },
    { OBJ_EVENT_GFX_DAHLIA,       VITANUM_PORTRAIT_DAHLIA,       PSRC_TRFGRA_SCAN,  101,   0, 0, 1 },
    { OBJ_EVENT_GFX_ARGENTA,      VITANUM_PORTRAIT_ARGENTA,      PSRC_TRFGRA_SCAN,   99,   0, 0, 1 },
    { OBJ_EVENT_GFX_PALMER,       VITANUM_PORTRAIT_PALMER,       PSRC_TRFGRA_SCAN,   97,   0, 0, 1 },

    /* 9 Major Story & Partner Trainers (MAJOR) */
    { OBJ_EVENT_GFX_CYRUS,        VITANUM_PORTRAIT_CYRUS,        PSRC_TRFGRA_SCAN,   86,   0, 0, 1 },
    { OBJ_EVENT_GFX_MARS,         VITANUM_PORTRAIT_MARS,         PSRC_TRFGRA_SCAN,   72,   0, 0, 1 },
    { OBJ_EVENT_GFX_JUPITER,      VITANUM_PORTRAIT_JUPITER,      PSRC_TRFGRA_SCAN,   87,   0, 0, 1 },
    { OBJ_EVENT_GFX_SATURN,       VITANUM_PORTRAIT_SATURN,       PSRC_TRFGRA_SCAN,   88,   0, 0, 1 },
    { OBJ_EVENT_GFX_CHERYL,       VITANUM_PORTRAIT_CHERYL,       PSRC_TRFGRA_SCAN,   90,   0, 0, 1 },
    { OBJ_EVENT_GFX_RILEY,        VITANUM_PORTRAIT_RILEY,        PSRC_TRFGRA_SCAN,   91,   0, 0, 1 },
    { OBJ_EVENT_GFX_MARLEY,       VITANUM_PORTRAIT_MARLEY,       PSRC_TRFGRA_SCAN,   92,   0, 0, 1 },
    { OBJ_EVENT_GFX_BUCK,         VITANUM_PORTRAIT_BUCK,         PSRC_TRFGRA_SCAN,   93,   0, 0, 1 },
    { OBJ_EVENT_GFX_MIRA,         VITANUM_PORTRAIT_MIRA,         PSRC_TRFGRA_SCAN,   94,   0, 0, 1 },

    /* 4 High-Res 64x128 Intro Portraits + Looker (MAJOR) */
    { OBJ_EVENT_GFX_PROF_ROWAN,   VITANUM_PORTRAIT_ROWAN,        PSRC_INTRO_64X128,  19,  20,  4, 1 },
    { OBJ_EVENT_GFX_BARRY,        VITANUM_PORTRAIT_BARRY,        PSRC_INTRO_64X128,  21,  22, 16, 1 },
    { OBJ_EVENT_GFX_PLAYER_M,     VITANUM_PORTRAIT_LUCAS,        PSRC_INTRO_64X128,   9,  13,  0, 1 },
    { OBJ_EVENT_GFX_PLAYER_F,     VITANUM_PORTRAIT_DAWN,         PSRC_INTRO_64X128,  14,  18,  0, 1 },
    { OBJ_EVENT_GFX_LOOKER,       VITANUM_PORTRAIT_LOOKER,       PSRC_EMBEDDED_80X80, 0,   0,  0, 1 },

    /* All Applicable Vanilla Platinum Trainer Classes (shown when PORTRAIT WHO = ALL) */
    { OBJ_EVENT_GFX_YOUNGSTER,          VITANUM_PORTRAIT_CLASS_BASE +  2, PSRC_TRFGRA_SCAN,  2, 0, 0, 0 },
    { OBJ_EVENT_GFX_LASS,               VITANUM_PORTRAIT_CLASS_BASE +  3, PSRC_TRFGRA_SCAN,  3, 0, 0, 0 },
    { OBJ_EVENT_GFX_CAMPER,             VITANUM_PORTRAIT_CLASS_BASE +  4, PSRC_TRFGRA_SCAN,  4, 0, 0, 0 },
    { OBJ_EVENT_GFX_PICNICKER,          VITANUM_PORTRAIT_CLASS_BASE +  5, PSRC_TRFGRA_SCAN,  5, 0, 0, 0 },
    { OBJ_EVENT_GFX_BUG_CATCHER,        VITANUM_PORTRAIT_CLASS_BASE +  6, PSRC_TRFGRA_SCAN,  6, 0, 0, 0 },
    { OBJ_EVENT_GFX_TWIN,               VITANUM_PORTRAIT_CLASS_BASE +  8, PSRC_TRFGRA_SCAN,  8, 0, 0, 0 },
    { OBJ_EVENT_GFX_HIKER,              VITANUM_PORTRAIT_CLASS_BASE +  9, PSRC_TRFGRA_SCAN,  9, 0, 0, 0 },
    { OBJ_EVENT_GFX_BATTLE_GIRL,        VITANUM_PORTRAIT_CLASS_BASE + 10, PSRC_TRFGRA_SCAN, 10, 0, 0, 0 },
    { OBJ_EVENT_GFX_FISHERMAN,          VITANUM_PORTRAIT_CLASS_BASE + 11, PSRC_TRFGRA_SCAN, 11, 0, 0, 0 },
    { OBJ_EVENT_GFX_CYCLIST_M,          VITANUM_PORTRAIT_CLASS_BASE + 12, PSRC_TRFGRA_SCAN, 12, 0, 0, 0 },
    { OBJ_EVENT_GFX_CYCLIST_F,          VITANUM_PORTRAIT_CLASS_BASE + 13, PSRC_TRFGRA_SCAN, 13, 0, 0, 0 },
    { OBJ_EVENT_GFX_BLACK_BELT,         VITANUM_PORTRAIT_CLASS_BASE + 14, PSRC_TRFGRA_SCAN, 14, 0, 0, 0 },
    { OBJ_EVENT_GFX_ARTIST,             VITANUM_PORTRAIT_CLASS_BASE + 15, PSRC_TRFGRA_SCAN, 15, 0, 0, 0 },
    { OBJ_EVENT_GFX_POKEMON_BREEDER_M,  VITANUM_PORTRAIT_CLASS_BASE + 16, PSRC_TRFGRA_SCAN, 16, 0, 0, 0 },
    { OBJ_EVENT_GFX_POKEMON_BREEDER_F,  VITANUM_PORTRAIT_CLASS_BASE + 17, PSRC_TRFGRA_SCAN, 17, 0, 0, 0 },
    { OBJ_EVENT_GFX_COWGIRL,            VITANUM_PORTRAIT_CLASS_BASE + 18, PSRC_TRFGRA_SCAN, 18, 0, 0, 0 },
    { OBJ_EVENT_GFX_JOGGER,             VITANUM_PORTRAIT_CLASS_BASE + 19, PSRC_TRFGRA_SCAN, 19, 0, 0, 0 },
    { OBJ_EVENT_GFX_POKEFAN_M,          VITANUM_PORTRAIT_CLASS_BASE + 20, PSRC_TRFGRA_SCAN, 20, 0, 0, 0 },
    { OBJ_EVENT_GFX_POKEFAN_F,          VITANUM_PORTRAIT_CLASS_BASE + 21, PSRC_TRFGRA_SCAN, 21, 0, 0, 0 },
    { OBJ_EVENT_GFX_ACE_TRAINER_M,      VITANUM_PORTRAIT_CLASS_BASE + 24, PSRC_TRFGRA_SCAN, 24, 0, 0, 0 },
    { OBJ_EVENT_GFX_ACE_TRAINER_F,      VITANUM_PORTRAIT_CLASS_BASE + 25, PSRC_TRFGRA_SCAN, 25, 0, 0, 0 },
    { OBJ_EVENT_GFX_WAITRESS,           VITANUM_PORTRAIT_CLASS_BASE + 26, PSRC_TRFGRA_SCAN, 26, 0, 0, 0 },
    { OBJ_EVENT_GFX_NINJA_BOY,          VITANUM_PORTRAIT_CLASS_BASE + 28, PSRC_TRFGRA_SCAN, 28, 0, 0, 0 },
    { OBJ_EVENT_GFX_RICH_BOY,           VITANUM_PORTRAIT_CLASS_BASE + 32, PSRC_TRFGRA_SCAN, 32, 0, 0, 0 },
    { OBJ_EVENT_GFX_LADY,               VITANUM_PORTRAIT_CLASS_BASE + 33, PSRC_TRFGRA_SCAN, 33, 0, 0, 0 },
    { OBJ_EVENT_GFX_GENTLEMAN,          VITANUM_PORTRAIT_CLASS_BASE + 34, PSRC_TRFGRA_SCAN, 34, 0, 0, 0 },
    { OBJ_EVENT_GFX_SOCIALITE,          VITANUM_PORTRAIT_CLASS_BASE + 35, PSRC_TRFGRA_SCAN, 35, 0, 0, 0 },
    { OBJ_EVENT_GFX_BEAUTY,             VITANUM_PORTRAIT_CLASS_BASE + 36, PSRC_TRFGRA_SCAN, 36, 0, 0, 0 },
    { OBJ_EVENT_GFX_COLLECTOR,          VITANUM_PORTRAIT_CLASS_BASE + 37, PSRC_TRFGRA_SCAN, 37, 0, 0, 0 },
    { OBJ_EVENT_GFX_POLICEMAN,          VITANUM_PORTRAIT_CLASS_BASE + 38, PSRC_TRFGRA_SCAN, 38, 0, 0, 0 },
    { OBJ_EVENT_GFX_SCIENTIST_M,        VITANUM_PORTRAIT_CLASS_BASE + 41, PSRC_TRFGRA_SCAN, 41, 0, 0, 0 },
    { OBJ_EVENT_GFX_SCIENTIST_F,        VITANUM_PORTRAIT_CLASS_BASE + 41, PSRC_TRFGRA_SCAN, 41, 0, 0, 0 },
    { OBJ_EVENT_GFX_SWIMMER_M,          VITANUM_PORTRAIT_CLASS_BASE + 42, PSRC_TRFGRA_SCAN, 42, 0, 0, 0 },
    { OBJ_EVENT_GFX_SWIMMER_F,          VITANUM_PORTRAIT_CLASS_BASE + 43, PSRC_TRFGRA_SCAN, 43, 0, 0, 0 },
    { OBJ_EVENT_GFX_TUBER_M,            VITANUM_PORTRAIT_CLASS_BASE + 44, PSRC_TRFGRA_SCAN, 44, 0, 0, 0 },
    { OBJ_EVENT_GFX_TUBER_F,            VITANUM_PORTRAIT_CLASS_BASE + 45, PSRC_TRFGRA_SCAN, 45, 0, 0, 0 },
    { OBJ_EVENT_GFX_SAILOR,             VITANUM_PORTRAIT_CLASS_BASE + 46, PSRC_TRFGRA_SCAN, 46, 0, 0, 0 },
    { OBJ_EVENT_GFX_RUIN_MANIAC,        VITANUM_PORTRAIT_CLASS_BASE + 48, PSRC_TRFGRA_SCAN, 48, 0, 0, 0 },
    { OBJ_EVENT_GFX_PSYCHIC,            VITANUM_PORTRAIT_CLASS_BASE + 49, PSRC_TRFGRA_SCAN, 49, 0, 0, 0 },
    { OBJ_EVENT_GFX_GUITARIST,          VITANUM_PORTRAIT_CLASS_BASE + 52, PSRC_TRFGRA_SCAN, 52, 0, 0, 0 },
    { OBJ_EVENT_GFX_ACE_TRAINER_SNOW_M, VITANUM_PORTRAIT_CLASS_BASE + 53, PSRC_TRFGRA_SCAN, 53, 0, 0, 0 },
    { OBJ_EVENT_GFX_ACE_TRAINER_SNOW_F, VITANUM_PORTRAIT_CLASS_BASE + 54, PSRC_TRFGRA_SCAN, 54, 0, 0, 0 },
    { OBJ_EVENT_GFX_SNOWPOINT_NPC_F,    VITANUM_PORTRAIT_CLASS_BASE + 54, PSRC_TRFGRA_SCAN, 54, 0, 0, 0 },
    { OBJ_EVENT_GFX_SKIER_M,            VITANUM_PORTRAIT_CLASS_BASE + 55, PSRC_TRFGRA_SCAN, 55, 0, 0, 0 },
    { OBJ_EVENT_GFX_SKIER_F,            VITANUM_PORTRAIT_CLASS_BASE + 56, PSRC_TRFGRA_SCAN, 56, 0, 0, 0 },
    { OBJ_EVENT_GFX_ROUGHNECK,          VITANUM_PORTRAIT_CLASS_BASE + 57, PSRC_TRFGRA_SCAN, 57, 0, 0, 0 },
    { OBJ_EVENT_GFX_CLOWN,              VITANUM_PORTRAIT_CLASS_BASE + 58, PSRC_TRFGRA_SCAN, 58, 0, 0, 0 },
    { OBJ_EVENT_GFX_WORKER,             VITANUM_PORTRAIT_CLASS_BASE + 59, PSRC_TRFGRA_SCAN, 59, 0, 0, 0 },
    { OBJ_EVENT_GFX_SCHOOL_KID_M,       VITANUM_PORTRAIT_CLASS_BASE + 60, PSRC_TRFGRA_SCAN, 60, 0, 0, 0 },
    { OBJ_EVENT_GFX_SCHOOL_KID_F,       VITANUM_PORTRAIT_CLASS_BASE + 61, PSRC_TRFGRA_SCAN, 61, 0, 0, 0 },
    { OBJ_EVENT_GFX_RANCHER,            VITANUM_PORTRAIT_CLASS_BASE + 71, PSRC_TRFGRA_SCAN, 71, 0, 0, 0 },
    { OBJ_EVENT_GFX_GRUNT_M,            VITANUM_PORTRAIT_CLASS_BASE + 73, PSRC_TRFGRA_SCAN, 73, 0, 0, 0 },
    { OBJ_EVENT_GFX_PARASOL_LADY,       VITANUM_PORTRAIT_CLASS_BASE + 80, PSRC_TRFGRA_SCAN, 80, 0, 0, 0 },
    { OBJ_EVENT_GFX_WAITER,             VITANUM_PORTRAIT_CLASS_BASE + 81, PSRC_TRFGRA_SCAN, 81, 0, 0, 0 },
    { OBJ_EVENT_GFX_CAMERAMAN,          VITANUM_PORTRAIT_CLASS_BASE + 83, PSRC_TRFGRA_SCAN, 83, 0, 0, 0 },
    { OBJ_EVENT_GFX_REPORTER,           VITANUM_PORTRAIT_CLASS_BASE + 84, PSRC_TRFGRA_SCAN, 84, 0, 0, 0 },
    { OBJ_EVENT_GFX_IDOL,               VITANUM_PORTRAIT_CLASS_BASE + 85, PSRC_TRFGRA_SCAN, 85, 0, 0, 0 },
    { OBJ_EVENT_GFX_GRUNT_F,            VITANUM_PORTRAIT_CLASS_BASE + 89, PSRC_TRFGRA_SCAN, 89, 0, 0, 0 },
    { OBJ_EVENT_GFX_MAID,               VITANUM_PORTRAIT_CLASS_BASE + 98, PSRC_TRFGRA_SCAN, 98, 0, 0, 0 },
};

/* Mode: 0 = OFF, 1 = LEFT, 2 = RIGHT; Scope: 0 = MAJOR, 1 = ALL */
static int sPortraitModeInit = 0;
static int sPortraitMode = 2;
static int sPortraitScopeInit = 0;
static int sPortraitScope = 0;

static volatile int sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
static volatile int sPortraitDecodedSpeaker = VITANUM_PORTRAIT_NONE;
static volatile int sPortraitMessageOpen = 0;
static volatile int sPortraitReady = 0;
static volatile unsigned sPortraitRevision = 0;
static volatile int sPortraitAnimFrame = 0;
static const void *sPortraitOwnerObj = NULL;
static int sPortraitRoomOwner = 0;
static int sPortraitCustomLocked = 0;

/* Display geometry for the currently decoded portrait (sleeker ~22% smaller scale) */
static int sPortraitDrawW = 216;
static int sPortraitDrawH = 180;
static int sPortraitTuckPx = 16;
static int sPortraitSideMarginPx = -10;

/* Universal 96x80 RGBA8888 sprite canvas + 104x88 blurred drop shadow (4px pad) */
static uint32_t sPortraitRGBA[VITANUM_PORTRAIT_TEX_W * VITANUM_PORTRAIT_TEX_H];
static uint32_t sPortraitShadowRGBA[VITANUM_PORTRAIT_SHAD_W * VITANUM_PORTRAIT_SHAD_H];

int Vitanum_DialoguePortraitMode(void)
{
    if (!sPortraitModeInit) {
        sPortraitModeInit = 1;
        sPortraitMode = 2; /* Default: RIGHT */
        FILE *fp = fopen("dialogue_portrait.cfg", "rb");
        if (fp) {
            int c = fgetc(fp);
            if (c >= '0' && c <= '2') sPortraitMode = c - '0';
            fclose(fp);
        }
    }
    return sPortraitMode;
}

void Vitanum_SetDialoguePortraitMode(int mode)
{
    if (mode < 0) mode = 0;
    if (mode > 2) mode = 2;
    sPortraitModeInit = 1;
    sPortraitMode = mode;
    FILE *fp = fopen("dialogue_portrait.cfg", "wb");
    if (fp) {
        fputc('0' + mode, fp);
        fputc('\n', fp);
        fclose(fp);
    }
    if (mode == 0) {
        sPortraitAnimFrame = 0;
    }
}

int Vitanum_DialoguePortraitScope(void)
{
    if (!sPortraitScopeInit) {
        sPortraitScopeInit = 1;
        sPortraitScope = 0; /* Default: MAJOR */
        FILE *fp = fopen("dialogue_portrait_scope.cfg", "rb");
        if (fp) {
            int c = fgetc(fp);
            if (c >= '0' && c <= '1') sPortraitScope = c - '0';
            fclose(fp);
        }
    }
    return sPortraitScope;
}

void Vitanum_SetDialoguePortraitScope(int scope)
{
    if (scope < 0) scope = 0;
    if (scope > 1) scope = 1;
    sPortraitScopeInit = 1;
    sPortraitScope = scope;
    FILE *fp = fopen("dialogue_portrait_scope.cfg", "wb");
    if (fp) {
        fputc('0' + scope, fp);
        fputc('\n', fp);
        fclose(fp);
    }
}

static inline uint32_t PortraitBgr555ToRgba(uint16_t c, int isTransparent)
{
    if (isTransparent) return 0u;
    uint32_t r = ((c & 31u) << 3) | ((c & 31u) >> 2);
    uint32_t g = (((c >> 5) & 31u) << 3) | (((c >> 5) & 31u) >> 2);
    uint32_t b = (((c >> 10) & 31u) << 3) | (((c >> 10) & 31u) >> 2);
    return (0xFFu << 24) | (b << 16) | (g << 8) | r;
}

static void PortraitDecodePal16(const u8 *nclr, uint32_t pal[16])
{
    u32 plttOff = 40u;
    if (nclr) {
        u32 rel = (u32)nclr[36] | ((u32)nclr[37] << 8) | ((u32)nclr[38] << 16) | ((u32)nclr[39] << 24);
        if (rel <= 64u) plttOff = 24u + rel;
    }
    const u8 *p = nclr + plttOff;
    for (int i = 0; i < 16; ++i) {
        uint16_t c = (uint16_t)p[i * 2] | ((uint16_t)p[i * 2 + 1] << 8);
        pal[i] = PortraitBgr555ToRgba(c, i == 0);
    }
}

static void PortraitBuildShadowFromSprite(void)
{
    static uint8_t maskA[VITANUM_PORTRAIT_SHAD_W * VITANUM_PORTRAIT_SHAD_H];
    static uint8_t maskB[VITANUM_PORTRAIT_SHAD_W * VITANUM_PORTRAIT_SHAD_H];
    memset(maskA, 0, sizeof(maskA));
    for (int y = 0; y < VITANUM_PORTRAIT_TEX_H; ++y) {
        for (int x = 0; x < VITANUM_PORTRAIT_TEX_W; ++x) {
            maskA[(y + 4) * VITANUM_PORTRAIT_SHAD_W + (x + 4)] =
                (uint8_t)(sPortraitRGBA[y * VITANUM_PORTRAIT_TEX_W + x] >> 24);
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < VITANUM_PORTRAIT_SHAD_H; ++y) {
            const uint8_t *row = maskA + y * VITANUM_PORTRAIT_SHAD_W;
            uint8_t *dst = maskB + y * VITANUM_PORTRAIT_SHAD_W;
            for (int x = 0; x < VITANUM_PORTRAIT_SHAD_W; ++x) {
                int sum = 0;
                for (int dx = -2; dx <= 2; ++dx) {
                    int sx = x + dx;
                    if (sx >= 0 && sx < VITANUM_PORTRAIT_SHAD_W) sum += row[sx];
                }
                dst[x] = (uint8_t)(sum / 5);
            }
        }
        for (int y = 0; y < VITANUM_PORTRAIT_SHAD_H; ++y) {
            uint8_t *dst = maskA + y * VITANUM_PORTRAIT_SHAD_W;
            for (int x = 0; x < VITANUM_PORTRAIT_SHAD_W; ++x) {
                int sum = 0;
                for (int dy = -2; dy <= 2; ++dy) {
                    int sy = y + dy;
                    if (sy >= 0 && sy < VITANUM_PORTRAIT_SHAD_H) sum += maskB[sy * VITANUM_PORTRAIT_SHAD_W + x];
                }
                dst[x] = (uint8_t)(sum / 5);
            }
        }
    }
    for (int i = 0; i < VITANUM_PORTRAIT_SHAD_W * VITANUM_PORTRAIT_SHAD_H; ++i) {
        uint32_t a = ((uint32_t)maskA[i] * 124u) / 255u;
        sPortraitShadowRGBA[i] = (a == 0u) ? 0u : ((a << 24) | (26u << 16) | (12u << 8) | 8u);
    }
}

/* Shift sprite downward inside 96x80 so its lowest opaque row rests flush at y = 79 */
static void PortraitBottomAlign80(void)
{
    int botY = -1;
    for (int y = VITANUM_PORTRAIT_TEX_H - 1; y >= 0 && botY < 0; --y) {
        const uint32_t *row = sPortraitRGBA + y * VITANUM_PORTRAIT_TEX_W;
        for (int x = 0; x < VITANUM_PORTRAIT_TEX_W; ++x) {
            if ((row[x] >> 24) != 0u) { botY = y; break; }
        }
    }
    if (botY >= 0 && botY < VITANUM_PORTRAIT_TEX_H - 1) {
        int shift = (VITANUM_PORTRAIT_TEX_H - 1) - botY;
        for (int y = VITANUM_PORTRAIT_TEX_H - 1; y >= shift; --y) {
            memcpy(sPortraitRGBA + y * VITANUM_PORTRAIT_TEX_W,
                   sPortraitRGBA + (y - shift) * VITANUM_PORTRAIT_TEX_W,
                   VITANUM_PORTRAIT_TEX_W * sizeof(uint32_t));
        }
        memset(sPortraitRGBA, 0, (size_t)shift * VITANUM_PORTRAIT_TEX_W * sizeof(uint32_t));
    }
}

static int PortraitDecodeVsMugshot96x64(const u8 *nclr, u32 nclrSize, const u8 *ncgr, u32 ncgrSize)
{
    if (!nclr || !ncgr || nclrSize < 72u || ncgrSize < (48u + 96u * 32u)) return 0;
    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));

    uint32_t pal[16];
    PortraitDecodePal16(nclr, pal);
    const u8 *raw = ncgr + 48;
    const int yBase = 16; /* Bottom-aligned into 96x80 (rows 16..79) */

    /* Left 64x64 block: tiles 0..63 */
    for (int ti = 0; ti < 64; ++ti) {
        int tx = (ti & 7) * 8;
        int ty = yBase + (ti >> 3) * 8;
        const u8 *tile = raw + ti * 32;
        for (int py = 0; py < 8; ++py) {
            uint32_t *dst = sPortraitRGBA + (ty + py) * VITANUM_PORTRAIT_TEX_W + tx;
            const u8 *row = tile + py * 4;
            for (int px = 0; px < 4; ++px) {
                u8 b = row[px];
                dst[px * 2]     = pal[b & 0xFu];
                dst[px * 2 + 1] = pal[(b >> 4) & 0xFu];
            }
        }
    }
    /* Right 32x64 block: tiles 64..95 */
    for (int ti = 0; ti < 32; ++ti) {
        int tx = 64 + (ti & 3) * 8;
        int ty = yBase + (ti >> 2) * 8;
        const u8 *tile = raw + (64 + ti) * 32;
        for (int py = 0; py < 8; ++py) {
            uint32_t *dst = sPortraitRGBA + (ty + py) * VITANUM_PORTRAIT_TEX_W + tx;
            const u8 *row = tile + py * 4;
            for (int px = 0; px < 4; ++px) {
                u8 b = row[px];
                dst[px * 2]     = pal[b & 0xFu];
                dst[px * 2 + 1] = pal[(b >> 4) & 0xFu];
            }
        }
    }

    /* 2.25x scale: 96x64 VS bust -> 216x144, tucked 16px flush behind box, centered with Barry */
    sPortraitDrawW = 216;
    sPortraitDrawH = 180;
    sPortraitTuckPx = 16;
    sPortraitSideMarginPx = -10;
    PortraitBuildShadowFromSprite();
    return 1;
}

#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_portraits_mugshot.inc"
#else
int Vitanum_CustomEnc_GetBossMugshot96x64(int slot, uint32_t *out96x64)
{
    (void)slot; (void)out96x64;
    return 0;
}
#endif

static int PortraitDecodeVsMugshotDarach(const u8 *nclr, u32 nclrSize, const u8 *ncgr, u32 ncgrSize)
{
    if (!nclr || !ncgr || nclrSize < 72u || ncgrSize < (48u + 96u * 32u)) return 0;
    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));

    uint32_t pal[16];
    PortraitDecodePal16(nclr, pal);
    const u8 *raw = ncgr + 48;
    const int yBase = 16;

    /* Exact 8-OAM NCER layout from field_encounteffect[111] (Darach + Caitlin) */
    static const int oams[8][5] = {
        {  0,  0, 4, 8,  0 },
        { 32,  0, 2, 4, 32 },
        { 48,  0, 1, 4, 40 },
        { 32, 32, 2, 4, 44 },
        { 48, 32, 1, 4, 52 },
        { 56,  0, 4, 8, 56 },
        { 88,  0, 1, 4, 88 },
        { 88, 32, 1, 4, 92 },
    };
    for (int k = 0; k < 8; ++k) {
        int ox = oams[k][0], oy = oams[k][1], bw = oams[k][2], bh = oams[k][3], st = oams[k][4];
        for (int i = 0; i < bw * bh; ++i) {
            int tx = ox + (i % bw) * 8;
            int ty = yBase + oy + (i / bw) * 8;
            const u8 *tile = raw + (st + i) * 32;
            for (int py = 0; py < 8; ++py) {
                uint32_t *dst = sPortraitRGBA + (ty + py) * VITANUM_PORTRAIT_TEX_W + tx;
                const u8 *row = tile + py * 4;
                for (int px = 0; px < 4; ++px) {
                    u8 b = row[px];
                    dst[px * 2]     = pal[b & 0xFu];
                    dst[px * 2 + 1] = pal[(b >> 4) & 0xFu];
                }
            }
        }
    }

    sPortraitDrawW = 216;
    sPortraitDrawH = 180;
    sPortraitTuckPx = 16;
    sPortraitSideMarginPx = -10;
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitDecodeTrfgraScan80x80(int trainerClass)
{
    static u8 nclrBuf[552];
    static u8 scanBuf[6448];
    NARC_ReadWholeMemberByIndexPair(nclrBuf, NARC_INDEX_POKETOOL__TRGRA__TRFGRA, trainerClass * 5 + 1);
    NARC_ReadWholeMemberByIndexPair(scanBuf, NARC_INDEX_POKETOOL__TRGRA__TRFGRA, trainerClass * 5 + 4);

    uint32_t pal[16];
    PortraitDecodePal16(nclrBuf, pal);

    /* Decrypt 160x80 Platinum trainer scan buffer (6400 bytes = 3200 u16s) */
    u16 *words = (u16 *)(scanBuf + 48);
    u32 seed = words[0];
    for (int i = 0; i < 3200; ++i) {
        words[i] ^= (u16)(seed & 0xFFFFu);
        seed = seed * 0x41C64E6Du + 0x6073u;
    }

    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));
    const u8 *dec = scanBuf + 48;
    /* Left 80x80 of the 160x80 untiled scan, centered horizontally at x = 8..87 */
    for (int y = 0; y < 80; ++y) {
        uint32_t *dst = sPortraitRGBA + y * VITANUM_PORTRAIT_TEX_W + 8;
        const u8 *row = dec + y * 80; /* 160px @ 4bpp = 80 bytes/row */
        for (int x = 0; x < 40; ++x) {
            u8 b = row[x];
            dst[x * 2]     = pal[b & 0xFu];
            dst[x * 2 + 1] = pal[(b >> 4) & 0xFu];
        }
    }

    PortraitBottomAlign80();
    /* 2.5x scale waist-up framing matched to Barry (148px visible above box, centered x=760) */
    sPortraitDrawW = 240;
    sPortraitDrawH = 200;
    sPortraitTuckPx = 52;
    sPortraitSideMarginPx = -44;
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitDecodeTrfgraFrameBuf80x80(const u8 *nclrData, u32 nclrSize, const u8 *frameData, u32 frameSize, int drawW, int drawH, int tuckPx, int sideMarginPx)
{
    if (!nclrData || nclrSize < 72 || !frameData || frameSize < 3200) return 0;

    uint32_t pal[16];
    PortraitDecodePal16(nclrData, pal);
    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));

    static const int sub[6][4] = {
        { 0, 0, 8, 8 }, { 8, 0, 2, 4 }, { 8, 4, 2, 4 },
        { 0, 8, 4, 2 }, { 4, 8, 4, 2 }, { 8, 8, 2, 2 }
    };
    int ti = 0;
    for (int s = 0; s < 6; ++s) {
        int ox = sub[s][0], oy = sub[s][1], bw = sub[s][2], bh = sub[s][3];
        for (int i = 0; i < bw * bh; ++i) {
            int tx = 8 + (ox + (i % bw)) * 8;
            int ty = (oy + (i / bw)) * 8;
            const u8 *tile = frameData + ti * 32;
            for (int py = 0; py < 8; ++py) {
                uint32_t *dst = sPortraitRGBA + (ty + py) * VITANUM_PORTRAIT_TEX_W + tx;
                const u8 *row = tile + py * 4;
                for (int px = 0; px < 4; ++px) {
                    u8 b = row[px];
                    dst[px * 2]     = pal[b & 0xFu];
                    dst[px * 2 + 1] = pal[(b >> 4) & 0xFu];
                }
            }
            ti++;
        }
    }

    PortraitBottomAlign80();
    sPortraitDrawW = drawW;
    sPortraitDrawH = drawH;
    sPortraitTuckPx = tuckPx;
    sPortraitSideMarginPx = sideMarginPx;
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitDecodeTrfgraFrame80x80(int trainerClass, int frameIdx)
{
    static u8 nclrBuf[552];
    static u8 frameBuf[3200];
    NARC_ReadWholeMemberByIndexPair(nclrBuf, NARC_INDEX_POKETOOL__TRGRA__TRFGRA, trainerClass * 5 + 1);
    NARC_ReadFromMemberByIndexPair(frameBuf, NARC_INDEX_POKETOOL__TRGRA__TRFGRA,
        trainerClass * 5 + 0, 48 + frameIdx * 3200, 3200);
    return PortraitDecodeTrfgraFrameBuf80x80(nclrBuf, sizeof(nclrBuf), frameBuf, sizeof(frameBuf), 240, 200, 52, -44);
}

static int PortraitDecodeIntro64x128(int ncgrMember, int nclrMember, int cropTopY)
{
    static u8 nclrBuf[552];
    static u8 ncgrBuf[4160];
    static uint32_t full64x128[64 * 128];
    NARC_ReadWholeMemberByIndexPair(nclrBuf, NARC_INDEX_DEMO__INTRO__INTRO, nclrMember);
    NARC_ReadWholeMemberByIndexPair(ncgrBuf, NARC_INDEX_DEMO__INTRO__INTRO, ncgrMember);

    uint32_t pal[16];
    PortraitDecodePal16(nclrBuf, pal);
    const u8 *raw = ncgrBuf + 48;

    memset(full64x128, 0, sizeof(full64x128));
    for (int ti = 0; ti < 128; ++ti) {
        int tx = (ti & 7) * 8;
        int ty = (ti >> 3) * 8;
        const u8 *tile = raw + ti * 32;
        for (int py = 0; py < 8; ++py) {
            uint32_t *dst = full64x128 + (ty + py) * 64 + tx;
            const u8 *row = tile + py * 4;
            for (int px = 0; px < 4; ++px) {
                u8 b = row[px];
                dst[px * 2]     = pal[b & 0xFu];
                dst[px * 2 + 1] = pal[(b >> 4) & 0xFu];
            }
        }
    }

    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));
    if (cropTopY < 0) cropTopY = 0;
    if (cropTopY > 48) cropTopY = 48;
    /* Copy 64x80 upper body centered at x = 16..79 */
    for (int y = 0; y < 80; ++y) {
        memcpy(sPortraitRGBA + y * VITANUM_PORTRAIT_TEX_W + 16,
               full64x128 + (cropTopY + y) * 64,
               64 * sizeof(uint32_t));
    }

    /* 2.0x scale: 64x80 upper body -> 128x160, tucked 12px behind box (~148px visible!) */
    sPortraitDrawW = 192;
    sPortraitDrawH = 160;
    sPortraitTuckPx = 12;
    sPortraitSideMarginPx = -20; /* Compensates for 16px side pad (32px @ 2.0x) */
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitDecodeEmbedded96x64(const uint16_t pal16[16], const uint8_t *pixels4bpp)
{
    if (!pal16 || !pixels4bpp) return 0;
    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));

    uint32_t pal[16];
    for (int i = 0; i < 16; ++i) {
        pal[i] = PortraitBgr555ToRgba(pal16[i], i == 0);
    }

    const int yBase = 16; /* Bottom-aligned into 96x80 (rows 16..79) */
    for (int y = 0; y < 64; ++y) {
        uint32_t *dst = sPortraitRGBA + (yBase + y) * VITANUM_PORTRAIT_TEX_W;
        const uint8_t *src = pixels4bpp + y * 48;
        for (int xb = 0; xb < 48; ++xb) {
            uint8_t b = src[xb];
            dst[xb * 2]     = pal[b & 0xFu];
            dst[xb * 2 + 1] = pal[(b >> 4) & 0xFu];
        }
    }

    /* Match official 96x64 VS mugshot framing (flush behind dialogue box, aligned with Barry) */
    sPortraitDrawW = 216;
    sPortraitDrawH = 180;
    sPortraitTuckPx = 16;
    sPortraitSideMarginPx = -10;
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitDecodeEmbedded80x80(const uint16_t pal16[16], const uint8_t *pixels4bpp)
{
    if (!pal16 || !pixels4bpp) return 0;
    memset(sPortraitRGBA, 0, sizeof(sPortraitRGBA));

    uint32_t pal[16];
    for (int i = 0; i < 16; ++i) {
        pal[i] = PortraitBgr555ToRgba(pal16[i], i == 0);
    }

    for (int y = 0; y < 80; ++y) {
        uint32_t *dst = sPortraitRGBA + y * VITANUM_PORTRAIT_TEX_W + 8;
        const uint8_t *src = pixels4bpp + y * 40;
        for (int xb = 0; xb < 40; ++xb) {
            uint8_t b = src[xb];
            dst[xb * 2]     = pal[b & 0xFu];
            dst[xb * 2 + 1] = pal[(b >> 4) & 0xFu];
        }
    }

    PortraitBottomAlign80();
    sPortraitDrawW = 240;
    sPortraitDrawH = 200;
    sPortraitTuckPx = 52;
    sPortraitSideMarginPx = -44;
    PortraitBuildShadowFromSprite();
    return 1;
}

static int PortraitLoadForSpeaker(int portraitId)
{
    int isClassId = (portraitId >= VITANUM_PORTRAIT_CLASS_BASE && portraitId < VITANUM_PORTRAIT_CLASS_MAX);
    if (!isClassId && (portraitId <= VITANUM_PORTRAIT_NONE || portraitId >= VITANUM_PORTRAIT_COUNT)) return 0;
    if (sPortraitDecodedSpeaker == portraitId && sPortraitReady) return 1;

    sPortraitReady = 0;
    __sync_synchronize();

    int ok = 0;
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_portraits_load.inc"
#endif
    if (isClassId) {
        ok = PortraitDecodeTrfgraScan80x80(portraitId - VITANUM_PORTRAIT_CLASS_BASE);
    } else {
        const OfficialPortraitEntry *entry = NULL;
        for (size_t i = 0; i < sizeof(sOfficialPortraits) / sizeof(sOfficialPortraits[0]); ++i) {
            if (sOfficialPortraits[i].portraitId == portraitId) {
                entry = &sOfficialPortraits[i];
                break;
            }
        }
        if (entry) {
            if (entry->kind == PSRC_VS_NARC || entry->kind == PSRC_VS_NARC_DARACH) {
                static u8 nclrBuf[552];
                static u8 ncgrBuf[3120];
                NARC_ReadWholeMemberByIndexPair(nclrBuf, NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT, entry->arg0);
                NARC_ReadWholeMemberByIndexPair(ncgrBuf, NARC_INDEX_GRAPHIC__FIELD_ENCOUNTEFFECT, entry->arg1);
                if (entry->kind == PSRC_VS_NARC_DARACH) {
                    ok = PortraitDecodeVsMugshotDarach(nclrBuf, sizeof(nclrBuf), ncgrBuf, sizeof(ncgrBuf));
                } else {
                    ok = PortraitDecodeVsMugshot96x64(nclrBuf, sizeof(nclrBuf), ncgrBuf, sizeof(ncgrBuf));
                }
            } else if (entry->kind == PSRC_TRFGRA_SCAN) {
                ok = PortraitDecodeTrfgraScan80x80(entry->arg0);
            } else if (entry->kind == PSRC_TRFGRA_FRAME) {
                ok = PortraitDecodeTrfgraFrame80x80(entry->arg0, entry->arg1);
            } else if (entry->kind == PSRC_INTRO_64X128) {
                ok = PortraitDecodeIntro64x128(entry->arg0, entry->arg1, entry->arg2);
            } else if (entry->kind == PSRC_EMBEDDED_96X64) {
                if (portraitId == VITANUM_PORTRAIT_CYRUS) {
                    ok = PortraitDecodeEmbedded96x64(sCyrusVsPortraitPal16, sCyrusVsPortrait4bpp);
                }
            } else if (entry->kind == PSRC_EMBEDDED_80X80) {
                if (portraitId == VITANUM_PORTRAIT_LOOKER) {
                    ok = PortraitDecodeEmbedded80x80(sLookerPortraitPal16, sLookerPortrait80x80_4bpp);
                }
            }
        }
    }

    if (ok) {
        sPortraitDecodedSpeaker = portraitId;
        __sync_synchronize();
        sPortraitRevision++;
        sPortraitReady = 1;
        fprintf(stderr, "[vs_portrait] Loaded portraitId=%d (%dx%d tuck=%d rev=%u)\n",
            portraitId, sPortraitDrawW, sPortraitDrawH, sPortraitTuckPx, (unsigned)sPortraitRevision);
    } else {
        sPortraitDecodedSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitReady = 0;
    }
    return ok;
}

void Vitanum_DialoguePortrait_Clear(void)
{
    sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
    sPortraitOwnerObj = NULL;
    sPortraitRoomOwner = 0;
    sPortraitCustomLocked = 0;
    sPortraitMessageOpen = 0;
    sPortraitAnimFrame = 0;
}

void Vitanum_DialoguePortrait_OnObjectDeleted(const void *obj)
{
    if (obj != NULL && obj == sPortraitOwnerObj) {
        sPortraitOwnerObj = NULL;
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitAnimFrame = 0;
    }
}

void Vitanum_DialoguePortrait_SetCustom(int portraitId)
{
    if (!Vitanum_CustomContentEnabled() || Vitanum_DialoguePortraitMode() == 0) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitOwnerObj = NULL;
        sPortraitRoomOwner = 0;
        sPortraitCustomLocked = 0;
        return;
    }
    if (portraitId <= VITANUM_PORTRAIT_NONE || portraitId >= VITANUM_PORTRAIT_COUNT) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitOwnerObj = NULL;
        sPortraitRoomOwner = 0;
        sPortraitCustomLocked = 0;
        return;
    }
    sPortraitOwnerObj = NULL;
    sPortraitRoomOwner = 0;
    sPortraitCustomLocked = 1;
    if (PortraitLoadForSpeaker(portraitId)) {
        if (sPortraitSpeaker != portraitId) {
            sPortraitAnimFrame = 0;
        }
        sPortraitSpeaker = portraitId;
    }
}

void Vitanum_DialoguePortrait_SetByGfxIdEx(int gfxId, int mapId, const void *ownerObj)
{
    if (Vitanum_DialoguePortraitMode() == 0) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitOwnerObj = NULL;
        sPortraitRoomOwner = 0;
        sPortraitCustomLocked = 0;
        return;
    }
    int matched = VITANUM_PORTRAIT_NONE;
    int isRoomOwner = 0;
    if (gfxId >= 0) {
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_portraits_gfxguard.inc"
#endif
        int allowAll = Vitanum_DialoguePortraitScope();
        for (size_t i = 0; i < sizeof(sOfficialPortraits) / sizeof(sOfficialPortraits[0]); ++i) {
            if (sOfficialPortraits[i].gfxId == gfxId) {
                if (sOfficialPortraits[i].isMajor || allowAll) {
                    matched = sOfficialPortraits[i].portraitId;
                }
                break;
            }
        }
    } else {
        /* Walk-in room triggers (object == NULL) inside single-boss League rooms */
        switch (mapId) {
        case MAP_HEADER_POKEMON_LEAGUE_AARON_ROOM:    matched = VITANUM_PORTRAIT_AARON;   isRoomOwner = 1; break;
        case MAP_HEADER_POKEMON_LEAGUE_BERTHA_ROOM:   matched = VITANUM_PORTRAIT_BERTHA;  isRoomOwner = 1; break;
        case MAP_HEADER_POKEMON_LEAGUE_FLINT_ROOM:    matched = VITANUM_PORTRAIT_FLINT;   isRoomOwner = 1; break;
        case MAP_HEADER_POKEMON_LEAGUE_LUCIAN_ROOM:   matched = VITANUM_PORTRAIT_LUCIAN;  isRoomOwner = 1; break;
        case MAP_HEADER_POKEMON_LEAGUE_CHAMPION_ROOM: matched = VITANUM_PORTRAIT_CYNTHIA; isRoomOwner = 1; break;
        default: break;
        }
    }

    sPortraitCustomLocked = 0;
    if (matched != VITANUM_PORTRAIT_NONE && PortraitLoadForSpeaker(matched)) {
        if (sPortraitSpeaker != matched) {
            sPortraitAnimFrame = 0;
        }
        sPortraitSpeaker = matched;
        sPortraitOwnerObj = ownerObj;
        sPortraitRoomOwner = isRoomOwner;
    } else {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitOwnerObj = NULL;
        sPortraitRoomOwner = 0;
    }
}

void Vitanum_DialoguePortrait_SetByGfxId(int gfxId, int mapId)
{
    Vitanum_DialoguePortrait_SetByGfxIdEx(gfxId, mapId, NULL);
}

static int PortraitDecodeCharAscii(u16 ch)
{
    if (ch >= CHAR_A && ch <= CHAR_Z) return 'a' + (int)(ch - CHAR_A);
    if (ch >= CHAR_a && ch <= CHAR_z) return 'a' + (int)(ch - CHAR_a);
    if (ch >= CHAR_0 && ch <= CHAR_9) return '0' + (int)(ch - CHAR_0);
    if (ch == CHAR_SPACE || ch == CHAR_NUM_SPACE) return ' ';
    if (ch == CHAR_PERIOD) return '.';
    if (ch == CHAR_MINUS) return '-';
    if (ch == CHAR_COLON) return ':';
    if (ch == CHAR_QUESTION) return '?';
    return 0;
}

static int PortraitDecodeCharsLower(const u16 *src, char *dst, int dstCap)
{
    int out = 0;
    if (!src || dstCap <= 1) {
        if (dst && dstCap > 0) dst[0] = '\0';
        return 0;
    }
    for (int i = 0; src[i] != CHAR_EOS && i < 64 && out < dstCap - 1; ++i) {
        u16 ch = src[i];
        if (ch == CHAR_CR) break;
        if (ch == CHAR_FORMAT_ARG) {
            /* Format tag: 0xFFFE, cmd, argCount, args... */
            if (src[i + 1] == CHAR_EOS || src[i + 2] == CHAR_EOS) break;
            int nArgs = (int)src[i + 2];
            if (nArgs < 0 || nArgs > 8) break;
            i += 2 + nArgs;
            continue;
        }
        int c = PortraitDecodeCharAscii(ch);
        if (c) dst[out++] = (char)c;
    }
    dst[out] = '\0';
    return out;
}

static int PortraitLookupSpeakerName(const char *name, const char *rivalLower)
{
    static const struct { const char *name; int id; } kSpeakers[] = {
        { "cynthia",        VITANUM_PORTRAIT_CYNTHIA },
        { "cyrus",          VITANUM_PORTRAIT_CYRUS },
        { "mars",           VITANUM_PORTRAIT_MARS },
        { "jupiter",        VITANUM_PORTRAIT_JUPITER },
        { "saturn",         VITANUM_PORTRAIT_SATURN },
        { "rowan",          VITANUM_PORTRAIT_ROWAN },
        { "prof. rowan",    VITANUM_PORTRAIT_ROWAN },
        { "professor",      VITANUM_PORTRAIT_ROWAN },
        { "professor rowan",VITANUM_PORTRAIT_ROWAN },
        { "barry",          VITANUM_PORTRAIT_BARRY },
        { "lucas",          VITANUM_PORTRAIT_LUCAS },
        { "dawn",           VITANUM_PORTRAIT_DAWN },
        { "roark",          VITANUM_PORTRAIT_ROARK },
        { "gardenia",       VITANUM_PORTRAIT_GARDENIA },
        { "maylene",        VITANUM_PORTRAIT_MAYLENE },
        { "wake",           VITANUM_PORTRAIT_CRASHER_WAKE },
        { "crasher wake",   VITANUM_PORTRAIT_CRASHER_WAKE },
        { "fantina",        VITANUM_PORTRAIT_FANTINA },
        { "byron",          VITANUM_PORTRAIT_BYRON },
        { "candice",        VITANUM_PORTRAIT_CANDICE },
        { "volkner",        VITANUM_PORTRAIT_VOLKNER },
        { "aaron",          VITANUM_PORTRAIT_AARON },
        { "bertha",         VITANUM_PORTRAIT_BERTHA },
        { "flint",          VITANUM_PORTRAIT_FLINT },
        { "lucian",         VITANUM_PORTRAIT_LUCIAN },
        { "palmer",         VITANUM_PORTRAIT_PALMER },
        { "thorton",        VITANUM_PORTRAIT_THORTON },
        { "dahlia",         VITANUM_PORTRAIT_DAHLIA },
        { "darach",         VITANUM_PORTRAIT_DARACH },
        { "argenta",        VITANUM_PORTRAIT_ARGENTA },
        { "cheryl",         VITANUM_PORTRAIT_CHERYL },
        { "riley",          VITANUM_PORTRAIT_RILEY },
        { "marley",         VITANUM_PORTRAIT_MARLEY },
        { "buck",           VITANUM_PORTRAIT_BUCK },
        { "mira",           VITANUM_PORTRAIT_MIRA },
        { "looker",         VITANUM_PORTRAIT_LOOKER },
    };
    static const struct { const char *name; int id; } kAllScopeSpeakers[] = {
        { "grunt",          VITANUM_PORTRAIT_CLASS_BASE + 73 },
        { "grunt 1",        VITANUM_PORTRAIT_CLASS_BASE + 73 },
        { "grunt 2",        VITANUM_PORTRAIT_CLASS_BASE + 89 },
        { "grunts",         VITANUM_PORTRAIT_CLASS_BASE + 73 },
        { "reporter",       VITANUM_PORTRAIT_CLASS_BASE + 84 },
        { "ace trainer",    VITANUM_PORTRAIT_CLASS_BASE + 24 },
        { "rich boy",       VITANUM_PORTRAIT_CLASS_BASE + 32 },
        { "patrick",        VITANUM_PORTRAIT_CLASS_BASE + 83 },
        { "krystya",        VITANUM_PORTRAIT_CLASS_BASE + 54 },
    };
    if (rivalLower && rivalLower[0] && strcmp(name, rivalLower) == 0) {
        return VITANUM_PORTRAIT_BARRY;
    }
    for (size_t i = 0; i < sizeof(kSpeakers) / sizeof(kSpeakers[0]); ++i) {
        if (strcmp(name, kSpeakers[i].name) == 0) {
            return kSpeakers[i].id;
        }
    }
    if (Vitanum_DialoguePortraitScope()) {
        for (size_t i = 0; i < sizeof(kAllScopeSpeakers) / sizeof(kAllScopeSpeakers[0]); ++i) {
            if (strcmp(name, kAllScopeSpeakers[i].name) == 0) {
                return kAllScopeSpeakers[i].id;
            }
        }
    }
    return VITANUM_PORTRAIT_NONE;
}

void Vitanum_DialoguePortrait_OnMessage(const u16 *chars, const u16 *rivalName, const u16 *playerName)
{
    if (Vitanum_DialoguePortraitMode() == 0 || !chars) return;

    char line[64];
    int len = PortraitDecodeCharsLower(chars, line, (int)sizeof(line));
    if (len <= 0) return;

    /* Check for "<Speaker>: ..." prefix within the first 22 chars of line 1 */
    const char *colon = strchr(line, ':');
    if (colon && (colon - line) >= 2 && (colon - line) <= 22) {
        char speaker[24];
        int n = (int)(colon - line);
        int s = 0;
        while (s < n && line[s] == ' ') ++s;
        while (n > s && line[n - 1] == ' ') --n;
        int slen = n - s;
        if (slen >= 2 && slen < (int)sizeof(speaker)) {
            int hasSpeakerChar = 0;
            for (int k = 0; k < slen; ++k) {
                char c = line[s + k];
                speaker[k] = c;
                if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '?') {
                    hasSpeakerChar = 1;
                }
            }
            speaker[slen] = '\0';
            if (hasSpeakerChar) {
                char rivalLower[24] = {0};
                if (rivalName) PortraitDecodeCharsLower(rivalName, rivalLower, (int)sizeof(rivalLower));
                int matched = PortraitLookupSpeakerName(speaker, rivalLower);
                sPortraitOwnerObj = NULL;
                sPortraitRoomOwner = 0;
                sPortraitCustomLocked = 0;
                if (matched != VITANUM_PORTRAIT_NONE && PortraitLoadForSpeaker(matched)) {
                    if (sPortraitSpeaker != matched) {
                        sPortraitAnimFrame = 0;
                    }
                    sPortraitSpeaker = matched;
                } else {
                    /* Named/unknown speaker without a portrait (e.g., Looker, Charon, Mom, Grunt 1/2, ???) */
                    sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
                    sPortraitAnimFrame = 0;
                }
                return;
            }
        }
    }

    /* Targeted match for Cyrus's unprefixed Lake Verity intro lines (unique in pl_msg.narc) */
    if (sPortraitOwnerObj == NULL
        && (strstr(line, "the flowing time") != NULL
            || strncmp(line, "allow me to pass", 16) == 0)) {
        sPortraitRoomOwner = 0;
        sPortraitCustomLocked = 0;
        if (PortraitLoadForSpeaker(VITANUM_PORTRAIT_CYRUS)) {
            if (sPortraitSpeaker != VITANUM_PORTRAIT_CYRUS) {
                sPortraitAnimFrame = 0;
            }
            sPortraitSpeaker = VITANUM_PORTRAIT_CYRUS;
        }
        return;
    }

    /* Clear lingering portrait on narration/system lines (healing, item pickup, etc.) */
    if (strstr(line, "fully healed") != NULL
        || strstr(line, "restored to full health") != NULL
        || strncmp(line, "you received", 12) == 0
        || strncmp(line, "you obtained", 12) == 0) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        sPortraitAnimFrame = 0;
        return;
    }
    if (sPortraitOwnerObj == NULL && playerName) {
        char playerLower[24] = {0};
        int plen = PortraitDecodeCharsLower(playerName, playerLower, (int)sizeof(playerLower));
        if (plen >= 2 && strncmp(line, playerLower, (size_t)plen) == 0 && line[plen] == ' ') {
            if (strstr(line + plen, "received") != NULL
                || strstr(line + plen, "obtained") != NULL
                || strstr(line + plen, "put ") != NULL
                || strstr(line + plen, "handed") != NULL) {
                sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
                sPortraitAnimFrame = 0;
            }
        }
    }
}

void Vitanum_DialoguePortrait_SetMessageOpen(int open)
{
    if (open) {
        if (!sPortraitMessageOpen) {
            sPortraitAnimFrame = 0;
        }
        sPortraitMessageOpen = 1;
    } else {
        sPortraitMessageOpen = 0;
        sPortraitAnimFrame = 0;
        if (sPortraitOwnerObj == NULL && !sPortraitRoomOwner && !sPortraitCustomLocked) {
            /* Cutscene / multi-speaker script: reset speaker on CloseMessage so an unprefixed
             * next box (another NPC, unnamed speaker, cry, or narrator) never shows the old portrait. */
            sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        }
    }
}

/* Called on the Vita display thread right before BG3 (dialogue box) draws in wide3D */
int Vitanum_GetActiveDialoguePortrait(
    const uint32_t **spriteRgbaOut,
    const uint32_t **shadowRgbaOut,
    int *sideOut,
    unsigned *revOut,
    float *alphaOut,
    float *slidePxOut,
    int *drawWOut,
    int *drawHOut,
    int *tuckPxOut,
    int *sideMarginOut)
{
    int mode = Vitanum_DialoguePortraitMode();
    if (mode == 0) return 0;
    if (!sPortraitMessageOpen || !sPortraitReady) return 0;
    int speaker = sPortraitSpeaker;
    if (speaker == VITANUM_PORTRAIT_NONE || speaker != sPortraitDecodedSpeaker) return 0;

    int frame = sPortraitAnimFrame;
    if (frame < 7) {
        frame++;
        sPortraitAnimFrame = frame;
    }
    float t = (float)frame / 7.0f;
    if (t > 1.0f) t = 1.0f;
    float inv = 1.0f - t;
    float ease = 1.0f - inv * inv; /* Smooth ease-out quadratic */

    if (spriteRgbaOut) *spriteRgbaOut = sPortraitRGBA;
    if (shadowRgbaOut) *shadowRgbaOut = sPortraitShadowRGBA;
    if (sideOut)       *sideOut       = mode; /* 1 = LEFT, 2 = RIGHT */
    if (revOut)        *revOut        = sPortraitRevision;
    if (alphaOut)      *alphaOut      = ease;
    if (slidePxOut)    *slidePxOut    = (1.0f - ease) * 18.0f;
    if (drawWOut)      *drawWOut      = sPortraitDrawW;
    if (drawHOut)      *drawHOut      = sPortraitDrawH;
    if (tuckPxOut)     *tuckPxOut     = sPortraitTuckPx;
    if (sideMarginOut) *sideMarginOut = sPortraitSideMarginPx;
    return 1;
}
