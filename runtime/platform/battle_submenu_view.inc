/* Fullscreen 480x272 (exact 2x GPU upscale to 960x544) Widescreen Battle Party & Battle Bag Renderers.
 * 100% Platinum ROM NARC assets + bounded RAM caches (original 30 Hz timing) + authentic Platinum animations & FONT_SUBSCREEN. */
#include "applications/pokemon_summary_screen/main.h"
#include "battle/battle_context.h"
#include "battle/battle_lib.h"
#include "battle_sub_menus/battle_party.h"
#include "battle_sub_menus/battle_bag.h"
#include "battle_sub_menus/battle_bag_utils.h"
#include "constants/pokemon.h"
#include "item.h"
#include "pokemon_icon.h"
#include "type_icon.h"
#include <stdlib.h>
#include "ui_pulse_cache.h"
#include <string.h>

typedef struct {
    u8 *data;
    u32 size;
} SubBlob;

static SubBlob sPartyTiles, sPartyPal, sPartyMap;
static SubBlob sBagTiles, sBagPal, sBagMap;
static SubBlob sCursorTiles, sCursorPal;
static SubBlob sStatusTiles, sStatusPal;
static SubBlob sPokePal;
static SubBlob sPokeIcon[6];
static u32 sPokeIconIdx[6] = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
static SubBlob sTypePal;
static SubBlob sTypeChars[18];
static SubBlob sBagTabIconChars[4];
static SubBlob sBagTabIconPals[4];
static SubBlob sBagSlotIconChars[6];
static SubBlob sBagSlotIconPals[6];
static u16 sBagSlotItemId[6] = { 0, 0, 0, 0, 0, 0 };
static const u16 kBagTabIconItems[4] = {
    ITEM_POTION,
    ITEM_POKE_BALL,
    ITEM_FULL_HEAL,
    ITEM_X_ATTACK
};

static void subCacheCopy(SubBlob *dst, const void *src, u32 sz) {
    if (!src || sz == 0) return;
    if (dst->size != sz) {
        free(dst->data);
        dst->data = (u8 *)malloc(sz);
        dst->size = dst->data ? sz : 0;
    }
    if (dst->data) memcpy(dst->data, src, sz);
}

static void subEnsureCursorCache(int heapID) {
    if (sCursorTiles.data && sCursorPal.data) return;
    NNSG2dCharacterData *cData = NULL;
    NNSG2dPaletteData *pData = NULL;
    void *ca = Graphics_GetCharData(NARC_INDEX_BATTLE__GRAPHIC__PL_BATT_OBJ, 250, TRUE, &cData, heapID);
    void *pa = Graphics_GetPlttData(NARC_INDEX_BATTLE__GRAPHIC__PL_BATT_OBJ, 80, &pData, heapID);
    if (cData) subCacheCopy(&sCursorTiles, cData->pRawData, cData->szByte);
    if (pData) subCacheCopy(&sCursorPal, pData->pRawData, pData->szByte);
    if (ca) Heap_Free(ca);
    if (pa) Heap_Free(pa);
}

static void subBlitTiledBg(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *tilemap, const u16 *palBuf, uint32_t fallbackCol);
static void subBlitTiledPatternBand(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *tilemap, int srcRowStart, const u16 *palBuf, uint32_t fallbackCol);

static uint32_t *sPartyBgCache = NULL;
static uint32_t *sBagBgCache = NULL;
static u16 sBagNameCacheId[6] = { 0, 0, 0, 0, 0, 0 };
static charcode_t sBagNameCacheChars[6][40];
static int sBagNameCacheLen[6] = { 0, 0, 0, 0, 0, 0 };
static u16 sBagDescCacheId = 0;
static charcode_t sBagDescCacheChars[160];
static int sBagDescCacheLen = 0;

