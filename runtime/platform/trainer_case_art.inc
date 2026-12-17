#include "trainer_case_view.h"
#include "res/graphics/trainer_case/trainer_case.naix"

static uint32_t sTrainerTray[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sTrainerCover[VITANUM_CASE_DS_W*VITANUM_CASE_DS_H];
static uint32_t sTrainerOpenLid[VITANUM_CASE_DS_W*VITANUM_CASE_LID_H];
static uint32_t sTrainerButton[VITANUM_CASE_BUTTON_W*VITANUM_CASE_BUTTON_H];
static bool sTrainerArtReady;

const VitanumTrainerCaseArt *Vitanum_TrainerCaseTextures(void)
{
    static const VitanumTrainerCaseArt art = {sTrainerTray, sTrainerCover, sTrainerOpenLid, sTrainerButton};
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

static void TrainerCaseLabel(void)
{
    const charcode_t label[] = {CHAR_B, CHAR_a, CHAR_d, CHAR_g, CHAR_e, CHAR_s};
    const unsigned count = sizeof(label)/sizeof(label[0]);
    const int width = measureCharsFont(FONT_SYSTEM, label, count, 1);
    int x = (VITANUM_CASE_BUTTON_W-width)/2;
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    for (unsigned i = 0; i < count; ++i) {
        const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, label[i]);
        for (int y = 0; y < glyph->height; ++y) for (int col = 0; col < glyph->width; ++col) {
            const unsigned pixel = tiled(glyph->gfx, 2, col, y);
            if (pixel && y < 15)
                sTrainerButton[(15-y)*VITANUM_CASE_BUTTON_W+x+col] =
                    pixel == 1 ? abgr(47, 44, 30) : abgr(237, 227, 163);
        }
        x += glyph->width;
    }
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
        sTrainerTray[at] = y >= 158 ? TrainerFrontShade(body) : body;
        sTrainerCover[at] = TrainerLidTexel(lidScreen, lidCharacters, lidColors, x, y*192/VITANUM_CASE_DS_H);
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
        sTrainerOpenLid[(VITANUM_CASE_LID_H-1-y)*256+x] = value;
    }
    const uint32_t backing = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, 108, 170);
    for (int y = 0; y < 38; ++y) for (int x = 0; x < 38; ++x) {
        const uint32_t value = TrainerTrayTexel(trayScreen, trayCharacters, trayColors, 112+x*32/38, 154+y*32/38);
        if (value != backing) sTrainerButton[(VITANUM_CASE_BUTTON_H-1-y)*VITANUM_CASE_BUTTON_W+x+4] = value;
    }
    TrainerCaseLabel();
    Heap_Free(trayPalFile);
    Heap_Free(trayTileFile);
    Heap_Free(trayMapFile);
    Heap_Free(lidPalFile);
    Heap_Free(lidTileFile);
    Heap_Free(lidMapFile);
    sTrainerArtReady = true;
}
