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

#include "narc.h"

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
    /* Official 64x128 Intro Portraits (4) */
    VITANUM_PORTRAIT_ROWAN,
    VITANUM_PORTRAIT_BARRY,
    VITANUM_PORTRAIT_LUCAS,
    VITANUM_PORTRAIT_DAWN,
    /* Custom VITAnum Bosses (5) */
    VITANUM_PORTRAIT_ZERO,
    VITANUM_PORTRAIT_KAINE,
    VITANUM_PORTRAIT_ZINNIA,
    VITANUM_PORTRAIT_VICTORIA,
    VITANUM_PORTRAIT_SERRA,
    VITANUM_PORTRAIT_COUNT
};

enum PortraitSourceKind {
    PSRC_VS_NARC = 0,        /* field_encounteffect.narc 96x64 VS mugshot (64x64 + 32x64) */
    PSRC_VS_NARC_DARACH = 1, /* field_encounteffect.narc 96x64 Darach+Caitlin 8-OAM NCER */
    PSRC_TRFGRA_SCAN = 2,    /* trfgra.narc member 4 (160x80 scan, left 80x80) */
    PSRC_TRFGRA_FRAME = 3,   /* trfgra.narc member 0 specific frame */
    PSRC_INTRO_64X128 = 4,   /* demo/intro/intro.narc 64x128 portrait cropped to 64x80 */
};

typedef struct OfficialPortraitEntry {
    int gfxId;
    int portraitId;
    int kind;
    int arg0; /* PSRC_VS_NARC: nclr | PSRC_TRFGRA_*: trainerClass | PSRC_INTRO: ncgr */
    int arg1; /* PSRC_VS_NARC: ncgr | PSRC_TRFGRA_FRAME: frameIdx | PSRC_INTRO: nclr */
    int arg2; /* PSRC_INTRO: cropTopY */
} OfficialPortraitEntry;

static const OfficialPortraitEntry sOfficialPortraits[] = {
    /* 18 Official Platinum VS Mugshots (field_encounteffect.narc) — if a trainer has a VS sprite, use it! */
    { OBJ_EVENT_GFX_ROARK,        VITANUM_PORTRAIT_ROARK,        PSRC_VS_NARC,        55,  56, 0 },
    { OBJ_EVENT_GFX_GARDENIA,     VITANUM_PORTRAIT_GARDENIA,     PSRC_VS_NARC,        59,  60, 0 },
    { OBJ_EVENT_GFX_CRASHER_WAKE, VITANUM_PORTRAIT_CRASHER_WAKE, PSRC_VS_NARC,        63,  64, 0 },
    { OBJ_EVENT_GFX_MAYLENE,      VITANUM_PORTRAIT_MAYLENE,      PSRC_VS_NARC,        67,  68, 0 },
    { OBJ_EVENT_GFX_FANTINA,      VITANUM_PORTRAIT_FANTINA,      PSRC_VS_NARC,        71,  72, 0 },
    { OBJ_EVENT_GFX_CANDICE,      VITANUM_PORTRAIT_CANDICE,      PSRC_VS_NARC,        75,  76, 0 },
    { OBJ_EVENT_GFX_BYRON,        VITANUM_PORTRAIT_BYRON,        PSRC_VS_NARC,        79,  80, 0 },
    { OBJ_EVENT_GFX_VOLKNER,      VITANUM_PORTRAIT_VOLKNER,      PSRC_VS_NARC,        83,  84, 0 },
    { OBJ_EVENT_GFX_AARON,        VITANUM_PORTRAIT_AARON,        PSRC_VS_NARC,        87,  88, 0 },
    { OBJ_EVENT_GFX_BERTHA,       VITANUM_PORTRAIT_BERTHA,       PSRC_VS_NARC,        91,  92, 0 },
    { OBJ_EVENT_GFX_FLINT,        VITANUM_PORTRAIT_FLINT,        PSRC_VS_NARC,        95,  96, 0 },
    { OBJ_EVENT_GFX_LUCIAN,       VITANUM_PORTRAIT_LUCIAN,       PSRC_VS_NARC,        99, 100, 0 },
    { OBJ_EVENT_GFX_CYNTHIA,      VITANUM_PORTRAIT_CYNTHIA,      PSRC_VS_NARC,       103, 104, 0 },
    { OBJ_EVENT_GFX_DARACH,       VITANUM_PORTRAIT_DARACH,       PSRC_VS_NARC_DARACH,109, 110, 0 },
    { OBJ_EVENT_GFX_THORTON,      VITANUM_PORTRAIT_THORTON,      PSRC_VS_NARC,       113, 114, 0 },
    { OBJ_EVENT_GFX_DAHLIA,       VITANUM_PORTRAIT_DAHLIA,       PSRC_VS_NARC,       117, 118, 0 },
    { OBJ_EVENT_GFX_ARGENTA,      VITANUM_PORTRAIT_ARGENTA,      PSRC_VS_NARC,       121, 122, 0 },
    { OBJ_EVENT_GFX_PALMER,       VITANUM_PORTRAIT_PALMER,       PSRC_VS_NARC,       125, 126, 0 },

    /* 9 Major Story & Partner Trainers -> clean 80x80 trainer sprites */
    { OBJ_EVENT_GFX_CYRUS,        VITANUM_PORTRAIT_CYRUS,        PSRC_TRFGRA_SCAN,   86,   0, 0 },
    { OBJ_EVENT_GFX_MARS,         VITANUM_PORTRAIT_MARS,         PSRC_TRFGRA_SCAN,   72,   0, 0 },
    { OBJ_EVENT_GFX_JUPITER,      VITANUM_PORTRAIT_JUPITER,      PSRC_TRFGRA_SCAN,   87,   0, 0 },
    { OBJ_EVENT_GFX_SATURN,       VITANUM_PORTRAIT_SATURN,       PSRC_TRFGRA_SCAN,   88,   0, 0 },
    { OBJ_EVENT_GFX_CHERYL,       VITANUM_PORTRAIT_CHERYL,       PSRC_TRFGRA_SCAN,   90,   0, 0 },
    { OBJ_EVENT_GFX_RILEY,        VITANUM_PORTRAIT_RILEY,        PSRC_TRFGRA_SCAN,   91,   0, 0 },
    { OBJ_EVENT_GFX_MARLEY,       VITANUM_PORTRAIT_MARLEY,       PSRC_TRFGRA_SCAN,   92,   0, 0 },
    { OBJ_EVENT_GFX_BUCK,         VITANUM_PORTRAIT_BUCK,         PSRC_TRFGRA_SCAN,   93,   0, 0 },
    { OBJ_EVENT_GFX_MIRA,         VITANUM_PORTRAIT_MIRA,         PSRC_TRFGRA_SCAN,   94,   0, 0 },

    /* 4 High-Res 64x128 Intro Portraits (Rowan, Barry, Lucas, Dawn) */
    { OBJ_EVENT_GFX_PROF_ROWAN,   VITANUM_PORTRAIT_ROWAN,        PSRC_INTRO_64X128,  19,  20,  4 },
    { OBJ_EVENT_GFX_BARRY,        VITANUM_PORTRAIT_BARRY,        PSRC_INTRO_64X128,  21,  22, 16 },
    { OBJ_EVENT_GFX_PLAYER_M,     VITANUM_PORTRAIT_LUCAS,        PSRC_INTRO_64X128,   9,  13,  0 },
    { OBJ_EVENT_GFX_PLAYER_F,     VITANUM_PORTRAIT_DAWN,         PSRC_INTRO_64X128,  14,  18,  0 },
};