static void subBlitPartyBgFast(uint32_t *buf, const u8 *tiles, u32 tileBytes, const u16 *scrMap, const u16 *palBuf) {
    if (!sPartyBgCache) {
        sPartyBgCache = (uint32_t *)malloc((size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H * 4u);
        if (sPartyBgCache) subBlitTiledBg(sPartyBgCache, tiles, tileBytes, scrMap, palBuf, abgr(0x78, 0x58, 0xB8));
    }
    if (sPartyBgCache) memcpy(buf, sPartyBgCache, (size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H * 4u);
    else subBlitTiledBg(buf, tiles, tileBytes, scrMap, palBuf, abgr(0x78, 0x58, 0xB8));
}

static void subBlitBagBgFast(uint32_t *buf, const u8 *tiles, u32 tileBytes, const u16 *pocketScr, const u16 *palBuf) {
    if (!sBagBgCache) {
        sBagBgCache = (uint32_t *)malloc((size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H * 4u);
        if (sBagBgCache) subBlitTiledPatternBand(sBagBgCache, tiles, tileBytes, pocketScr, 0, palBuf, abgr(0x68, 0x60, 0x70));
    }
    if (sBagBgCache) memcpy(buf, sBagBgCache, (size_t)VITANUM_SUBMENU_W * VITANUM_SUBMENU_H * 4u);
    else subBlitTiledPatternBand(buf, tiles, tileBytes, pocketScr, 0, palBuf, abgr(0x68, 0x60, 0x70));
}

static void subGetItemNameCached(int slot, u16 itemId, int heapID, const charcode_t **outChars, int *outLen) {
    if (slot < 0 || slot >= 6 || itemId == ITEM_NONE) { *outChars = NULL; *outLen = 0; return; }
    if (sBagNameCacheId[slot] != itemId) {
        String *s = String_Init(40, heapID);
        sBagNameCacheLen[slot] = 0;
        if (s) {
            Item_LoadName(s, itemId, heapID);
            int n = String_Length(s);
            if (n > 39) n = 39;
            memcpy(sBagNameCacheChars[slot], String_GetData(s), (size_t)n * sizeof(charcode_t));
            sBagNameCacheLen[slot] = n;
            String_Free(s);
        }
        sBagNameCacheId[slot] = itemId;
    }
    *outChars = sBagNameCacheChars[slot];
    *outLen = sBagNameCacheLen[slot];
}

static void subGetItemDescCached(u16 itemId, int heapID, const charcode_t **outChars, int *outLen) {
    if (itemId == ITEM_NONE) { *outChars = NULL; *outLen = 0; return; }
    if (sBagDescCacheId != itemId) {
        String *s = perfMessage(TEXT_BANK_ITEM_DESCRIPTIONS,itemId,heapID);
        sBagDescCacheLen = 0;
        if (s) {
            int n = String_Length(s);
            if (n > 159) n = 159;
            memcpy(sBagDescCacheChars, String_GetData(s), (size_t)n * sizeof(charcode_t));
            sBagDescCacheLen = n;
            String_Free(s);
        }
        sBagDescCacheId = itemId;
    }
    *outChars = sBagDescCacheChars;
    *outLen = sBagDescCacheLen;
}

static void subEnsurePartyCache(int heapID) {
    if (!sPartyTiles.data) {
        NNSG2dCharacterData *cd = NULL;
        void *a = Graphics_GetCharData(NARC_INDEX_BATTLE__GRAPHIC__PL_B_PLIST_GRA, 22, FALSE, &cd, heapID);
        if (cd) subCacheCopy(&sPartyTiles, cd->pRawData, cd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sPartyPal.data) {
        NNSG2dPaletteData *pd = NULL;
        void *a = Graphics_GetPlttData(NARC_INDEX_BATTLE__GRAPHIC__PL_B_PLIST_GRA, 23, &pd, heapID);
        if (pd) subCacheCopy(&sPartyPal, pd->pRawData, pd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sPartyMap.data) {
        NNSG2dScreenData *sd = NULL;
        void *a = Graphics_GetScrnData(NARC_INDEX_BATTLE__GRAPHIC__PL_B_PLIST_GRA, 0, FALSE, &sd, heapID);
        if (sd) subCacheCopy(&sPartyMap, sd->rawData, sd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sStatusTiles.data) {
        NNSG2dCharacterData *cd = NULL;
        NNSG2dPaletteData *pd = NULL;
        void *ca = Graphics_GetCharData(NARC_INDEX_GRAPHIC__PL_PST_GRA, PokemonSummaryScreen_StatusIconChar(), FALSE, &cd, heapID);
        void *pa = Graphics_GetPlttData(NARC_INDEX_GRAPHIC__PL_PST_GRA, PokemonSummaryScreen_StatusIconPltt(), &pd, heapID);
        if (cd) subCacheCopy(&sStatusTiles, cd->pRawData, cd->szByte);
        if (pd) subCacheCopy(&sStatusPal, pd->pRawData, pd->szByte);
        if (ca) Heap_Free(ca);
        if (pa) Heap_Free(pa);
    }
    if (!sPokePal.data) {
        NNSG2dPaletteData *pd = NULL;
        void *a = Graphics_GetPlttData(NARC_INDEX_POKETOOL__ICONGRA__PL_POKE_ICON, PokeIconPalettesFileIndex(), &pd, heapID);
        if (pd) subCacheCopy(&sPokePal, pd->pRawData, pd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sTypePal.data) {
        NNSG2dPaletteData *pd = NULL;
        void *a = Graphics_GetPlttData(TypeIcon_GetNARC(), TypeIcon_GetPlttSrc(), &pd, heapID);
        if (pd) subCacheCopy(&sTypePal, pd->pRawData, pd->szByte);
        if (a) Heap_Free(a);
    }
    subEnsureCursorCache(heapID);
}

static void subEnsureBagCache(int heapID) {
    if (!sBagTiles.data) {
        NNSG2dCharacterData *cd = NULL;
        void *a = Graphics_GetCharData(NARC_INDEX_BATTLE__GRAPHIC__B_BAG_GRA, 2, FALSE, &cd, heapID);
        if (cd) subCacheCopy(&sBagTiles, cd->pRawData, cd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sBagPal.data) {
        NNSG2dPaletteData *pd = NULL;
        void *a = Graphics_GetPlttData(NARC_INDEX_BATTLE__GRAPHIC__B_BAG_GRA, 3, &pd, heapID);
        if (pd) subCacheCopy(&sBagPal, pd->pRawData, pd->szByte);
        if (a) Heap_Free(a);
    }
    if (!sBagMap.data) {
        NNSG2dScreenData *sd = NULL;
        void *a = Graphics_GetScrnData(NARC_INDEX_BATTLE__GRAPHIC__B_BAG_GRA, 0, FALSE, &sd, heapID);
        if (sd) subCacheCopy(&sBagMap, sd->rawData, sd->szByte);
        if (a) Heap_Free(a);
    }
    for (int t = 0; t < 4; ++t) {
        if (!sBagTabIconChars[t].data) {
            NNSG2dCharacterData *cd = NULL;
            NNSG2dPaletteData *pd = NULL;
            void *ca = Graphics_GetCharData(NARC_INDEX_ITEMTOOL__ITEMDATA__ITEM_ICON,
                Item_FileID(kBagTabIconItems[t], ITEM_FILE_TYPE_ICON), FALSE, &cd, heapID);
            void *pa = Graphics_GetPlttData(NARC_INDEX_ITEMTOOL__ITEMDATA__ITEM_ICON,
                Item_FileID(kBagTabIconItems[t], ITEM_FILE_TYPE_PALETTE), &pd, heapID);
            if (cd) subCacheCopy(&sBagTabIconChars[t], cd->pRawData, cd->szByte);
            if (pd) subCacheCopy(&sBagTabIconPals[t], pd->pRawData, pd->szByte);
            if (ca) Heap_Free(ca);
            if (pa) Heap_Free(pa);
        }
    }
    subEnsureCursorCache(heapID);
}

static void subFillRect(uint32_t *buf, int x, int y, int w, int h, uint32_t col) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > VITANUM_SUBMENU_W) w = VITANUM_SUBMENU_W - x;
    if (y + h > VITANUM_SUBMENU_H) h = VITANUM_SUBMENU_H - y;
    if (w <= 0 || h <= 0) return;
    for (int r = 0; r < h; ++r) {
        uint32_t *dst = buf + (y + r) * VITANUM_SUBMENU_W + x;
        for (int c = 0; c < w; ++c) dst[c] = col;
    }
}

static inline int subSampleTilePixel(const u8 *tiles, u32 tileBytes, u16 entry,
    int pxInTile, int pyInTile, const u16 *palBuf, int forcePal, int dim, uint32_t *outCol)
{
    int tileIdx = entry & 0x03FF;
    int hflip = (entry >> 10) & 1;
    int vflip = (entry >> 11) & 1;
    int palSlot = (forcePal >= 0) ? forcePal : ((entry >> 12) & 0xF);
    int lx = hflip ? (7 - pxInTile) : pxInTile;
    int ly = vflip ? (7 - pyInTile) : pyInTile;
    u32 off = (u32)tileIdx * 32u + (u32)ly * 4u + (u32)(lx >> 1);
    if (off >= tileBytes) return 0;
    u8 b = tiles[off];
    u8 ci = (lx & 1) ? (b >> 4) : (b & 0xF);
    if (ci == 0) return 0;
    u16 c15 = palBuf[palSlot * 16 + ci];
    int r = (c15 & 31) << 3;
    int g = ((c15 >> 5) & 31) << 3;
    int bl = ((c15 >> 10) & 31) << 3;
    if (dim) { r = (r * 65) / 100; g = (g * 65) / 100; bl = (bl * 65) / 100; }
    *outCol = abgr(r, g, bl);
    return 1;
}

static void subBlitTilemapBlock(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *tilemap, int mapW, int mapH, const u16 *palBuf,
    int dx, int dy, int dw, int dh, int forcePal, int dim)
{
    if (!tiles || !tilemap || !palBuf || mapW <= 0 || mapH <= 0 || dw <= 0 || dh <= 0) return;
    int srcW = mapW * 8, srcH = mapH * 8;
    for (int y = 0; y < dh; ++y) {
        int py = dy + y;
        if (py < 0 || py >= VITANUM_SUBMENU_H) continue;
        int sy = (y * srcH) / dh;
        int ty = sy >> 3, pyInTile = sy & 7;
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int x = 0; x < dw; ++x) {
            int px = dx + x;
            if (px < 0 || px >= VITANUM_SUBMENU_W) continue;
            int sx = (x * srcW) / dw;
            int tx = sx >> 3, pxInTile = sx & 7;
            uint32_t col;
            if (subSampleTilePixel(tiles, tileBytes, tilemap[ty * mapW + tx], pxInTile, pyInTile, palBuf, forcePal, dim, &col))
                dstRow[px] = col;
        }
    }
}

static void subBlit9SliceTilemap(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *tilemap, int mapW, int mapH, const u16 *palBuf,
    int dx, int dy, int dw, int dh, int bL, int bR, int bT, int bB, int forcePal, int dim)
{
    if (!tiles || !tilemap || !palBuf || mapW <= 0 || mapH <= 0 || dw <= 0 || dh <= 0) return;
    int leftPx = bL * 8, rightPx = bR * 8, topPx = bT * 8, botPx = bB * 8;
    int midCols = mapW - bL - bR; if (midCols < 1) midCols = 1;
    int midRows = mapH - bT - bB; if (midRows < 1) midRows = 1;
    for (int y = 0; y < dh; ++y) {
        int py = dy + y;
        if (py < 0 || py >= VITANUM_SUBMENU_H) continue;
        int sy;
        if (y < topPx) sy = y;
        else if (y >= dh - botPx) sy = (mapH * 8) - (dh - y);
        else sy = bT * 8 + ((y - topPx) % (midRows * 8));
        int ty = sy >> 3, pyInTile = sy & 7;
        if (ty < 0) ty = 0;
        if (ty >= mapH) ty = mapH - 1;
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int x = 0; x < dw; ++x) {
            int px = dx + x;
            if (px < 0 || px >= VITANUM_SUBMENU_W) continue;
            int sx;
            if (x < leftPx) sx = x;
            else if (x >= dw - rightPx) sx = (mapW * 8) - (dw - x);
            else sx = bL * 8 + ((x - leftPx) % (midCols * 8));
            int tx = sx >> 3, pxInTile = sx & 7;
            if (tx < 0) tx = 0;
            if (tx >= mapW) tx = mapW - 1;
            uint32_t col;
            if (subSampleTilePixel(tiles, tileBytes, tilemap[ty * mapW + tx], pxInTile, pyInTile, palBuf, forcePal, dim, &col))
                dstRow[px] = col;
        }
    }
}

static void subBlitLinear4bpp(uint32_t *buf, const u8 *raw, u32 rawBytes, const u16 *pal,
    int palSlot, u32 startTile, int tw, int th, int dx, int dy, int hflip, int vflip)
{
    if (!raw || !pal || tw <= 0 || th <= 0) return;
    int srcW = tw * 8, srcH = th * 8;
    for (int sy = 0; sy < srcH; ++sy) {
        int py = dy + sy;
        if (py < 0 || py >= VITANUM_SUBMENU_H) continue;
        int ly = vflip ? (srcH - 1 - sy) : sy;
        int ty = ly >> 3, pyInTile = ly & 7;
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int sx = 0; sx < srcW; ++sx) {
            int px = dx + sx;
            if (px < 0 || px >= VITANUM_SUBMENU_W) continue;
            int lx = hflip ? (srcW - 1 - sx) : sx;
            int tx = lx >> 3, pxInTile = lx & 7;
            u32 tIdx = startTile + (u32)(ty * tw + tx);
            u32 off = tIdx * 32u + (u32)pyInTile * 4u + (u32)(pxInTile >> 1);
            if (off >= rawBytes) continue;
            u8 b = raw[off];
            u8 ci = (pxInTile & 1) ? (b >> 4) : (b & 0xF);
            if (ci == 0) continue;
            u16 c15 = pal[palSlot * 16 + ci];
            dstRow[px] = abgr((c15 & 31) << 3, ((c15 >> 5) & 31) << 3, ((c15 >> 10) & 31) << 3);
        }
    }
}

static void subBlitTiledBg(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *screenMap, const u16 *palBuf, uint32_t fallbackCol)
{
    subFillRect(buf, 0, 0, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, fallbackCol);
    if (!tiles || !screenMap || !palBuf) return;
    for (int py = 0; py < VITANUM_SUBMENU_H; ++py) {
        int sy = (py * 192) / VITANUM_SUBMENU_H;
        int ty = sy >> 3, pyInTile = sy & 7;
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int px = 0; px < VITANUM_SUBMENU_W; ++px) {
            int sx = ((px * 256) / 360) & 255;
            int tx = sx >> 3, pxInTile = sx & 7;
            uint32_t col;
            if (subSampleTilePixel(tiles, tileBytes, screenMap[ty * 32 + tx], pxInTile, pyInTile, palBuf, -1, 0, &col))
                dstRow[px] = col;
        }
    }
}

static void subBlitTiledPatternBand(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *screenMap, int srcRow, const u16 *palBuf, uint32_t fallbackCol)
{
    subFillRect(buf, 0, 0, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, fallbackCol);
    if (!tiles || !screenMap || !palBuf) return;
    for (int py = 0; py < VITANUM_SUBMENU_H; ++py) {
        int sy = py & 7;
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int px = 0; px < VITANUM_SUBMENU_W; ++px) {
            int sx = px & 255;
            int tx = sx >> 3, pxInTile = sx & 7;
            uint32_t col;
            if (subSampleTilePixel(tiles, tileBytes, screenMap[srcRow * 32 + tx], pxInTile, sy, palBuf, -1, 0, &col))
                dstRow[px] = col;
        }
    }
}

/* Official Platinum animated breathing 4-corner cursor (matches CursorRenderer SysTask_AnimateCursorSprites) */
static void subDrawOfficialCursor(uint32_t *buf, int x, int y, int w, int h, int pulsePx) {
    if (!sCursorTiles.data || !sCursorPal.data) return;
    const u8 *raw = sCursorTiles.data;
    const u16 *pal = (const u16 *)sCursorPal.data;
    int cs = 16;
    int pad = 3 + pulsePx;
    subBlitLinear4bpp(buf, raw, sCursorTiles.size, pal, 0, 0, 2, 2, x - pad, y - pad, 0, 0);
    subBlitLinear4bpp(buf, raw, sCursorTiles.size, pal, 0, 0, 2, 2, x + w - cs + pad, y - pad, 1, 0);
    subBlitLinear4bpp(buf, raw, sCursorTiles.size, pal, 0, 0, 2, 2, x - pad, y + h - cs + pad, 0, 1);
    subBlitLinear4bpp(buf, raw, sCursorTiles.size, pal, 0, 0, 2, 2, x + w - cs + pad, y + h - cs + pad, 1, 1);
}

static void subDrawPokeIconCached(uint32_t *buf, int slot, Pokemon *mon, int dx, int dy, int frame, int heapID) {
    if (!mon || slot < 0 || slot >= 6 || !sPokePal.data) return;
    u32 charIdx = Pokemon_IconSpriteIndex(mon);
    u8 palSlot = Pokemon_IconPaletteIndex(mon);
    if (sPokeIconIdx[slot] != charIdx || !sPokeIcon[slot].data) {
        NNSG2dCharacterData *cData = NULL;
        void *ca = Graphics_GetCharData(NARC_INDEX_POKETOOL__ICONGRA__PL_POKE_ICON, charIdx, FALSE, &cData, heapID);
        if (cData) {
            subCacheCopy(&sPokeIcon[slot], cData->pRawData, cData->szByte);
            sPokeIconIdx[slot] = charIdx;
        }
        if (ca) Heap_Free(ca);
    }
    if (sPokeIcon[slot].data) {
        u32 frameTileOff = (frame & 1) ? 16u : 0u;
        subBlitLinear4bpp(buf, sPokeIcon[slot].data, sPokeIcon[slot].size,
            (const u16 *)sPokePal.data, palSlot, frameTileOff, 4, 4, dx, dy, 0, 0);
    }
}

static void subDrawItemIconCached(uint32_t *buf, int slot, u16 itemId, int dx, int dy, int heapID) {
    if (itemId == ITEM_NONE || slot < 0 || slot >= 6) return;
    if (sBagSlotItemId[slot] != itemId || !sBagSlotIconChars[slot].data) {
        NNSG2dCharacterData *cData = NULL;
        NNSG2dPaletteData *pData = NULL;
        void *ca = Graphics_GetCharData(NARC_INDEX_ITEMTOOL__ITEMDATA__ITEM_ICON,
            Item_FileID(itemId, ITEM_FILE_TYPE_ICON), FALSE, &cData, heapID);
        void *pa = Graphics_GetPlttData(NARC_INDEX_ITEMTOOL__ITEMDATA__ITEM_ICON,
            Item_FileID(itemId, ITEM_FILE_TYPE_PALETTE), &pData, heapID);
        if (cData && pData) {
            subCacheCopy(&sBagSlotIconChars[slot], cData->pRawData, cData->szByte);
            subCacheCopy(&sBagSlotIconPals[slot], pData->pRawData, pData->szByte);
            sBagSlotItemId[slot] = itemId;
        }
        if (ca) Heap_Free(ca);
        if (pa) Heap_Free(pa);
    }
    if (sBagSlotIconChars[slot].data && sBagSlotIconPals[slot].data) {
        subBlitLinear4bpp(buf, sBagSlotIconChars[slot].data, sBagSlotIconChars[slot].size,
            (const u16 *)sBagSlotIconPals[slot].data, 0, 0, 4, 4, dx, dy, 0, 0);
    }
}

static void subDrawStatusIconCached(uint32_t *buf, int summaryStatus, int dx, int dy) {
    if (summaryStatus < 0 || summaryStatus >= SUMMARY_CONDITION_NONE || !sStatusTiles.data || !sStatusPal.data
        || sStatusTiles.size < (u32)(summaryStatus + 1) * 96u || sStatusPal.size < 32u) return;
    subBlitLinear4bpp(buf, sStatusTiles.data, sStatusTiles.size,
        (const u16 *)sStatusPal.data, 0, (u32)summaryStatus * 3u, 3, 1, dx, dy, 0, 0);
}

static void subDrawTypeIconCached(uint32_t *buf, u8 type, int dx, int dy, int heapID) {
    if (type >= 18 || !sTypePal.data) return;
    if (!sTypeChars[type].data) {
        NNSG2dCharacterData *cData = NULL;
        void *ca = Graphics_GetCharData(TypeIcon_GetNARC(), TypeIcon_GetChar((enum PokemonType)type), TRUE, &cData, heapID);
        if (cData) subCacheCopy(&sTypeChars[type], cData->pRawData, cData->szByte);
        if (ca) Heap_Free(ca);
    }
    if (sTypeChars[type].data) {
        u8 palSlot = TypeIcon_GetPltt((enum PokemonType)type);
        subBlitLinear4bpp(buf, sTypeChars[type].data, sTypeChars[type].size,
            (const u16 *)sTypePal.data, palSlot, 0, 4, 2, dx, dy, 0, 0);
    }
}

static void subDrawTextAscii(uint32_t *buf, enum Font font, const char *txt,
    int x, int y, int maxX, int scale, uint32_t col, uint32_t shadow, int heapID)
{
    String *s = Mods_StringFromUtf8(txt, heapID);
    if (!s) return;
    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, font,
        String_GetData(s), String_Length(s), x, y, maxX, scale, col, shadow, 1);
    String_Free(s);
}

