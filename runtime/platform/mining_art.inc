/* Native BG0 stone and BG3 dialogue, sampled without the wall shake offset. */
#include "view.h"

static uint32_t sMiningStone[VITANUM_MINING_DS_TOOLS_W * 192];
static uint32_t sMiningText[256 * VITANUM_MINING_DS_TEXT_H];
static uint32_t sMiningTools[VITANUM_MINING_DS_TOOLS_W * 192];
static unsigned sMiningToolsRevision;
static unsigned sMiningStoneRevision, sMiningTextRevision;
static int sMiningTextVisible;

/* The native composed BG0 in mining uses seven output levels per RGB555
 * channel step. Match the visible wall border's capture, including its trim. */
static uint32_t MiningStoneColor(uint32_t pixel)
{
    return abgr((((pixel & 255) * 31 + 127) / 255) * 7,
        ((((pixel >> 8) & 255) * 31 + 127) / 255) * 7,
        ((((pixel >> 16) & 255) * 31 + 127) / 255) * 7);
}

void Vitanum_MiningRefreshTools(void *background)
{
    int changed = 0;
    for (int y = 0; y < 192; ++y) {
        uint32_t *row = sMiningTools + (191 - y) * VITANUM_MINING_DS_TOOLS_W;
        for (int x = 0; x < VITANUM_MINING_DS_TOOLS_W; ++x) {
            const uint32_t pixel = fieldBg(background, BG_LAYER_MAIN_1,
                VITANUM_MINING_DS_WALL_W + x, y);
            const uint32_t color = pixel ? MiningStoneColor(pixel) : 0;
            changed |= row[x] != color;
            row[x] = color;
        }
    }
    if (changed) ++sMiningToolsRevision;
}

const uint32_t *Vitanum_MiningToolsPixels(unsigned *revision)
{
    *revision = sMiningToolsRevision;
    return sMiningTools;
}

void Vitanum_MiningPrepareArt(void *background)
{
    const u16 *pal = (const u16 *)(uintptr_t)HW_BG_PLTT;
    for (int y = 0; y < 192; ++y) {
        uint32_t *row = sMiningStone + (191 - y) * VITANUM_MINING_DS_TOOLS_W;
        for (int x = 0; x < VITANUM_MINING_DS_TOOLS_W; ++x) {
            const uint32_t pixel = fieldBg(background, BG_LAYER_MAIN_0,
                VITANUM_MINING_DS_WALL_W + x, y);
            row[x] = MiningStoneColor(pixel ? pixel : rgba15(pal[0]));
        }
    }
    ++sMiningStoneRevision;
    sMiningTextVisible = 0;
    Vitanum_MiningRefreshTools(background);
}

void Vitanum_MiningRefreshText(void *background, int visible)
{
    sMiningTextVisible = visible && background;
    if (!sMiningTextVisible) return;

    BgConfig *bg = background;
    const u16 *map = Bg_GetTilemapBuffer(bg, BG_LAYER_MAIN_3);
    const u8 *tiles = Bg_GetCharPtr(BG_LAYER_MAIN_3);
    if (!map || !tiles) {
        sMiningTextVisible = 0;
        return;
    }
    const u16 *pal = (const u16 *)(uintptr_t)HW_BG_PLTT;
    int changed = 0;
    for (int y = 192 - VITANUM_MINING_DS_TEXT_H; y < 192; ++y) {
        uint32_t *row = sMiningText + (191 - y) * 256;
        const u16 *mapRow = map + (y / 8) * 32;
        for (int x = 0; x < 256; ++x) {
            uint32_t pixel = fieldTile(tiles, pal, mapRow[x / 8], x & 7, y & 7);
            changed |= row[x] != pixel;
            row[x] = pixel;
        }
    }
    if (changed) ++sMiningTextRevision;
}

const uint32_t *Vitanum_MiningStonePixels(unsigned *revision)
{
    *revision = sMiningStoneRevision;
    return sMiningStone;
}

const uint32_t *Vitanum_MiningTextPixels(unsigned *revision)
{
    *revision = sMiningTextRevision;
    return sMiningTextVisible ? sMiningText : NULL;
}