/* Mode: 0 = OFF, 1 = LEFT, 2 = RIGHT (default RIGHT when custom content is ON) */
static int sPortraitModeInit = 0;
static int sPortraitMode = 2;

static volatile int sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
static volatile int sPortraitDecodedSpeaker = VITANUM_PORTRAIT_NONE;
static volatile int sPortraitMessageOpen = 0;
static volatile int sPortraitReady = 0;
static volatile unsigned sPortraitRevision = 0;
static volatile int sPortraitAnimFrame = 0;

/* Display geometry for the currently decoded portrait (sleeker ~22% smaller scale) */
static int sPortraitDrawW = 226;
static int sPortraitDrawH = 188;
static int sPortraitTuckPx = 8;
static int sPortraitSideMarginPx = 6;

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

    /* Sleeker 2.35x scale: 226x150 visible bust (142px above dialogue box) */
    sPortraitDrawW = 226;
    sPortraitDrawH = 188;
    sPortraitTuckPx = 8;
    sPortraitSideMarginPx = 6;
    PortraitBuildShadowFromSprite();
    return 1;
}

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

    sPortraitDrawW = 226;
    sPortraitDrawH = 188;
    sPortraitTuckPx = 8;
    sPortraitSideMarginPx = 6;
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
    /* 2.25x scale: 80x80 sprite -> 180x180, legs tucked 22px behind box (~145-156px visible!) */
    sPortraitDrawW = 216;
    sPortraitDrawH = 180;
    sPortraitTuckPx = 22;
    sPortraitSideMarginPx = -10; /* Compensates for 8px side pad (18px @ 2.25x) */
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

    uint32_t pal[16];
    PortraitDecodePal16(nclrBuf, pal);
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
            const u8 *tile = frameBuf + ti * 32;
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
    sPortraitDrawW = 216;
    sPortraitDrawH = 180;
    sPortraitTuckPx = 22;
    sPortraitSideMarginPx = -10;
    PortraitBuildShadowFromSprite();
    return 1;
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