static void subDrawTextCenteredAscii(uint32_t *buf, enum Font font, const char *txt,
    int cx, int y, int maxW, int scale, uint32_t col, uint32_t shadow, int heapID)
{
    String *s = Mods_StringFromUtf8(txt, heapID);
    if (!s) return;
    int w = measureCharsFont(font, String_GetData(s), String_Length(s), scale);
    int x = cx - w / 2;
    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, font,
        String_GetData(s), String_Length(s), x, y, cx + maxW / 2, scale, col, shadow, 1);
    String_Free(s);
}

/* Exact 1:1 native pixel-art Party Card slicer (128x48 -> dw x dh):
 * - Smooth vertical pill tangent at sy=24 on the curved left edge (x < 24)
 * - Exact 1:1 native 80px right block (tx=6..15, sx=48..127) with un-stretched HP bar! */
static void subBlitPartyCard1x1(uint32_t *buf, const u8 *tiles, u32 tileBytes,
    const u16 *tilemap, const u16 *palBuf, int dx, int dy, int dw, int dh, int forcePal)
{
    if (!tiles || !tilemap || !palBuf || dw < 112 || dh < 48) return;
    for (int y = 0; y < dh; ++y) {
        int py = dy + y;
        if (py < 0 || py >= VITANUM_SUBMENU_H) continue;
        int syEdge = (y < 24) ? y : (y >= dh - 24) ? (48 - (dh - y)) : 24;
        int syBody = (y < 16) ? y
                   : (y < 22) ? 14
                   : (y < 38) ? (16 + (y - 22))
                   : (y < dh - 16) ? 34
                   : (32 + (y - (dh - 16)));
        uint32_t *dstRow = buf + py * VITANUM_SUBMENU_W;
        for (int x = 0; x < dw; ++x) {
            int px = dx + x;
            if (px < 0 || px >= VITANUM_SUBMENU_W) continue;
            int sx, sy;
            if (x < 24) { sx = x; sy = syEdge; }
            else if (x < dw - 80) { sx = 32 + ((x - 24) & 7); sy = syBody; }
            else { sx = 48 + (x - (dw - 80)); sy = syBody; }
            int tx = sx >> 3, pxInTile = sx & 7;
            int ty = sy >> 3, pyInTile = sy & 7;
            uint32_t col;
            if (subSampleTilePixel(tiles, tileBytes, tilemap[ty * 16 + tx], pxInTile, pyInTile, palBuf, forcePal, 0, &col))
                dstRow[px] = col;
        }
    }
}

/* ============================================================================
 * 1. WIDESCREEN BATTLE PARTY (480x272 -> exact 2x pixel-perfect Platinum!)
 * ============================================================================ */
static uint32_t sPartyLastSig = 0;
static int sPartyAnimTick = 0;
static int sPartySlideTimer = 0;

int Vitanum_BattlePartyHitTest(int sx, int sy) {
    int x = sx >> 1, y = sy >> 1;
    if (x >= 426 && x < 476 && y >= 220 && y < 270) return 99; /* Back button */
    int col = (x >= 8 && x < 238) ? 0 : (x >= 242 && x < 472) ? 1 : -1;
    if (col < 0) return -1;
    int yOff = col ? 8 : 0;
    int row = (y >= 4 + yOff && y < 70 + yOff) ? 0
            : (y >= 72 + yOff && y < 138 + yOff) ? 1
            : (y >= 140 + yOff && y < 206 + yOff) ? 2 : -1;
    if (row < 0) return -1;
    return row * 2 + col;
}

int Vitanum_BattlePartySubHitTest(int screen, int sx, int sy) {
    int x = sx >> 1, y = sy >> 1;
    if (screen == BATTLE_PARTY_SCREEN_SELECT_POKEMON) {
        if (x >= 20 && x < 460 && y >= 14 && y < 210) return BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_SHIFT;
        if (y >= 220 && y < 268) {
            if (x >= 18 && x < 210) return BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_SUMMARY;
            if (x >= 220 && x < 412) return BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_CHECK_MOVES;
            if (x >= 422 && x < 472) return BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_CANCEL;
        }
    } else if (screen == BATTLE_PARTY_SCREEN_POKEMON_SUMMARY) {
        if (y >= 220 && y < 268) {
            if (x >= 12 && x < 60) return BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_PREV_POKEMON;
            if (x >= 62 && x < 110) return BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_NEXT_POKEMON;
            if (x >= 136 && x < 344) return BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_CHECK_MOVES;
            if (x >= 422 && x < 472) return BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_CANCEL;
        }
    } else if (screen == BATTLE_PARTY_SCREEN_POKEMON_MOVES) {
        int col = (x >= 12 && x < 236) ? 0 : (x >= 244 && x < 468) ? 1 : -1;
        int row = (y >= 48 && y < 122) ? 0 : (y >= 130 && y < 204) ? 1 : -1;
        if (col >= 0 && row >= 0) return row * 2 + col;
        if (y >= 220 && y < 268) {
            if (x >= 12 && x < 60) return BATTLE_POKEMON_MOVES_SCREEN_BUTTON_PREV_POKEMON;
            if (x >= 62 && x < 110) return BATTLE_POKEMON_MOVES_SCREEN_BUTTON_NEXT_POKEMON;
            if (x >= 136 && x < 344) return BATTLE_POKEMON_MOVES_SCREEN_BUTTON_SUMMARY;
            if (x >= 422 && x < 472) return BATTLE_POKEMON_MOVES_SCREEN_BUTTON_CANCEL;
        }
    } else if (screen == BATTLE_PARTY_SCREEN_MOVE_SUMMARY) {
        if (y >= 220 && y < 268) {
            for (int m = 0; m < 4; ++m) {
                int mx = 16 + m * 96;
                if (x >= mx && x < mx + 88) return m;
            }
            if (x >= 422 && x < 472) return BATTLE_MOVE_SUMMARY_SCREEN_BUTTON_CANCEL;
        }
    }
    return -1;
}

static void subDrawPartyHeaderBar(uint32_t *buf, BattlePartyPokemon *pm, int selSlot, int animTick, int heapID) {
    /* Official Platinum green header bar (480x38) matching original Summary/Moves top strip */
    subFillRect(buf, 0, 0, VITANUM_SUBMENU_W, 35, abgr(0x30, 0x88, 0x48));
    subFillRect(buf, 0, 0, VITANUM_SUBMENU_W, 4, abgr(0x48, 0xA8, 0x58));
    subFillRect(buf, 0, 35, VITANUM_SUBMENU_W, 3, abgr(0x20, 0x58, 0x30));

    int ph = (pm->curHP == 0) ? 0 : ((animTick / 12) & 1);
    subDrawPokeIconCached(buf, selSlot, pm->mon, 10, 2 - ph, ph, heapID);

    const uint32_t white = abgr(0xF8, 0xF8, 0xF8);
    const uint32_t hdrShadow = abgr(0x18, 0x48, 0x24);
    String *nick = String_Init(24, heapID);
    if (nick) {
        Pokemon_GetValue(pm->mon, MON_DATA_NICKNAME_STRING, nick);
        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
            String_GetData(nick), String_Length(nick), 50, 12, 210, 1, white, hdrShadow, 1);
        String_Free(nick);
    }
    if (pm->gender == GENDER_MALE || pm->gender == GENDER_FEMALE) {
        charcode_t gCh = (pm->gender == GENDER_MALE) ? CHAR_MALE : CHAR_FEMALE;
        uint32_t gCol = (pm->gender == GENDER_MALE) ? abgr(0x68, 0xD0, 0xF8) : abgr(0xF8, 0x80, 0x90);
        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
            &gCh, 1, 190, 12, 214, 1, gCol, hdrShadow, 1);
    }
    subDrawTypeIconCached(buf, pm->type_1, 220, 11, heapID);
    if (pm->type_2 != pm->type_1) {
        subDrawTypeIconCached(buf, pm->type_2, 256, 11, heapID);
    }
    if (!pm->isEgg)
        subDrawStatusIconCached(buf, pm->curHP ? pm->summaryStatus : SUMMARY_CONDITION_FAINTED, 314, 15);
    char lvBuf[16];
    snprintf(lvBuf, sizeof(lvBuf), "Lv.%u", (unsigned)pm->level);
    subDrawTextAscii(buf, FONT_SYSTEM, lvBuf, 412, 12, 472, 1, white, hdrShadow, heapID);
}

static void subDrawStatRow(uint32_t *buf, const char *label, const char *val, int x, int y, int w, int heapID) {
    subFillRect(buf, x, y, 78, 20, abgr(0x18, 0x70, 0x88));
    subFillRect(buf, x + 78, y, w - 78, 20, abgr(0xC8, 0xE4, 0xE0));
    subFillRect(buf, x, y + 20, w, 1, abgr(0x18, 0x58, 0x6C));
    subDrawTextAscii(buf, FONT_SYSTEM, label, x + 6, y + 3, x + 76, 1, abgr(0xF8, 0xF8, 0xF8), abgr(0x10, 0x38, 0x48), heapID);
    String *vs = Mods_StringFromUtf8(val, heapID);
    if (vs) {
        int vw = measureCharsFont(FONT_SYSTEM, String_GetData(vs), String_Length(vs), 1);
        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
            String_GetData(vs), String_Length(vs), x + w - 8 - vw, y + 3, x + w - 2, 1,
            abgr(0x38, 0x38, 0x38), abgr(0xA8, 0xC4, 0xC0), 1);
        String_Free(vs);
    }
}

