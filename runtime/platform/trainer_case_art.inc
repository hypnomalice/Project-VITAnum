#include "trainer_case_view.h"
#include "res/graphics/trainer_case/trainer_case.naix"

static uint32_t sTrainerTray[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sTrainerCover[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sTrainerOpenLid[VITANUM_CASE_DS_W*VITANUM_CASE_LID_H];
static uint32_t sTrainerButton[VITANUM_CASE_BUTTON_W*VITANUM_CASE_BUTTON_H];

static uint32_t sRecTrayBase[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sRecTray[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sRecCover[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sRecOpenLidBase[VITANUM_CASE_DS_W*VITANUM_CASE_LID_H];
static uint32_t sRecOpenLid[VITANUM_CASE_DS_W*VITANUM_CASE_LID_H];
static uint32_t sRecordersButton[VITANUM_CASE_BUTTON_W*VITANUM_CASE_BUTTON_H];
static unsigned sRecArtRev;
static bool sTrainerArtReady;

const VitanumTrainerCaseArt *Vitanum_TrainerCaseTextures(void)
{
    static const VitanumTrainerCaseArt art = {
        sTrainerTray, sTrainerCover, sTrainerOpenLid, sTrainerButton,
        sRecTray, sRecCover, sRecOpenLid, sRecordersButton
    };
    return &art;
}

static uint32_t TrainerLidTexel(const NNSG2dScreenData *screen, const u8 *tiles, const u16 *colors, int x, int y)
{
    const u8 *map = (const u8 *)screen->rawData;
    const int tile = map[(y/8)*32+x/8];
    const unsigned index = tiles[tile*64+(y&7)*8+(x&7)];
    return index ? rgba15(colors[index]) : 0;
}

static uint32_t TrainerTrayTexel(const NNSG2dScreenData *screen, const u8 *tiles, const u16 *colors, int x, int y)
{
    const u16 *map = (const u16 *)screen->rawData;
    return fieldTile(tiles, colors, map[(y/8)*32+x/8], x&7, y&7);
}

static uint32_t TrainerFrontShade(uint32_t pixel)
{
    if (!pixel) return 0;
    return abgr((pixel&255)*77/100, (pixel>>8&255)*77/100, (pixel>>16&255)*77/100);
}

/* Restyle Platinum's native badge case into a matte ivory-white textured secondary casing
 * with crisp jet-black accents while preserving Platinum's bevels, corners, and hinge geometry. */
static uint32_t RecorderCaseMatte(uint32_t pixel, int x, int y)
{
    if (!pixel) return 0;
    const unsigned r = pixel & 255u;
    const unsigned g = (pixel >> 8) & 255u;
    const unsigned b = (pixel >> 16) & 255u;
    const unsigned lum = (r * 30u + g * 59u + b * 11u) / 100u;

    /* Crisp jet-black / charcoal accents on outlines, grooves, and recessed trim */
    if (lum < 78u) {
        const unsigned v = 18u + (lum * 22u) / 78u;
        return abgr(v, v, v + 3u);
    }
    if (lum < 126u) {
        /* Sharp dark-charcoal bevel transition */
        const unsigned v = 42u + ((lum - 78u) * 38u) / 48u;
        return abgr(v, v, v + 3u);
    }

    /* Matte chalk/ivory-white textured shell with subtle woven micro-grain (+/- 5 luma) */
    const int grain = (((x * 3 + y * 5) ^ (x * 7 - y * 2)) & 3) * 3 - 5;
    int base = 202 + (int)((lum - 126u) * 40u) / 129;
    base += grain;
    if (base < 188) base = 188;
    if (base > 246) base = 246;
    const unsigned ur = (unsigned)base;
    const unsigned ug = (unsigned)(base - 1);
    const unsigned ub = (unsigned)(base > 4 ? base - 5 : base);
    return abgr(ur, ug, ub);
}

static void DrawCaseButtonLabel(uint32_t *buf, const charcode_t *label, unsigned count)
{
    const int width = measureCharsFont(FONT_SYSTEM, label, count, 1);
    int x = (VITANUM_CASE_BUTTON_W - width) / 2;
    if (x < 1) x = 1;
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    for (unsigned i = 0; i < count; ++i) {
        const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, label[i]);
        for (int y = 0; y < glyph->height; ++y) for (int col = 0; col < glyph->width; ++col) {
            const unsigned pixel = tiled(glyph->gfx, 2, col, y);
            if (pixel && y < 15 && x + col >= 0 && x + col < VITANUM_CASE_BUTTON_W) {
                buf[(15 - y) * VITANUM_CASE_BUTTON_W + x + col] =
                    pixel == 1 ? abgr(47, 44, 30) : abgr(237, 227, 163);
            }
        }
        x += glyph->width;
    }
}

/* Bottom-up pixel setter for sRecOpenLid (256x55) and sRecTray (256x168) */
static inline void PutLidPx(int x, int y, uint32_t col)
{
    if (x >= 0 && x < VITANUM_CASE_DS_W && y >= 0 && y < VITANUM_CASE_LID_H) {
        sRecOpenLid[(VITANUM_CASE_LID_H - 1 - y) * VITANUM_CASE_DS_W + x] = col;
    }
}

static inline void PutTrayPx(int x, int y, uint32_t col)
{
    if (x >= 0 && x < VITANUM_CASE_DS_W && y >= 0 && y < VITANUM_CASE_DS_H) {
        sRecTray[(VITANUM_CASE_DS_H - 1 - y) * VITANUM_CASE_DS_W + x] = col;
    }
}

static void FillTrayRect(int x0, int y0, int w, int h, uint32_t col)
{
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x)
            PutTrayPx(x, y, col);
}

static void FillLidRect(int x0, int y0, int w, int h, uint32_t col)
{
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x)
            PutLidPx(x, y, col);
}

/* Blit one of the 8 pre-baked 24x24 face-focused portraits (matching vanilla Sinnoh Gym Leader
 * framing — tight face close-up, rounded corners, soft pastel theme backdrop, zero cutoff!)
 * from common/recorders_case_icons.bin (RCIC v1). */
static void DrawRecorderLidPortrait(int slot, int unlocked)
{
    extern int Vitanum_CustomEnc_GetRecorderIcons(const u8 **outData, u32 *outSize);
    const int fx = 10 + slot * 30;
    const int fy = 19;
    const int fw = 26, fh = 26;

    const uint32_t cFrameOut = abgr(24, 24, 28);
    const uint32_t cFrameIn  = unlocked ? abgr(118, 118, 126) : abgr(64, 64, 70);

    /* Rounded-corner vanilla Platinum portrait socket border (26x26) */
    for (int dy = 0; dy < fh; ++dy) {
        for (int dx = 0; dx < fw; ++dx) {
            const int corner = ((dx == 0 || dx == fw - 1) && (dy == 0 || dy == fh - 1));
            if (corner) continue;
            if (dx == 0 || dx == fw - 1 || dy == 0 || dy == fh - 1) {
                PutLidPx(fx + dx, fy + dy, cFrameOut);
            } else {
                PutLidPx(fx + dx, fy + dy, cFrameIn);
            }
        }
    }

    const u8 *blob = NULL;
    u32 blobSize = 0;
    const u32 hdrSize = 28u;
    const u32 portBytes = 24u * 24u * 4u;
    if (slot >= 0 && slot < 8 && Vitanum_CustomEnc_GetRecorderIcons(&blob, &blobSize)
        && blobSize >= hdrSize + 16u * portBytes
        && blob[0] == 'R' && blob[1] == 'C' && blob[2] == 'I' && blob[3] == 'C') {
        const u32 idx = (u32)(unlocked ? slot : (8 + slot));
        const u8 *src = blob + hdrSize + idx * portBytes;
        for (int py = 0; py < 24; ++py) {
            for (int px = 0; px < 24; ++px) {
                const u8 *sp = src + (py * 24 + px) * 4;
                if (sp[3] >= 128u) {
                    PutLidPx(fx + 1 + px, fy + 1 + py, abgr(sp[0], sp[1], sp[2]));
                }
            }
        }
    }
}

/* Draw one of the 8 bespoke character-specific metallic badges inside a clean Platinum-style
 * octagonal engraved velvet socket (reading exact 28x28 pixel art from recorders_case_icons.bin). */
static void DrawRecorderTrayBadge(int slot, int unlocked)
{
    extern int Vitanum_CustomEnc_GetRecorderIcons(const u8 **outData, u32 *outSize);
    const int col = slot & 3;
    const int row = slot >> 2;
    const int cx = 42 + col * 57;
    const int cy = 54 + row * 54;

    /* Platinum-style clean engraved socket ring/halo directly on the matte black cushion */
    const uint32_t cEtch   = abgr(78, 78, 86);
    const uint32_t cRecess = abgr(24, 24, 28);
    for (int dy = -17; dy <= 17; ++dy) {
        for (int dx = -17; dx <= 17; ++dx) {
            const int adx = dx < 0 ? -dx : dx;
            const int ady = dy < 0 ? -dy : dy;
            const int oct = (adx <= 16 && ady <= 16 && (adx + ady) <= 24);
            const int inner = (adx <= 14 && ady <= 14 && (adx + ady) <= 21);
            if (oct && !inner) {
                PutTrayPx(cx + dx, cy + dy, cEtch);
            } else if (inner) {
                PutTrayPx(cx + dx, cy + dy, cRecess);
            }
        }
    }

    const u8 *blob = NULL;
    u32 blobSize = 0;
    const u32 hdrSize = 28u;
    const u32 portSection = 16u * 24u * 24u * 4u;
    const u32 badgeBytes  = 28u * 28u * 4u;
    if (slot >= 0 && slot < 8 && Vitanum_CustomEnc_GetRecorderIcons(&blob, &blobSize)
        && blobSize >= hdrSize + portSection + 16u * badgeBytes
        && blob[0] == 'R' && blob[1] == 'C' && blob[2] == 'I' && blob[3] == 'C') {
        const u32 idx = (u32)(unlocked ? slot : (8 + slot));
        const u8 *src = blob + hdrSize + portSection + idx * badgeBytes;
        for (int py = 0; py < 28; ++py) {
            for (int px = 0; px < 28; ++px) {
                const u8 *sp = src + (py * 28 + px) * 4;
                if (sp[3] >= 128u) {
                    PutTrayPx(cx - 14 + px, cy - 14 + py, abgr(sp[0], sp[1], sp[2]));
                }
            }
        }
    }
}

unsigned Vitanum_RefreshRecordersCaseArt(void)
{
    extern uint32_t Vitanum_CustomEnc_GetRecordersBossMask(unsigned *outRev);
    unsigned rev = 0;
    const uint32_t bossMask = Vitanum_CustomEnc_GetRecordersBossMask(&rev);
    if (rev == sRecArtRev && sRecArtRev != 0) return rev;
    sRecArtRev = rev ? rev : 1u;

    memcpy(sRecTray, sRecTrayBase, sizeof(sRecTray));
    memcpy(sRecOpenLid, sRecOpenLidBase, sizeof(sRecOpenLid));

    /* Crisp jet-black trim framing a matte charcoal velvet interior (exact Platinum tray bounds) */
    FillTrayRect(13, 13, 230, 134, abgr(18, 18, 22));
    FillTrayRect(15, 15, 226, 130, abgr(62, 62, 68));
    for (int py = 16; py < 144; ++py) {
        const int grad = ((py - 16) * 8) / 128;
        for (int px = 16; px < 240; ++px) {
            const int grain = (((px * 3 + py * 5) ^ (px + py * 2)) & 1) * 2;
            const unsigned v = (unsigned)(42 - grad + grain);
            PutTrayPx(px, py, abgr(v, v, v + 3u));
        }
    }
    /* Crisp black accent corner rivets & subtle Platinum-aligned header */
    FillTrayRect(18, 18, 2, 2, abgr(18, 18, 22));
    FillTrayRect(236, 18, 2, 2, abgr(18, 18, 22));
    FillTrayRect(18, 140, 2, 2, abgr(18, 18, 22));
    FillTrayRect(236, 140, 2, 2, abgr(18, 18, 22));
    {
        const char *subHdr = "RECORDER'S BADGES";
        String *ss = Mods_StringFromUtf8(subHdr, HEAP_ID_SYSTEM);
        if (ss) {
            static uint32_t subBuf[180 * 14];
            memset(subBuf, 0, sizeof(subBuf));
            drawCharsFontBuf(subBuf, 180, 14, FONT_SYSTEM, ss->data, ss->size,
                0, 0, 180, 1, abgr(198, 196, 190), abgr(18, 18, 22), 1);
            for (int py = 0; py < 12; ++py) {
                for (int px = 0; px < 180; ++px) {
                    const uint32_t p = subBuf[py * 180 + px];
                    if ((p >> 24) != 0u) PutTrayPx(24 + px, 18 + py, p);
                }
            }
            String_Free(ss);
        }
    }

    /* Crisp jet-black accent nameplate on the matte-white open lid (y=3..16, x=76..180) */
    FillLidRect(75, 3, 106, 14, abgr(18, 18, 22));
    FillLidRect(76, 4, 104, 12, abgr(42, 42, 48));
    FillLidRect(77, 5, 102, 10, abgr(24, 24, 28));
    {
        const char *hdr = "RECORDER'S CASE";
        String *s = Mods_StringFromUtf8(hdr, HEAP_ID_SYSTEM);
        if (s) {
            static uint32_t hdrBuf[104 * 14];
            memset(hdrBuf, 0, sizeof(hdrBuf));
            drawCharsFontBuf(hdrBuf, 104, 14, FONT_SYSTEM, s->data, s->size,
                6, 0, 100, 1, abgr(240, 238, 232), abgr(14, 14, 18), 1);
            for (int py = 0; py < 12; ++py) {
                for (int px = 0; px < 102; ++px) {
                    const uint32_t p = hdrBuf[py * 104 + px];
                    if ((p >> 24) != 0u) PutLidPx(77 + px, 4 + py, p);
                }
            }
            String_Free(s);
        }
    }

    for (int i = 0; i < 8; ++i) {
        const int unlocked = (bossMask & (1u << i)) ? 1 : 0;
        DrawRecorderLidPortrait(i, unlocked);
        DrawRecorderTrayBadge(i, unlocked);
    }
    return sRecArtRev;
}

void Vitanum_LoadTrainerCaseArt(NARC *narc, enum HeapID heap)
{
    if (sTrainerArtReady) return;
    NNSG2dScreenData *lidScreen, *trayScreen;
    NNSG2dCharacterData *lidTiles, *trayTiles;
    NNSG2dPaletteData *lidPalette, *trayPalette;
    void *lidMapFile = Graphics_GetScrnDataFromOpenNARC(narc, badge_case_lid_NSCR, FALSE, &lidScreen, heap);
    void *lidTileFile = Graphics_GetCharDataFromOpenNARC(narc, badge_case_lid_tiles_NCGR, FALSE, &lidTiles, heap);
    void *lidPalFile = Graphics_GetPlttDataFromOpenNARC(narc, badge_case_lid_tiles_NCLR, &lidPalette, heap);
    void *trayMapFile = Graphics_GetScrnDataFromOpenNARC(narc, badge_case_NSCR, FALSE, &trayScreen, heap);
    void *trayTileFile = Graphics_GetCharDataFromOpenNARC(narc, badge_case_tiles_NCGR, FALSE, &trayTiles, heap);
    void *trayPalFile = Graphics_GetPlttDataFromOpenNARC(narc, case_platinum_NCLR, &trayPalette, heap);
    const u8 *lidCharacters = lidTiles->pRawData, *trayCharacters = trayTiles->pRawData;
    const u16 *lidColors = lidPalette->pRawData, *trayColors = trayPalette->pRawData;
    for (int y = 0; y < VITANUM_CASE_DS_H; ++y) for (int x = 0; x < 256; ++x) {
        // Replace the original latch area with case plastic before shortening the front lip.
        const int sy = y < VITANUM_CASE_VISIBLE_TRAY ? y : y + 24;
        const int sx = (sy >= 154 && sy < 186 && x >= 112 && x < 144) ? x - 40 : x;
        const unsigned at = (VITANUM_CASE_DS_H-1-y)*256+x;
        const uint32_t body = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, sx, sy);
        const uint32_t trayPx = y >= 158 ? TrainerFrontShade(body) : body;
        const uint32_t covPx  = TrainerLidTexel(lidScreen, lidCharacters, lidColors, x, y*192/VITANUM_CASE_DS_H);
        sTrainerTray[at] = trayPx;
        sTrainerCover[at] = covPx;
        sRecTrayBase[at] = RecorderCaseMatte(trayPx, x, y);
        sRecCover[at]    = RecorderCaseMatte(covPx, x, y);
    }
    for (int y = 0; y < VITANUM_CASE_LID_H; ++y) for (int x = 0; x < 256; ++x) {
        uint32_t value = TrainerLidTexel(lidScreen, lidCharacters, lidColors, x, y < 12 ? 152-y : 77);
        if (y >= 47) value = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, 1+x*254/256, y-46);
        else if (y >= 3 && y < 17 && x >= 79 && x < 176)
            value = TrainerLidTexel(lidScreen, lidCharacters, lidColors, x-71, y+5);
        else if (y >= 19 && y < 45 && x >= 10 && x < 246 && (x-10)%30 < 26) {
            const int leader = (x-10)/30;
            const int sx = 24+(leader%4)*56+((x-10)%30)*40/26;
            const int sy = 32+(leader/4)*56+(y-19)*40/26;
            value = TrainerLidTexel(lidScreen, lidCharacters, lidColors, sx, sy);
        }
        const unsigned at = (VITANUM_CASE_LID_H-1-y)*256+x;
        sTrainerOpenLid[at] = value;
        sRecOpenLidBase[at] = RecorderCaseMatte(value, x, y);
    }
    const uint32_t backing = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, 108, 170);
    memset(sTrainerButton, 0, sizeof(sTrainerButton));
    memset(sRecordersButton, 0, sizeof(sRecordersButton));
    for (int y = 0; y < 38; ++y) for (int x = 0; x < 38; ++x) {
        const uint32_t value = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, 112+x*32/38, 154+y*32/38);
        if (value != backing) {
            const unsigned at = (VITANUM_CASE_BUTTON_H-1-y)*VITANUM_CASE_BUTTON_W+x+4;
            sTrainerButton[at] = value;
            sRecordersButton[at] = RecorderCaseMatte(value, x, y);
        }
    }
    {
        const charcode_t bLabel[] = {CHAR_B, CHAR_a, CHAR_d, CHAR_g, CHAR_e, CHAR_s};
        DrawCaseButtonLabel(sTrainerButton, bLabel, sizeof(bLabel) / sizeof(bLabel[0]));
        const charcode_t rLabel[] = {CHAR_J, CHAR_o, CHAR_u, CHAR_r, CHAR_n, CHAR_a, CHAR_l};
        DrawCaseButtonLabel(sRecordersButton, rLabel, sizeof(rLabel) / sizeof(rLabel[0]));
    }
    Heap_Free(trayPalFile);
    Heap_Free(trayTileFile);
    Heap_Free(trayMapFile);
    Heap_Free(lidPalFile);
    Heap_Free(lidTileFile);
    Heap_Free(lidMapFile);
    sRecArtRev = 0;
    sTrainerArtReady = true;
}