static int PortraitLoadForSpeaker(int portraitId)
{
    if (portraitId <= VITANUM_PORTRAIT_NONE || portraitId >= VITANUM_PORTRAIT_COUNT) return 0;
    if (sPortraitDecodedSpeaker == portraitId && sPortraitReady) return 1;

    sPortraitReady = 0;
    __sync_synchronize();

    int ok = 0;
    if (portraitId >= VITANUM_PORTRAIT_ZERO) {
        int palBlob = -1, tileBlob = -1;
        switch (portraitId) {
        case VITANUM_PORTRAIT_ZERO:     palBlob = BLOB_ZERO_MUG_PAL;     tileBlob = BLOB_ZERO_MUG_TILES;     break;
        case VITANUM_PORTRAIT_KAINE:    palBlob = BLOB_KAINE_MUG_PAL;    tileBlob = BLOB_KAINE_MUG_TILES;    break;
        case VITANUM_PORTRAIT_ZINNIA:   palBlob = BLOB_ZINNIA_MUG_PAL;   tileBlob = BLOB_ZINNIA_MUG_TILES;   break;
        case VITANUM_PORTRAIT_VICTORIA: palBlob = BLOB_VICTORIA_MUG_PAL; tileBlob = BLOB_VICTORIA_MUG_TILES; break;
        case VITANUM_PORTRAIT_SERRA:    palBlob = BLOB_SERRA_MUG_PAL;    tileBlob = BLOB_SERRA_MUG_TILES;    break;
        default: break;
        }
        const u8 *palData = NULL, *tileData = NULL;
        u32 palSize = 0, tileSize = 0;
        if (palBlob >= 0 && tileBlob >= 0
            && LoadCustomBlob(palBlob, &palData, &palSize)
            && LoadCustomBlob(tileBlob, &tileData, &tileSize)) {
            ok = PortraitDecodeVsMugshot96x64(palData, palSize, tileData, tileSize);
        }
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
    sPortraitMessageOpen = 0;
    sPortraitAnimFrame = 0;
}

void Vitanum_DialoguePortrait_SetCustom(int portraitId)
{
    if (!Vitanum_CustomContentEnabled() || Vitanum_DialoguePortraitMode() == 0) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        return;
    }
    if (portraitId <= VITANUM_PORTRAIT_NONE || portraitId >= VITANUM_PORTRAIT_COUNT) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        return;
    }
    if (PortraitLoadForSpeaker(portraitId)) {
        if (sPortraitSpeaker != portraitId) {
            sPortraitAnimFrame = 0;
        }
        sPortraitSpeaker = portraitId;
    }
}

void Vitanum_DialoguePortrait_SetByGfxId(int gfxId, int mapId)
{
    if (Vitanum_DialoguePortraitMode() == 0) {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
        return;
    }
    int matched = VITANUM_PORTRAIT_NONE;
    if (gfxId >= 0) {
        /* Guard against custom boss NPCs that reuse Cynthia's overworld GFX slot */
        if (gfxId == OBJ_EVENT_GFX_CYNTHIA
            && (sZeroOverworldActive || sKaineOverworldActive || sRebornFrontierActive
                || sAccordCutsceneActive || sActiveEmeraldRealm != EMERALD_REALM_NONE)) {
            sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
            return;
        }
        for (size_t i = 0; i < sizeof(sOfficialPortraits) / sizeof(sOfficialPortraits[0]); ++i) {
            if (sOfficialPortraits[i].gfxId == gfxId) {
                matched = sOfficialPortraits[i].portraitId;
                break;
            }
        }
    } else {
        /* Walk-in room triggers (object == NULL) inside single-boss League rooms */
        switch (mapId) {
        case MAP_HEADER_POKEMON_LEAGUE_AARON_ROOM:    matched = VITANUM_PORTRAIT_AARON;   break;
        case MAP_HEADER_POKEMON_LEAGUE_BERTHA_ROOM:   matched = VITANUM_PORTRAIT_BERTHA;  break;
        case MAP_HEADER_POKEMON_LEAGUE_FLINT_ROOM:    matched = VITANUM_PORTRAIT_FLINT;   break;
        case MAP_HEADER_POKEMON_LEAGUE_LUCIAN_ROOM:   matched = VITANUM_PORTRAIT_LUCIAN;  break;
        case MAP_HEADER_POKEMON_LEAGUE_CHAMPION_ROOM: matched = VITANUM_PORTRAIT_CYNTHIA; break;
        default: break;
        }
    }

    if (matched != VITANUM_PORTRAIT_NONE && PortraitLoadForSpeaker(matched)) {
        if (sPortraitSpeaker != matched) {
            sPortraitAnimFrame = 0;
        }
        sPortraitSpeaker = matched;
    } else {
        sPortraitSpeaker = VITANUM_PORTRAIT_NONE;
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