void Vitanum_UpdateBattlePartyWidescreen(BattleParty *bp) {
    VitanumBattleSubmenu *sub = Vitanum_BattleSubmenu();
    if (!bp || !bp->context) { Vitanum_BattleSubmenuClear(); return; }

    int isExiting = (bp->currentState == 25 || bp->currentState == 26
                  || (bp->currentState == 22 && bp->queuedState == 25));
    if (isExiting && sub->active == VITANUM_SUBMENU_PARTY) return;

    int scr = bp->currentScreen;
    if (Vitanum_AutoTestEnabled()) {
        int target = -1;
        const int species = Vitanum_AutoTestTargetSpecies();
        for (int i = 0; i < MAX_PARTY_SIZE; ++i) {
            if (bp->partyPokemon[i].species == species && bp->partyPokemon[i].curHP) {
                target = i;
                break;
            }
        }
        Vitanum_AutoTestParty(scr, target);
    }
    int supportedScreen = (scr == BATTLE_PARTY_SCREEN_POKEMON_PARTY
        || scr == BATTLE_PARTY_SCREEN_SELECT_POKEMON
        || scr == BATTLE_PARTY_SCREEN_POKEMON_SUMMARY
        || scr == BATTLE_PARTY_SCREEN_POKEMON_MOVES
        || scr == BATTLE_PARTY_SCREEN_MOVE_SUMMARY);
    int show = supportedScreen && bp->currentState != 11 && bp->currentState != 12 && bp->currentState != 13;
    if (!show) {
        if (sub->active == VITANUM_SUBMENU_PARTY) sub->active = VITANUM_SUBMENU_NONE;
        return;
    }
    uint32_t *buf = Vitanum_BattleSubmenuPixels();
    if (!buf) return;

    if (sub->active != VITANUM_SUBMENU_PARTY) {
        sPartySlideTimer = 7;
        sPartyAnimTick = 0;
        sPartyLastSig = 0;
    }
    if (sPartySlideTimer > 0) --sPartySlideTimer;

    ++sPartyAnimTick;
    static const int kPulse[4] = { 0, 1, 2, 1 };
    int cursorPulse = kPulse[(sPartyAnimTick / 10) & 3];
    int focus = (bp->cursor && bp->cursor->isVisible) ? (int)bp->cursor->currentPositionIndex : (int)bp->context->selectedPartyIndex;
    int selSlot = (int)bp->context->selectedPartyIndex;
    if (selSlot < 0 || selSlot >= MAX_PARTY_SIZE) selSlot = 0;

    uint32_t sig = (uint32_t)(scr * 997 + selSlot * 53 + bp->context->selectedMoveSlot * 19
        + focus * 17 + cursorPulse * 5 + sPartySlideTimer * 41 + bp->currentState * 31
        + ((sPartyAnimTick / 12) & 1) * 131);
    for (int i = 0; i < MAX_PARTY_SIZE; ++i) {
        BattlePartyPokemon *pm = &bp->partyPokemon[i];
        int period = (pm->curHP == 0) ? 9999 : (pm->curHP * 2 > pm->maxHP) ? 10 : (pm->curHP * 5 > pm->maxHP) ? 18 : 28;
        int ph = (pm->curHP == 0) ? 0 : ((sPartyAnimTick / period) & 1);
        sig = sig * 33u ^ (uint32_t)pm->species
            ^ ((uint32_t)pm->curHP << 10)
            ^ ((uint32_t)pm->summaryStatus << 20)
            ^ ((uint32_t)ph << (24 + i));
    }
    if (sub->active == VITANUM_SUBMENU_PARTY && sig == sPartyLastSig) return;
    sPartyLastSig = sig;

    int heapID = bp->context->heapID;
    subEnsurePartyCache(heapID);

    const u8 *tiles = sPartyTiles.data;
    u32 tileBytes = sPartyTiles.size;
    const u16 *palBuf = (const u16 *)sPartyPal.data;
    const u16 *scrMap = (const u16 *)sPartyMap.data;

    subBlitPartyBgFast(buf, tiles, tileBytes, scrMap, palBuf);

    const uint32_t white = abgr(0xF8, 0xF8, 0xF8);
    const uint32_t btnShadow = abgr(0x18, 0x38, 0x60);
    const uint32_t greenShadow = abgr(0x18, 0x48, 0x24);

    if (scr != BATTLE_PARTY_SCREEN_POKEMON_PARTY) {
        BattlePartyPokemon *pm = &bp->partyPokemon[selSlot];
        if (!pm->mon || pm->species == 0) {
            sub->active = VITANUM_SUBMENU_PARTY;
            ++sub->revision;
            return;
        }
        int subFocus = (bp->cursor && bp->cursor->isVisible) ? (int)bp->cursor->currentPositionIndex : 0;

        if (scr == BATTLE_PARTY_SCREEN_SELECT_POKEMON) {
            /* Big official Platinum green SHIFT card (440x196) */
            subBlit9SliceTilemap(buf, tiles, tileBytes, bp->shiftPokemonButtonData[0],
                SHIFT_POKEMON_BUTTON_WIDTH_TILES, SHIFT_POKEMON_BUTTON_HEIGHT_TILES,
                palBuf, 20, 14, 440, 196, 2, 2, 2, 2, -1, 0);
            if (subFocus == BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_SHIFT) {
                subDrawOfficialCursor(buf, 20, 14, 440, 196, cursorPulse);
            }
            String *nick = String_Init(24, heapID);
            if (nick) {
                Pokemon_GetValue(pm->mon, MON_DATA_NICKNAME_STRING, nick);
                int nw = measureCharsFont(FONT_SYSTEM, String_GetData(nick), String_Length(nick), 1);
                drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                    String_GetData(nick), String_Length(nick), 240 - nw / 2, 54, 420, 1, white, greenShadow, 1);
                if (pm->gender == GENDER_MALE || pm->gender == GENDER_FEMALE) {
                    charcode_t gCh = (pm->gender == GENDER_MALE) ? CHAR_MALE : CHAR_FEMALE;
                    uint32_t gCol = (pm->gender == GENDER_MALE) ? abgr(0x68, 0xD0, 0xF8) : abgr(0xF8, 0x80, 0x90);
                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                        &gCh, 1, 240 + nw / 2 + 6, 54, 450, 1, gCol, greenShadow, 1);
                }
                String_Free(nick);
            }
            int ph = (pm->curHP == 0) ? 0 : ((sPartyAnimTick / 12) & 1);
            subDrawPokeIconCached(buf, selSlot, pm->mon, 224, 92 - ph * 2, ph, heapID);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "SHIFT", 240, 146, 200, 1, white, greenShadow, heapID);

            /* Bottom bar: SUMMARY + CHECK MOVES + Back */
            subBlit9SliceTilemap(buf, tiles, tileBytes, bp->summaryCheckMovesButtonData[0],
                SUMMARY_CHECK_MOVES_BUTTON_WIDTH_TILES, SUMMARY_CHECK_MOVES_BUTTON_HEIGHT_TILES,
                palBuf, 20, 222, 190, 44, 2, 2, 1, 1, -1, 0);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "SUMMARY", 115, 236, 176, 1, white, btnShadow, heapID);
            if (subFocus == BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_SUMMARY)
                subDrawOfficialCursor(buf, 20, 222, 190, 44, cursorPulse);

            subBlit9SliceTilemap(buf, tiles, tileBytes, bp->summaryCheckMovesButtonData[0],
                SUMMARY_CHECK_MOVES_BUTTON_WIDTH_TILES, SUMMARY_CHECK_MOVES_BUTTON_HEIGHT_TILES,
                palBuf, 222, 222, 190, 44, 2, 2, 1, 1, -1, 0);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "CHECK MOVES", 317, 236, 176, 1, white, btnShadow, heapID);
            if (subFocus == BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_CHECK_MOVES)
                subDrawOfficialCursor(buf, 222, 222, 190, 44, cursorPulse);

            subBlitTilemapBlock(buf, tiles, tileBytes, bp->cancelButtonData[0],
                5, 5, palBuf, 424, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_SELECT_POKEMON_SCREEN_BUTTON_CANCEL)
                subDrawOfficialCursor(buf, 424, 222, 44, 44, cursorPulse);
        } else if (scr == BATTLE_PARTY_SCREEN_POKEMON_SUMMARY) {
            subDrawPartyHeaderBar(buf, pm, selSlot, sPartyAnimTick, heapID);
            /* Official Platinum teal summary body */
            subFillRect(buf, 0, 38, VITANUM_SUBMENU_W, 180, abgr(0x28, 0x98, 0xB8));
            subFillRect(buf, 0, 218, VITANUM_SUBMENU_W, 2, abgr(0x18, 0x58, 0x70));

            /* Left column: NEXT LV + EXP bar, Ability + Desc, Held Item */
            u32 toNext = (pm->nextLevelExp > pm->exp) ? (pm->nextLevelExp - pm->exp) : 0;
            char expBuf[20];
            snprintf(expBuf, sizeof(expBuf), "%u", (unsigned)toNext);
            subDrawStatRow(buf, "NEXT LV", expBuf, 14, 46, 228, heapID);
            /* EXP progress bar */
            subFillRect(buf, 14, 70, 228, 10, abgr(0x18, 0x48, 0x58));
            subFillRect(buf, 16, 72, 224, 6, abgr(0x48, 0x58, 0x60));
            u32 span = (pm->nextLevelExp > pm->currentLevelBaseExp) ? (pm->nextLevelExp - pm->currentLevelBaseExp) : 1;
            u32 curE = (pm->exp > pm->currentLevelBaseExp) ? (pm->exp - pm->currentLevelBaseExp) : 0;
            if (curE > span) curE = span;
            int expW = (int)(curE * 224u / span);
            if (expW > 0) subFillRect(buf, 16, 72, expW, 6, abgr(0x48, 0xC8, 0xF8));

            /* Ability box */
            subFillRect(buf, 14, 88, 130, 20, abgr(0x18, 0x70, 0x88));
            String *abName = perfMessage(TEXT_BANK_ABILITY_NAMES,pm->ability,heapID);
            if (abName) {
                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                        String_GetData(abName), String_Length(abName), 20, 91, 140, 1, white, abgr(0x10, 0x38, 0x48), 1);
                    String_Free(abName);
                }
            subFillRect(buf, 14, 108, 228, 66, abgr(0xC8, 0xE4, 0xE0));
            subFillRect(buf, 14, 174, 228, 1, abgr(0x18, 0x58, 0x6C));
            String *abDesc = perfMessage(TEXT_BANK_ABILITY_DESCRIPTIONS,pm->ability,heapID);
            if (abDesc) {
                    const charcode_t *ch = String_GetData(abDesc);
                    int len = String_Length(abDesc);
                    int ly = 116, ls = 0;
                    for (int k = 0; k <= len && ly < 166; ++k) {
                        if (k == len || ch[k] == CHAR_CR) {
                            if (k > ls) {
                                drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                                    ch + ls, k - ls, 20, ly, 236, 1, abgr(0x38, 0x38, 0x38), abgr(0xA8, 0xC4, 0xC0), 1);
                            }
                            ly += 16; ls = k + 1;
                        }
                    }
                    String_Free(abDesc);
                }

            /* Held item bar */
            subFillRect(buf, 14, 184, 228, 22, abgr(0x18, 0x70, 0x88));
            if (pm->heldItem != ITEM_NONE) {
                String *in = String_Init(32, heapID);
                if (in) {
                    Item_LoadName(in, pm->heldItem, heapID);
                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                        String_GetData(in), String_Length(in), 22, 188, 236, 1, white, abgr(0x10, 0x38, 0x48), 1);
                    String_Free(in);
                }
            } else {
                subDrawTextAscii(buf, FONT_SYSTEM, "No item held", 22, 188, 236, 1, white, abgr(0x10, 0x38, 0x48), heapID);
            }

            /* Right column: HP + bar, ATK, DEF, SP.ATK, SP.DEF, SPEED */
            char statBuf[24];
            snprintf(statBuf, sizeof(statBuf), "%u/%u", (unsigned)pm->curHP, (unsigned)pm->maxHP);
            subDrawStatRow(buf, "HP", statBuf, 258, 46, 208, heapID);
            subFillRect(buf, 258, 70, 208, 10, abgr(0x18, 0x48, 0x58));
            subFillRect(buf, 260, 72, 204, 6, abgr(0x48, 0x58, 0x60));
            if (pm->maxHP > 0 && pm->curHP > 0) {
                int hw = (int)((u32)pm->curHP * 204u / (u32)pm->maxHP);
                if (hw < 2) hw = 2;
                uint32_t hc = (pm->curHP * 2 > pm->maxHP) ? abgr(0x20, 0xD8, 0x50)
                            : (pm->curHP * 5 > pm->maxHP) ? abgr(0xF8, 0xC0, 0x20) : abgr(0xF0, 0x38, 0x30);
                subFillRect(buf, 260, 72, hw, 6, hc);
            }
            snprintf(statBuf, sizeof(statBuf), "%u", (unsigned)pm->attack);
            subDrawStatRow(buf, "ATTACK", statBuf, 258, 88, 208, heapID);
            snprintf(statBuf, sizeof(statBuf), "%u", (unsigned)pm->defence);
            subDrawStatRow(buf, "DEFENSE", statBuf, 258, 112, 208, heapID);
            snprintf(statBuf, sizeof(statBuf), "%u", (unsigned)pm->spAtk);
            subDrawStatRow(buf, "SP. ATK", statBuf, 258, 136, 208, heapID);
            snprintf(statBuf, sizeof(statBuf), "%u", (unsigned)pm->spDef);
            subDrawStatRow(buf, "SP. DEF", statBuf, 258, 160, 208, heapID);
            snprintf(statBuf, sizeof(statBuf), "%u", (unsigned)pm->speed);
            subDrawStatRow(buf, "SPEED", statBuf, 258, 184, 208, heapID);

            /* Bottom bar: Prev, Next, CHECK MOVES, Back */
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->prevPokemonButtonData[0], 5, 5, palBuf, 14, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_PREV_POKEMON) subDrawOfficialCursor(buf, 14, 222, 44, 44, cursorPulse);
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->nextPokemonButtonData[0], 5, 5, palBuf, 64, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_NEXT_POKEMON) subDrawOfficialCursor(buf, 64, 222, 44, 44, cursorPulse);
            subBlit9SliceTilemap(buf, tiles, tileBytes, bp->summaryCheckMovesButtonData[0],
                SUMMARY_CHECK_MOVES_BUTTON_WIDTH_TILES, SUMMARY_CHECK_MOVES_BUTTON_HEIGHT_TILES,
                palBuf, 140, 222, 200, 44, 2, 2, 1, 1, -1, 0);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "CHECK MOVES", 240, 236, 184, 1, white, btnShadow, heapID);
            if (subFocus == BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_CHECK_MOVES) subDrawOfficialCursor(buf, 140, 222, 200, 44, cursorPulse);
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->cancelButtonData[0], 5, 5, palBuf, 424, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_SUMMARY_SCREEN_BUTTON_CANCEL) subDrawOfficialCursor(buf, 424, 222, 44, 44, cursorPulse);
        } else if (scr == BATTLE_PARTY_SCREEN_POKEMON_MOVES) {
            subDrawPartyHeaderBar(buf, pm, selSlot, sPartyAnimTick, heapID);
            for (int m = 0; m < LEARNED_MOVES_MAX; ++m) {
                int col = m & 1, row = m >> 1;
                int mx = col ? 244 : 12, my = 48 + row * 82, mw = 224, mh = 74;
                BattlePartyPokemonMove *mv = &pm->moves[m];
                if (mv->move == MOVE_NONE) {
                    subBlit9SliceTilemap(buf, tiles, tileBytes, bp->moveButtonData[BATTLE_SUB_MENU_BUTTON_STATE_DISABLED],
                        MOVE_BUTTON_WIDTH_TILES, MOVE_BUTTON_HEIGHT_TILES, palBuf, mx, my, mw, mh, 2, 2, 2, 2, -1, 0);
                    continue;
                }
                subBlit9SliceTilemap(buf, tiles, tileBytes, bp->moveButtonData[0],
                    MOVE_BUTTON_WIDTH_TILES, MOVE_BUTTON_HEIGHT_TILES, palBuf, mx, my, mw, mh, 2, 2, 2, 2, -1, 0);
                if (subFocus == m) subDrawOfficialCursor(buf, mx, my, mw, mh, cursorPulse);
                String *mName = perfMessage(TEXT_BANK_MOVE_NAMES,mv->move,heapID);
                if (mName) {
                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                        String_GetData(mName), String_Length(mName), mx + 14, my + 12, mx + mw - 12, 1, white, abgr(0x38, 0x30, 0x18), 1);
                    String_Free(mName);
                }
                subDrawTypeIconCached(buf, mv->type, mx + 14, my + 42, heapID);
                char ppBuf[20];
                snprintf(ppBuf, sizeof(ppBuf), "PP  %u/%u", (unsigned)mv->currentPP, (unsigned)mv->maxPP);
                subDrawTextAscii(buf, FONT_SYSTEM, ppBuf, mx + 126, my + 43, mx + mw - 10, 1, white, abgr(0x38, 0x30, 0x18), heapID);
            }
            /* Bottom bar: Prev, Next, SUMMARY, Back */
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->prevPokemonButtonData[0], 5, 5, palBuf, 14, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_MOVES_SCREEN_BUTTON_PREV_POKEMON) subDrawOfficialCursor(buf, 14, 222, 44, 44, cursorPulse);
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->nextPokemonButtonData[0], 5, 5, palBuf, 64, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_MOVES_SCREEN_BUTTON_NEXT_POKEMON) subDrawOfficialCursor(buf, 64, 222, 44, 44, cursorPulse);
            subBlit9SliceTilemap(buf, tiles, tileBytes, bp->summaryCheckMovesButtonData[0],
                SUMMARY_CHECK_MOVES_BUTTON_WIDTH_TILES, SUMMARY_CHECK_MOVES_BUTTON_HEIGHT_TILES,
                palBuf, 140, 222, 200, 44, 2, 2, 1, 1, -1, 0);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "SUMMARY", 240, 236, 184, 1, white, btnShadow, heapID);
            if (subFocus == BATTLE_POKEMON_MOVES_SCREEN_BUTTON_SUMMARY) subDrawOfficialCursor(buf, 140, 222, 200, 44, cursorPulse);
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->cancelButtonData[0], 5, 5, palBuf, 424, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_POKEMON_MOVES_SCREEN_BUTTON_CANCEL) subDrawOfficialCursor(buf, 424, 222, 44, 44, cursorPulse);
        } else if (scr == BATTLE_PARTY_SCREEN_MOVE_SUMMARY) {
            subDrawPartyHeaderBar(buf, pm, selSlot, sPartyAnimTick, heapID);
            subFillRect(buf, 0, 38, VITANUM_SUBMENU_W, 180, abgr(0x28, 0x98, 0xB8));
            int mIdx = (int)bp->context->selectedMoveSlot;
            if (mIdx < 0 || mIdx >= LEARNED_MOVES_MAX) mIdx = 0;
            BattlePartyPokemonMove *mv = &pm->moves[mIdx];
            if (mv->move != MOVE_NONE) {
                String *mName = perfMessage(TEXT_BANK_MOVE_NAMES,mv->move,heapID);
                if (mName) {
                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                        String_GetData(mName), String_Length(mName), 18, 48, 220, 1, white, abgr(0x10, 0x38, 0x48), 1);
                    String_Free(mName);
                }
                subDrawTypeIconCached(buf, mv->type, 18, 70, heapID);
                char b1[20], b2[20], b3[20];
                if (mv->power) snprintf(b1, sizeof(b1), "%u", (unsigned)mv->power); else strcpy(b1, "---");
                if (mv->accuracy) snprintf(b2, sizeof(b2), "%u", (unsigned)mv->accuracy); else strcpy(b2, "---");
                snprintf(b3, sizeof(b3), "%u/%u", (unsigned)mv->currentPP, (unsigned)mv->maxPP);
                subDrawStatRow(buf, "POWER", b1, 258, 46, 208, heapID);
                subDrawStatRow(buf, "ACCURACY", b2, 258, 70, 208, heapID);
                subDrawStatRow(buf, "PP", b3, 258, 94, 208, heapID);

                subFillRect(buf, 16, 122, 448, 86, abgr(0xC8, 0xE4, 0xE0));
                String *md = perfMessage(TEXT_BANK_MOVE_DESCRIPTIONS,mv->move,heapID);
                if (md) {
                        const charcode_t *ch = String_GetData(md);
                        int len = String_Length(md);
                        int ly = 128, ls = 0;
                        for (int k = 0; k <= len && ly < 198; ++k) {
                            if (k == len || ch[k] == CHAR_CR) {
                                if (k > ls) {
                                    drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                                        ch + ls, k - ls, 24, ly, 456, 1, abgr(0x38, 0x38, 0x38), abgr(0xA8, 0xC4, 0xC0), 1);
                                }
                                ly += 15; ls = k + 1;
                            }
                        }
                        String_Free(md);
                    }
            }
            for (int m = 0; m < 4; ++m) {
                int mx = 16 + m * 96;
                int hasM = (pm->moves[m].move != MOVE_NONE);
                subBlit9SliceTilemap(buf, tiles, tileBytes, bp->summaryCheckMovesButtonData[hasM ? 0 : BATTLE_SUB_MENU_BUTTON_STATE_DISABLED],
                    SUMMARY_CHECK_MOVES_BUTTON_WIDTH_TILES, SUMMARY_CHECK_MOVES_BUTTON_HEIGHT_TILES,
                    palBuf, mx, 224, 88, 40, 2, 2, 1, 1, -1, m != mIdx);
                if (hasM) {
                    String *mn = perfMessage(TEXT_BANK_MOVE_NAMES,pm->moves[m].move,heapID);
                    if (mn) {
                        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                            String_GetData(mn), String_Length(mn), mx + 6, 236, mx + 82, 1, white, btnShadow, 1);
                        String_Free(mn);
                    }
                }
                if (subFocus == m) subDrawOfficialCursor(buf, mx, 224, 88, 40, cursorPulse);
            }
            subBlitTilemapBlock(buf, tiles, tileBytes, bp->cancelButtonData[0], 5, 5, palBuf, 424, 222, 44, 44, -1, 0);
            if (subFocus == BATTLE_MOVE_SUMMARY_SCREEN_BUTTON_CANCEL) subDrawOfficialCursor(buf, 424, 222, 44, 44, cursorPulse);
        }

        sub->active = VITANUM_SUBMENU_PARTY;
        ++sub->revision;
        return;
    }

    const int backFocused = focus == BATTLE_POKEMON_PARTY_SCREEN_BUTTON_CANCEL
        && bp->cursor && bp->cursor->isVisible;
    if (focus < 0 || focus >= MAX_PARTY_SIZE) focus = selSlot;
    u8 enemyType1 = 0xFF, enemyType2 = 0xFF;
    BattleContext *bctx = BattleSystem_GetBattleContext(bp->context->battleSys);
    if (bctx) {
        int maxB = BattleSystem_GetMaxBattlers(bp->context->battleSys);
        for (int b = 0; b < maxB; ++b) {
            if (BattleSystem_GetBattlerSide(bp->context->battleSys, b) == 1
                && bctx->battleMons[b].curHP > 0 && bctx->battleMons[b].species != 0) {
                enemyType1 = bctx->battleMons[b].type1;
                enemyType2 = bctx->battleMons[b].type2;
                break;
            }
        }
    }

    int slidePx = sPartySlideTimer * sPartySlideTimer * 2;

    for (int i = 0; i < MAX_PARTY_SIZE; ++i) {
        int col = i & 1, row = i >> 1;
        /* Full-width 2x3 staggered Platinum cards (224x62 on 480x272 = 448x124 on Vita!), exact 1:1 native pixels! */
        int cardW = 224, cardH = 62;
        int slideDir = col ? slidePx : -slidePx;
        int cardX = (col ? 244 : 12) + slideDir;
        int cardY = 6 + row * 68 + (col ? 8 : 0);
        int focused = !backFocused && (i == focus);
        if (focused && sPartySlideTimer == 0) cardY -= 1;
        BattlePartyPokemon *pm = &bp->partyPokemon[i];

        if (!pm->mon || pm->species == 0) {
            const u16 *emptyMap = col ? bp->altPartyPokemonButtonData[BATTLE_SUB_MENU_BUTTON_STATE_DISABLED]
                                      : bp->partyPokemonButtonData[BATTLE_SUB_MENU_BUTTON_STATE_DISABLED];
            subBlitPartyCard1x1(buf, tiles, tileBytes, emptyMap, palBuf, cardX, cardY, cardW, cardH, -1);
            continue;
        }

        const u16 *cardMap = col ? bp->altPartyPokemonButtonData[focused ? 1 : 0]
                                 : bp->partyPokemonButtonData[focused ? 1 : 0];
        int fainted = !pm->isEgg && (pm->curHP == 0);
        int palOverride = fainted ? 2 : -1;
        uint32_t cardShadow = fainted ? abgr(0x58, 0x20, 0x28) : abgr(0x30, 0x50, 0x70);

        subBlitPartyCard1x1(buf, tiles, tileBytes, cardMap, palBuf, cardX, cardY, cardW, cardH, palOverride);

        if (focused && sPartySlideTimer == 0) {
            subDrawOfficialCursor(buf, cardX, cardY, cardW, cardH, cursorPulse);
        }

        /* Official animated Pokemon icon tucked inside the rounded left lobe of the card */
        int period = fainted ? 9999 : (pm->curHP * 2 > pm->maxHP) ? 10 : (pm->curHP * 5 > pm->maxHP) ? 18 : 28;
        int iconPhase = fainted ? 0 : ((sPartyAnimTick / period) & 1);
        int iconBob = (!fainted && iconPhase) ? -2 : 0;
        subDrawPokeIconCached(buf, i, pm->mon, cardX + 10, cardY + 12 + iconBob, iconPhase, heapID);

        /* Nickname + Gender (crisp FONT_SYSTEM with authentic Platinum soft blue/red card shadow) */
        String *nick = String_Init(32, heapID);
        if (nick) {
            Pokemon_GetValue(pm->mon, MON_DATA_NICKNAME_STRING, nick);
            drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                String_GetData(nick), String_Length(nick),
                cardX + 48, cardY + 8, cardX + cardW - 22, 1, white, cardShadow, 1);
            String_Free(nick);
        }
        if (!pm->isEgg && !pm->displayNidoranGender) {
            if (pm->gender == GENDER_MALE || pm->gender == GENDER_FEMALE) {
                charcode_t gch = (pm->gender == GENDER_MALE) ? CHAR_MALE : CHAR_FEMALE;
                uint32_t gcol = (pm->gender == GENDER_MALE) ? abgr(0x50, 0xD0, 0xFF) : abgr(0xFF, 0x78, 0x98);
                drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                    &gch, 1, cardX + cardW - 18, cardY + 8, cardX + cardW - 4, 1, gcol, cardShadow, 1);
            }
        }

        /* Official Platinum Status Condition sprite */
        int stIdx = -1;
        if (fainted) stIdx = SUMMARY_CONDITION_FAINTED;
        else if (pm->summaryStatus != SUMMARY_CONDITION_NONE) stIdx = (int)pm->summaryStatus;
        if (!pm->isEgg && stIdx >= 0 && stIdx < SUMMARY_CONDITION_NONE) {
            subDrawStatusIconCached(buf, stIdx, cardX + 48, cardY + 28);
        }

        /* PL_B_PLIST_GRA member 20 has a four-row well at y=22 while
         * pressing and y=25 at rest. The card slicer adds six rows above it. */
        if (!pm->isEgg) {
            int barX = cardX + (cardW - 80) + 16;
            int barW = 48;
            int barY = cardY + 6 + (focused ? 22 : 25);
            int fillW = (pm->maxHP > 0) ? (int)(((u32)pm->curHP * (u32)barW) / (u32)pm->maxHP) : 0;
            if (pm->curHP > 0 && fillW == 0) fillW = 1;
            if (fillW > barW) fillW = barW;
            uint32_t hpMain = (pm->curHP * 2 > pm->maxHP) ? abgr(0x18, 0xD0, 0x40)
                            : (pm->curHP * 5 > pm->maxHP) ? abgr(0xF8, 0xC0, 0x10)
                            : abgr(0xF0, 0x38, 0x28);
            uint32_t hpEdge = (pm->curHP * 2 > pm->maxHP) ? abgr(0x00, 0x98, 0x28)
                            : (pm->curHP * 5 > pm->maxHP) ? abgr(0xC0, 0x80, 0x00)
                            : abgr(0xB0, 0x18, 0x18);
            if (fillW > 0) {
                subFillRect(buf, barX, barY, fillW, 1, hpEdge);
                subFillRect(buf, barX, barY + 1, fillW, 2, hpMain);
                subFillRect(buf, barX, barY + 3, fillW, 1, hpEdge);
            }

            char lvBuf[16], hpBuf[24];
            snprintf(lvBuf, sizeof(lvBuf), "Lv%u", pm->level);
            snprintf(hpBuf, sizeof(hpBuf), "%u/%u", pm->curHP, pm->maxHP);
            subDrawTextAscii(buf, FONT_SYSTEM, lvBuf, cardX + 48, cardY + 39, cardX + 116, 1, white, cardShadow, heapID);
            String *hpStr = Mods_StringFromUtf8(hpBuf, heapID);
            if (hpStr) {
                int hw = measureCharsFont(FONT_SYSTEM, String_GetData(hpStr), String_Length(hpStr), 1);
                drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                    String_GetData(hpStr), String_Length(hpStr),
                    cardX + cardW - 12 - hw, cardY + 39, cardX + cardW - 4, 1, white, cardShadow, 1);
                String_Free(hpStr);
            }
        }
    }

    /* Unified Official Platinum Bottom Info Bar (exact 1:1 9-sliced PL_B_PLIST_GRA frame!) */
    int bx = 10, by = 222, bw = 414, bh = 44;
    subBlit9SliceTilemap(buf, tiles, tileBytes, bp->learnMoveConfirmButtonData[0],
        BATTLE_SUB_MENU_CONFIRM_BUTTON_WIDTH_TILES, BATTLE_SUB_MENU_CONFIRM_BUTTON_HEIGHT_TILES,
        palBuf, bx, by, bw, bh, 2, 2, 1, 1, -1, 0);

    BattlePartyPokemon *fpm = &bp->partyPokemon[focus];
    uint32_t barShadow = abgr(0x28, 0x20, 0x38);
    if (fpm->mon && fpm->species != 0 && !fpm->isEgg) {
        /* Left side: focused Pokemon's live TypeIcon(s) */
        int tx = bx + 14;
        subDrawTypeIconCached(buf, fpm->type_1, tx, by + 14, heapID);
        tx += 36;
        if (fpm->type_2 < 18 && fpm->type_2 != fpm->type_1) {
            subDrawTypeIconCached(buf, fpm->type_2, tx, by + 14, heapID);
            tx += 36;
        }
        /* Right side: live defensive matchup vs active enemy's TypeIcon(s) */
        if (enemyType1 < 18) {
            int mx = bx + 150;
            subDrawTextAscii(buf, FONT_SYSTEM, "VS", mx, by + 14, mx + 24, 1, abgr(0xE8, 0xE0, 0xF8), barShadow, heapID);
            mx += 22;
            u8 eTypes[2] = { enemyType1, enemyType2 };
            int nTypes = (enemyType2 < 18 && enemyType2 != enemyType1) ? 2 : 1;
            for (int k = 0; k < nTypes; ++k) {
                u8 et = eTypes[k];
                subDrawTypeIconCached(buf, et, mx, by + 14, heapID);
                mx += 35;
                int mult = BattleSystem_TypeMatchupMultiplier(et, fpm->type_1, fpm->type_2);
                const char *lbl = "1x";
                uint32_t lcol = abgr(0xE0, 0xE0, 0xE8);
                if (mult == 0) { lbl = "0x"; lcol = abgr(0xD8, 0xB8, 0xF8); }
                else if (mult < 40) { lbl = mult == 10 ? "1/4" : "1/2"; lcol = abgr(0x78, 0xF8, 0xA8); }
                else if (mult > 40) { lbl = mult == 160 ? "4x" : "2x"; lcol = abgr(0xFF, 0x78, 0x68); }
                subDrawTextAscii(buf, FONT_SYSTEM, lbl, mx, by + 14, mx + 30, 1, lcol, barShadow, heapID);
                mx += 32;
            }
        }
    } else {
        subDrawTextAscii(buf, FONT_SYSTEM, "Choose a POKeMON.", bx + 16, by + 14, bx + bw - 16, 1, white, barShadow, heapID);
    }

    /* Official Platinum 44x44 Blue Back Button (= 88x88 crisp 2x on Vita) */
    subBlitTilemapBlock(buf, tiles, tileBytes, bp->cancelButtonData[0],
        5, 5, palBuf, 430, 222, 44, 44, -1, 0);
    if (backFocused) subDrawOfficialCursor(buf, 430, 222, 44, 44, cursorPulse);

    sub->active = VITANUM_SUBMENU_PARTY;
    ++sub->revision;
}

