#include "pch/global_pch.h"
#include <stdlib.h>

#include "bg_window.h"
#include "graphics.h"
#include "heap.h"
#include "narc.h"
#include "press_start.h"
#include "res/graphics/title_screen/titledemo.naix"

static VitanumTitleArt sTitleArt;
static unsigned sTitleRevision;

static uint32_t TitleColor(u16 color)
{
    return 0xff000000u | ((color & 31u) * 255 / 31)
        | ((((color >> 5) & 31u) * 255 / 31) << 8)
        | ((((color >> 10) & 31u) * 255 / 31) << 16);
}

static int TitleLoadTiles(VitanumTitleImage *dst, NARC *narc, int mapMember, int tileMember, int paletteMember)
{
    NNSG2dScreenData *map = NULL;
    NNSG2dCharacterData *tiles = NULL;
    NNSG2dPaletteData *palette = NULL;
    void *mapFile = Graphics_GetScrnDataFromOpenNARC(narc, mapMember, FALSE, &map, HEAP_ID_DISTORTION_WORLD_WARP);
    void *tilesFile = Graphics_GetCharDataFromOpenNARC(narc, tileMember, FALSE, &tiles, HEAP_ID_DISTORTION_WORLD_WARP);
    void *paletteFile = Graphics_GetPlttDataFromOpenNARC(narc, paletteMember, &palette, HEAP_ID_DISTORTION_WORLD_WARP);
    if (map && tiles && palette && map->screenWidth && map->screenHeight
        && map->screenWidth <= 256 && map->screenHeight <= 256
        && !(map->screenWidth % 8) && !(map->screenHeight % 8)
        && (tiles->pixelFmt == GX_TEXFMT_PLTT16 || tiles->pixelFmt == GX_TEXFMT_PLTT256)) {
        const int width = map->screenWidth, height = map->screenHeight;
        const unsigned bits = tiles->pixelFmt == GX_TEXFMT_PLTT16 ? 4 : 8;
        const unsigned colors = 1u << bits;
        const u16 *entries = (const u16 *)map->rawData;
        const u16 *pal = palette->pRawData;
        const u8 *texels = tiles->pRawData;
        dst->pixels = calloc((size_t)width * height, sizeof(*dst->pixels));
        if (dst->pixels) {
            dst->width = width;
            dst->height = height;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const unsigned cell = (y / 8) * (width / 8) + x / 8;
                    if ((cell + 1) * sizeof(*entries) > map->szByte) continue;
                    const unsigned entry = entries[cell];
                    const unsigned col = (x & 7) ^ ((entry & 0x400u) ? 7u : 0u);
                    const unsigned row = (y & 7) ^ ((entry & 0x800u) ? 7u : 0u);
                    const unsigned bit = (((entry & 1023u) * 64 + row * 8 + col) * bits);
                    if (bit / 8 >= tiles->szByte) continue;
                    const unsigned index = (texels[bit / 8] >> (bit & 7)) & (colors - 1);
                    const unsigned color = (entry >> 12) * colors + index;
                    if (index && (color + 1) * sizeof(*pal) <= palette->szByte)
                        dst->pixels[y * width + x] = TitleColor(pal[color]);
                }
            }
        }
    }
    if (paletteFile) Heap_Free(paletteFile);
    if (tilesFile) Heap_Free(tilesFile);
    if (mapFile) Heap_Free(mapFile);
    return dst->pixels != NULL;
}

static int TitleLoadPrompt(VitanumTitleImage *dst, const Window *window)
{
    if (!window || !window->pixels || !window->width || window->height < 2) return FALSE;
    const int width = window->width * 8;
    const int height = 16;
    dst->pixels = calloc((size_t)width * height, sizeof(*dst->pixels));
    if (!dst->pixels) return FALSE;
    dst->width = width;
    dst->height = height;
    const u8 *glyphs = window->pixels;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int offset = ((y / 8) * window->width + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2;
            if ((glyphs[offset] >> ((x & 1) * 4)) & 15)
                dst->pixels[y * width + x] = 0xffe5ebf5u;
        }
    }
    return TRUE;
}

void Vitanum_ClearPressStartArt(void)
{
    free(sTitleArt.logo.pixels);
    free(sTitleArt.prompt.pixels);
    free(sTitleArt.copyright.pixels);
    sTitleArt = (VitanumTitleArt){0};
}

int Vitanum_LoadPressStartArt(const void *promptWindow)
{
    Vitanum_ClearPressStartArt();
    NARC *narc = NARC_ctor(NARC_INDEX_DEMO__TITLE__TITLEDEMO, HEAP_ID_DISTORTION_WORLD_WARP);
    if (!narc) return FALSE;
    const int loaded = TitleLoadTiles(&sTitleArt.logo, narc, logo_NSCR, logo_NCGR, logo_NCLR)
        && TitleLoadTiles(&sTitleArt.copyright, narc, copyright_NSCR, copyright_NCGR, copyright_NCLR)
        && TitleLoadPrompt(&sTitleArt.prompt, promptWindow);
    NARC_dtor(narc);
    if (!loaded) {
        Vitanum_ClearPressStartArt();
        return FALSE;
    }
    sTitleArt.revision = ++sTitleRevision;
    return TRUE;
}

const VitanumTitleArt *Vitanum_GetPressStartArt(void)
{
    return &sTitleArt;
}