/* ============================================================================
 * 2. WIDESCREEN BATTLE BAG (480x272 -> exact 2x chunky authentic Platinum!)
 * ============================================================================ */
typedef struct {
    uintptr_t owner, context;
    int pocket,page,pages,focus,selected,state,queued,screen,useScreen,slide,slideDir;
    u16 item[6],quantity[6];
    int errorLength;
    charcode_t errorText[256];
} BagVisualKey;
static BagVisualKey sBagLastKey;
static int sBagLastValid,sBagLastPulse;
static VitanumUiPulseCache sBagPulseFrames;
u32 gVitanumBagRebuilds,gVitanumBagFrameCacheHits;
u64 gVitanumBagPaintTicks,gVitanumBagMaxPaintTicks;
void Vitanum_ReleaseBagFrameCache(void) {
    VitanumUiPulse_Release(&sBagPulseFrames);sBagLastValid=0;
}
static void subFinishBagFrame(const BagVisualKey *key,unsigned pulse,const uint32_t *pixels,u64 start,int cache) {
    if (cache) VitanumUiPulse_Store(&sBagPulseFrames,key,sizeof(*key),pulse,pixels,
        (size_t)VITANUM_SUBMENU_W*VITANUM_SUBMENU_H*4u);
    u64 elapsed=SDL_GetPerformanceCounter()-start;
    ++gVitanumBagRebuilds;gVitanumBagPaintTicks+=elapsed;
    if (elapsed>gVitanumBagMaxPaintTicks) gVitanumBagMaxPaintTicks=elapsed;
}
static int sBagAnimTick = 0;
static int sBagSlideTimer = 0;
static int sBagSlideDir = 1;
static int sBagPrevPocket = -1;

static const u8 kBagTabToPocket[4] = {
    BATTLE_POCKET_INDEX_RECOVER_HP_PP,
    BATTLE_POCKET_INDEX_POKE_BALLS,
    BATTLE_POCKET_INDEX_RECOVER_STATUS,
    BATTLE_POCKET_INDEX_BATTLE_ITEMS
};
static const char *const kBagTabLabels[4] = {
    "HP/PP",
    "BALLS",
    "STATUS",
    "BATTLE"
};

int Vitanum_BattleBagHitTest(int sx, int sy) {
    int x = sx >> 1, y = sy >> 1;
    if (y >= 2 && y < 34) {
        for (int t = 0; t < 4; ++t) {
            int tx = 6 + t * 118;
            if (x >= tx && x < tx + 114) return 100 + t;
        }
    }
    int col = (x >= 8 && x < 236) ? 0 : (x >= 244 && x < 472) ? 1 : -1;
    int row = (y >= 36 && y < 96) ? 0 : (y >= 98 && y < 158) ? 1 : (y >= 160 && y < 220) ? 2 : -1;
    if (col >= 0 && row >= 0) return row * 2 + col;
    if (y >= 222 && y < 270) {
        if (x >= 6 && x < 52) return BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_PREV_PAGE;
        if (x >= 54 && x < 100) return BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_NEXT_PAGE;
        if (x >= 428 && x < 474) return BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_CANCEL;
    }
    return -1;
}

int Vitanum_BattleBagUseItemHitTest(int sx, int sy) {
    int x = sx >> 1, y = sy >> 1;
    if (y >= 200 && y < 260) {
        if (x >= 32 && x < 388) return BATTLE_BAG_USE_ITEM_SCREEN_BUTTON_USE;
        if (x >= 394 && x < 446) return BATTLE_BAG_USE_ITEM_SCREEN_BUTTON_CANCEL;
    }
    return -1;
}

int Vitanum_BattleBagTabToPocket(int tabIdx) {
    return (tabIdx >= 0 && tabIdx < 4) ? (int)kBagTabToPocket[tabIdx] : BATTLE_POCKET_INDEX_RECOVER_HP_PP;
}

void Vitanum_UpdateBattleBagWidescreen(BattleBag *bb) {
    VitanumBattleSubmenu *sub = Vitanum_BattleSubmenu();
    if (!bb || !bb->context) { Vitanum_BattleSubmenuClear(); return; }

    int isExiting = (bb->currentState == 13 || bb->currentState == 14
                  || (bb->currentState == 11 && bb->queuedState == 13));
    if (isExiting && sub->active == VITANUM_SUBMENU_BAG) return;

    int show = !bb->context->isInCatchTutorial
        && (bb->currentState == 0 || bb->currentState == 2 || bb->currentState == 3
            || bb->currentState == 5 || bb->currentState == 6 || bb->currentState == 7
            || bb->currentState == 8 || bb->currentState == 9 || bb->currentState == 10
            || (bb->currentState == 11 && (bb->queuedState == 5 || bb->queuedState == 6 || bb->queuedState == 7)));
    if (!show) {
        if (sub->active == VITANUM_SUBMENU_BAG) sub->active = VITANUM_SUBMENU_NONE;
        return;
    }
    uint32_t *buf = Vitanum_BattleSubmenuPixels();
    if (!buf) return;

    u8 pocket = bb->currentBattlePocket;
    if (pocket >= BATTLE_POCKET_MAX) pocket = 0;
    if (Vitanum_AutoTestEnabled()) Vitanum_AutoTestBag(pocket);

    int inUseScreen = (bb->currentState == 3 || bb->currentState == 6 || bb->currentState == 8
        || bb->currentState == 9 || bb->currentState == 10
        || (bb->currentState == 11 && bb->queuedState == 6)
        || (bb->currentState == 11 && bb->queuedState == 5 && bb->currentScreen == BATTLE_BAG_SCREEN_USE_ITEM));

    /* Trigger smooth pocket-switch / entrance slide animation */
    if (sub->active != VITANUM_SUBMENU_BAG) {
        sBagSlideTimer = 6;
        sBagSlideDir = 1;
        sBagPrevPocket = (int)pocket;
        sBagAnimTick = 0;
        sBagLastValid = 0;
        sBagPulseFrames.valid = 0;
    } else if (sBagPrevPocket != (int)pocket) {
        sBagSlideTimer = 5;
        sBagSlideDir = ((int)pocket > sBagPrevPocket) ? 1 : -1;
        sBagPrevPocket = (int)pocket;
    }
    if (sBagSlideTimer > 0) --sBagSlideTimer;

    ++sBagAnimTick;
    static const int kPulse[4] = { 0, 1, 2, 1 };
    int cursorPulse = kPulse[(sBagAnimTick / 10) & 3];

    u8 page = bb->context->pocketCurrentPages[pocket];
    u8 totalPages = bb->numBattlePocketPages[pocket] + 1;
    int focus = (bb->cursor && bb->cursor->isVisible) ? (int)bb->cursor->currentPositionIndex
              : (inUseScreen ? 0 : (int)bb->context->pocketCurrentPagePositions[pocket]);
    if (inUseScreen) {
        if (focus < 0 || focus > 1) focus = 0;
    } else {
        if (focus < 0 || focus > 8) focus = 0;
    }

    int selSlot = (int)bb->context->pocketCurrentPagePositions[pocket];
    if (selSlot < 0 || selSlot >= BATTLE_POCKET_ITEMS_PER_PAGE) selSlot = 0;

    BagVisualKey visualKey;
    memset(&visualKey,0,sizeof(visualKey));
    visualKey.owner=(uintptr_t)bb;visualKey.context=(uintptr_t)bb->context;
    visualKey.pocket=pocket;visualKey.page=page;visualKey.pages=totalPages;
    visualKey.focus=focus;visualKey.selected=selSlot;visualKey.state=bb->currentState;
    visualKey.queued=bb->queuedState;visualKey.screen=bb->currentScreen;visualKey.useScreen=inUseScreen;
    visualKey.slide=sBagSlideTimer;visualKey.slideDir=sBagSlideDir;
    for (int i=0;i<BATTLE_POCKET_ITEMS_PER_PAGE;++i) {
        visualKey.item[i]=BattleBag_GetItem(bb,i);
        visualKey.quantity[i]=bb->items[pocket][page*BATTLE_POCKET_ITEMS_PER_PAGE+i].quantity;
    }
    int allowFrameCache=sBagSlideTimer==0;
    if ((bb->currentState==9 || bb->currentState==10) && bb->string) {
        int length=String_Length(bb->string);visualKey.errorLength=length;
        if (length>256) allowFrameCache=0;
        else if (length) memcpy(visualKey.errorText,String_GetData(bb->string),(size_t)length*sizeof(charcode_t));
    }
    const int sameVisual=sub->active==VITANUM_SUBMENU_BAG && sBagLastValid
        && !memcmp(&visualKey,&sBagLastKey,sizeof(visualKey));
    if (sameVisual && sBagLastPulse==cursorPulse && allowFrameCache) return;
    sBagLastKey=visualKey;sBagLastPulse=cursorPulse;sBagLastValid=1;
    if (allowFrameCache && VitanumUiPulse_Get(&sBagPulseFrames,&visualKey,sizeof(visualKey),cursorPulse,buf,
            (size_t)VITANUM_SUBMENU_W*VITANUM_SUBMENU_H*4u)) {
        ++gVitanumBagFrameCacheHits;
        sub->active=VITANUM_SUBMENU_BAG;++sub->revision;return;
    }
    const u64 paintStart=SDL_GetPerformanceCounter();

    int heapID = bb->context->heapID;
    subEnsureBagCache(heapID);

    const u8 *tiles = sBagTiles.data;
    u32 tileBytes = sBagTiles.size;
    const u16 *palBuf = (const u16 *)sBagPal.data;
    const u16 *scrMap = (const u16 *)sBagMap.data;

    const u16 *pocketScr = (scrMap && sBagMap.size >= 4096) ? (scrMap + 1024) : scrMap;
    subBlitBagBgFast(buf, tiles, tileBytes, pocketScr, palBuf);

    const uint32_t white = abgr(0xF8, 0xF8, 0xF8);
    const uint32_t warmShadow = abgr(0x40, 0x28, 0x18);
    const uint32_t descShadow = abgr(0x58, 0x10, 0x28);

    /* Top 4 Pocket Tabs (114x30 = 228x60 on Vita!) with official 1:1 ITEM_ICON sprites (Potion/Ball/Full Heal/X Attack) */
    for (int t = 0; t < 4; ++t) {
        int tx = 6 + t * 118, ty = 3, tw = 114, th = 30;
        u8 tabPocket = kBagTabToPocket[t];
        int isCur = (tabPocket == pocket);
        if (isCur) ty += 1;
        int tabPal = 8 + tabPocket;
        subBlit9SliceTilemap(buf, tiles, tileBytes,
            bb->pocketItemButtonData[isCur ? 1 : 0],
            POCKET_ITEM_BUTTON_WIDTH_TILES, POCKET_ITEM_BUTTON_HEIGHT_TILES,
            palBuf, tx, ty, tw, th, 2, 2, 1, 1, tabPal, !isCur);

        /* Crisp 1:1 native 24x24 (32x32 tile box) official Platinum item icon — zero downscale mangling! */
        if (sBagTabIconChars[t].data && sBagTabIconPals[t].data) {
            subBlitLinear4bpp(buf, sBagTabIconChars[t].data, sBagTabIconChars[t].size,
                (const u16 *)sBagTabIconPals[t].data, 0, 0, 4, 4, tx + 2, ty - 1, 0, 0);
        }

        subDrawTextCenteredAscii(buf, FONT_SYSTEM, kBagTabLabels[t],
            tx + 32 + (tw - 36) / 2, ty + 7, tw - 38, 1, white, warmShadow, heapID);
    }

    if (inUseScreen) {
        u16 itemId = BattleBag_GetItem(bb, selSlot);
        u16 qty = bb->items[pocket][page * BATTLE_POCKET_ITEMS_PER_PAGE + selSlot].quantity;

        /* Selected Item Header Card (pocket-colored 9-slice, 408x54 = 816x108 on Vita!) */
        int hx = 36, hy = 46, hw = 408, hh = 54;
        subBlit9SliceTilemap(buf, tiles, tileBytes, bb->pocketItemButtonData[1],
            POCKET_ITEM_BUTTON_WIDTH_TILES, POCKET_ITEM_BUTTON_HEIGHT_TILES,
            palBuf, hx, hy, hw, hh, 2, 2, 2, 2, -1, 0);
        if (itemId != ITEM_NONE) {
            subDrawItemIconCached(buf, selSlot, itemId, hx + 14, hy + (hh - 32) / 2, heapID);
            const charcode_t *nameChars=NULL;int nameLength=0;
            subGetItemNameCached(selSlot,itemId,heapID,&nameChars,&nameLength);
            if (nameChars && nameLength) drawCharsFontBuf(buf,VITANUM_SUBMENU_W,VITANUM_SUBMENU_H,FONT_SYSTEM,
                nameChars,nameLength,hx+56,hy+19,hx+hw-70,1,white,warmShadow,1);
            char qBuf[16];
            snprintf(qBuf, sizeof(qBuf), "x %u", qty);
            String *qStr = Mods_StringFromUtf8(qBuf, heapID);
            if (qStr) {
                int qw = measureCharsFont(FONT_SYSTEM, String_GetData(qStr), String_Length(qStr), 1);
                drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                    String_GetData(qStr), String_Length(qStr),
                    hx + hw - 18 - qw, hy + 19, hx + hw - 8, 1, white, warmShadow, 1);
                String_Free(qStr);
            }
        }

        /* Item Description Panel (official pocket 9-slice, 408x86 = 816x172 on Vita!) */
        int dx = 36, dy = 108, dw = 408, dh = 86;
        subBlit9SliceTilemap(buf, tiles, tileBytes, bb->pocketItemButtonData[0],
            POCKET_ITEM_BUTTON_WIDTH_TILES, POCKET_ITEM_BUTTON_HEIGHT_TILES,
            palBuf, dx, dy, dw, dh, 2, 2, 2, 2, -1, 0);
        if (itemId != ITEM_NONE) {
            const charcode_t *ch=NULL;int len=0;
            subGetItemDescCached(itemId,heapID,&ch,&len);
            if (ch && len) {
                int lineY=dy+14,lineStart=0;
                for (int k=0;k<=len && lineY<dy+dh-14;++k) {
                    if (k==len || ch[k]==CHAR_CR) {
                        int segLen=k-lineStart;
                        if (segLen>0) drawCharsFontBuf(buf,VITANUM_SUBMENU_W,VITANUM_SUBMENU_H,FONT_SYSTEM,
                            ch+lineStart,segLen,dx+18,lineY,dx+dw-18,1,white,warmShadow,1);
                        lineY+=18;lineStart=k+1;
                    }
                }
            }
        }

        /* Error message banner (e.g. Embargo / 2 wild Pokemon) OR official USE + BACK buttons */
        if ((bb->currentState == 9 || bb->currentState == 10) && bb->string && String_Length(bb->string) > 0) {
            subBlit9SliceTilemap(buf, tiles, tileBytes, bb->useItemButtonData[0],
                BATTLE_SUB_MENU_CONFIRM_BUTTON_WIDTH_TILES, BATTLE_SUB_MENU_CONFIRM_BUTTON_HEIGHT_TILES,
                palBuf, 36, 204, 408, 52, 2, 2, 1, 1, -1, 0);
            const charcode_t *ch = String_GetData(bb->string);
            int len = String_Length(bb->string);
            int lineY = 214, lineStart = 0;
            for (int k = 0; k <= len && lineY < 246; ++k) {
                if (k == len || ch[k] == CHAR_CR) {
                    int segLen = k - lineStart;
                    if (segLen > 0) {
                        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                            ch + lineStart, segLen, 50, lineY, 430, 1, white, descShadow, 1);
                    }
                    lineY += 16;
                    lineStart = k + 1;
                }
            }
        } else {
            /* Official Crimson USE Button (348x52 = 696x104 on Vita!) */
            subBlit9SliceTilemap(buf, tiles, tileBytes, bb->useItemButtonData[0],
                BATTLE_SUB_MENU_CONFIRM_BUTTON_WIDTH_TILES, BATTLE_SUB_MENU_CONFIRM_BUTTON_HEIGHT_TILES,
                palBuf, 36, 204, 348, 52, 2, 2, 1, 1, -1, 0);
            subDrawTextCenteredAscii(buf, FONT_SYSTEM, "USE",
                36 + 348 / 2, 222, 320, 1, white, descShadow, heapID);
            if (focus == BATTLE_BAG_USE_ITEM_SCREEN_BUTTON_USE) {
                subDrawOfficialCursor(buf, 36, 204, 348, 52, cursorPulse);
            }

            /* Official 44x44 Blue Back Button (= 88x88 on Vita!) */
            subBlitTilemapBlock(buf, tiles, tileBytes, bb->cancelButtonData[0],
                5, 5, palBuf, 398, 208, 44, 44, -1, 0);
            if (focus == BATTLE_BAG_USE_ITEM_SCREEN_BUTTON_CANCEL) {
                subDrawOfficialCursor(buf, 398, 208, 44, 44, cursorPulse);
            }
        }

        subFinishBagFrame(&visualKey,cursorPulse,buf,paintStart,allowFrameCache);
        sub->active = VITANUM_SUBMENU_BAG;
        ++sub->revision;
        return;
    }

    /* 2x3 Bigger Chunky Item Cards (228x60 = 456x120 on Vita!) with smooth pocket-switch slide */
    int bagSlidePx = sBagSlideTimer * sBagSlideTimer * 3 * sBagSlideDir;
    u16 focusedItem = ITEM_NONE;
    for (int i = 0; i < BATTLE_POCKET_ITEMS_PER_PAGE; ++i) {
        int col = i & 1, row = i >> 1;
        int bx = (col ? 244 : 8) + bagSlidePx;
        int by = 36 + row * 62;
        int bw = 228, bh = 60;
        u16 itemId = BattleBag_GetItem(bb, i);
        u16 qty = bb->items[pocket][page * BATTLE_POCKET_ITEMS_PER_PAGE + i].quantity;
        int focused = (i == focus);
        if (focused && itemId != ITEM_NONE) focusedItem = itemId;

        if (itemId == ITEM_NONE) {
            subBlit9SliceTilemap(buf, tiles, tileBytes, bb->pocketItemButtonData[BATTLE_SUB_MENU_BUTTON_STATE_DISABLED],
                POCKET_ITEM_BUTTON_WIDTH_TILES, POCKET_ITEM_BUTTON_HEIGHT_TILES,
                palBuf, bx, by, bw, bh, 2, 2, 2, 2, -1, 0);
            continue;
        }

        subBlit9SliceTilemap(buf, tiles, tileBytes, bb->pocketItemButtonData[focused ? 1 : 0],
            POCKET_ITEM_BUTTON_WIDTH_TILES, POCKET_ITEM_BUTTON_HEIGHT_TILES,
            palBuf, bx, by, bw, bh, 2, 2, 2, 2, -1, 0);

        if (focused && sBagSlideTimer == 0) {
            subDrawOfficialCursor(buf, bx, by, bw, bh, cursorPulse);
        }

        subDrawItemIconCached(buf, i, itemId, bx + 10, by + (bh - 32) / 2, heapID);

        const charcode_t *nChars = NULL; int nLen = 0;
        subGetItemNameCached(i, itemId, heapID, &nChars, &nLen);
        if (nChars && nLen > 0) {
            drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                nChars, nLen, bx + 46, by + 13, bx + bw - 12, 1, white, warmShadow, 1);
        }

        char qBuf[16];
        snprintf(qBuf, sizeof(qBuf), "x %u", qty);
        String *qStr = Mods_StringFromUtf8(qBuf, heapID);
        if (qStr) {
            int qw = measureCharsFont(FONT_SYSTEM, String_GetData(qStr), String_Length(qStr), 1);
            drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                String_GetData(qStr), String_Length(qStr),
                bx + bw - 14 - qw, by + bh - 21, bx + bw - 6, 1, white, warmShadow, 1);
            String_Free(qStr);
        }
    }

    /* Bottom Bar: Bigger 44x44 (= 88x88 on Vita!) Prev/Next/Back buttons + 318x44 crimson description bar */
    int canPage = (bb->numBattlePocketPages[pocket] > 0);
    subBlitTilemapBlock(buf, tiles, tileBytes,
        bb->pocketPrevPageButtonData[canPage ? 0 : BATTLE_SUB_MENU_BUTTON_STATE_DISABLED],
        5, 5, palBuf, 8, 224, 44, 44, -1, 0);
    if (focus == BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_PREV_PAGE)
        subDrawOfficialCursor(buf, 8, 224, 44, 44, cursorPulse);

    subBlitTilemapBlock(buf, tiles, tileBytes,
        bb->pocketNextPageButtonData[canPage ? 0 : BATTLE_SUB_MENU_BUTTON_STATE_DISABLED],
        5, 5, palBuf, 56, 224, 44, 44, -1, 0);
    if (focus == BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_NEXT_PAGE)
        subDrawOfficialCursor(buf, 56, 224, 44, 44, cursorPulse);

    int dx = 104, dy = 222, dw = 320, dh = 48;
    subBlit9SliceTilemap(buf, tiles, tileBytes, bb->useItemButtonData[0],
        BATTLE_SUB_MENU_CONFIRM_BUTTON_WIDTH_TILES, BATTLE_SUB_MENU_CONFIRM_BUTTON_HEIGHT_TILES,
        palBuf, dx, dy, dw, dh, 2, 2, 1, 1, -1, 0);
    if (focusedItem != ITEM_NONE) {
        const charcode_t *ch = NULL; int len = 0;
        subGetItemDescCached(focusedItem, heapID, &ch, &len);
        if (ch && len > 0) {
            int numLines = 1;
            for (int k = 0; k < len; ++k) {
                if (ch[k] == CHAR_CR) numLines++;
            }
            int lineY = (numLines >= 3) ? (dy + 5) : (dy + 9);
            int lineStep = (numLines >= 3) ? 12 : 14;
            int lineStart = 0;
            for (int k = 0; k <= len && lineY <= dy + dh - 10; ++k) {
                if (k == len || ch[k] == CHAR_CR) {
                    int segLen = k - lineStart;
                    if (segLen > 0) {
                        drawCharsFontBuf(buf, VITANUM_SUBMENU_W, VITANUM_SUBMENU_H, FONT_SYSTEM,
                            ch + lineStart, segLen, dx + 12, lineY, dx + dw - 44, 1, white, descShadow, 1);
                    }
                    lineY += lineStep;
                    lineStart = k + 1;
                }
            }
        }
    } else {
        subDrawTextAscii(buf, FONT_SYSTEM, "No items in this pocket.",
            dx + 12, dy + 16, dx + dw - 46, 1, abgr(0xF8, 0xE0, 0xEC), descShadow, heapID);
    }
    char pgBuf[16];
    snprintf(pgBuf, sizeof(pgBuf), "%u/%u", (unsigned)(page + 1), (unsigned)totalPages);
    subDrawTextCenteredAscii(buf, FONT_SYSTEM, pgBuf, dx + dw - 24, dy + 16, 38, 1, abgr(0xF8, 0xE0, 0xA0), descShadow, heapID);

    subBlitTilemapBlock(buf, tiles, tileBytes, bb->cancelButtonData[0],
        5, 5, palBuf, 428, 224, 44, 44, -1, 0);
    if (focus == BATTLE_BAG_POCKET_MENU_SCREEN_BUTTON_CANCEL)
        subDrawOfficialCursor(buf, 428, 224, 44, 44, cursorPulse);

    subFinishBagFrame(&visualKey,cursorPulse,buf,paintStart,allowFrameCache);
    sub->active = VITANUM_SUBMENU_BAG;
    ++sub->revision;
}
