#include "town_map_view.h"
#include "res/graphics/yes_no_touch_menu/yes_no_touch_menu.naix"
#include "res/graphics/town_map/town_map_graphics.naix"

static uint32_t sTownPanel[TOWN_MAP_PANEL_W * TOWN_MAP_PANEL_H];
static uint32_t sTownButtons[2][48 * 32];
static uint32_t sTownCursor[16 * 16];
static VitanumTownMapFrame sTownMapFrame = {.pixels = sTownPanel};

const VitanumTownMapFrame *Vitanum_TownMapFrame(void) { return &sTownMapFrame; }

static void TownFill(int x, int y, int w, int h, uint32_t color)
{
    for (int row = y; row < y + h; ++row) {
        uint32_t *line = sTownPanel + (TOWN_MAP_PANEL_H - 1 - row) * TOWN_MAP_PANEL_W;
        for (int col = x; col < x + w; ++col) line[col] = color;
    }
}

static int TownGlyphWidth(charcode_t code)
{
    const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, code);
    return glyph ? glyph->width : 0;
}

static int TownTextWidth(const charcode_t *text, unsigned count)
{
    int width = 0;
    for (unsigned i = 0; i < count; ++i) width += TownGlyphWidth(text[i]);
    return width;
}

static void TownText(const charcode_t *text, unsigned count, int x, int y, int scale, uint32_t shadow)
{
    const uint32_t ink = abgr(39, 56, 55);
    for (unsigned n = 0; n < count; ++n) {
        const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, text[n]);
        if (!glyph) continue;
        if (x + glyph->width * scale > TOWN_MAP_PANEL_W - 8) break;
        for (int row = 0; row < glyph->height; ++row) {
            if (y + (row + 1) * scale > TOWN_MAP_PANEL_H) break;
            for (int col = 0; col < glyph->width; ++col) {
                const unsigned pixel = tiled(glyph->gfx, 2, col, row);
                if (pixel) TownFill(x + col * scale, y + row * scale, scale, scale, pixel == 1 ? ink : shadow);
            }
        }
        x += glyph->width * scale;
    }
}

static void TownCenter(const charcode_t *text, unsigned count, int y, uint32_t shadow)
{
    const int width = TownTextWidth(text, count);
    const int scale = width * 3 <= TOWN_MAP_PANEL_W - 24 ? 3 : 2;
    int x = (TOWN_MAP_PANEL_W - width * scale) / 2;
    TownText(text, count, x < 10 ? 10 : x, y, scale, shadow);
}

static unsigned TownAscii(const char *ascii, charcode_t *text)
{
    unsigned n = 0;
    for (; *ascii; ++ascii) {
        if (*ascii >= 'A' && *ascii <= 'Z') text[n++] = CHAR_A + *ascii - 'A';
        else if (*ascii >= 'a' && *ascii <= 'z') text[n++] = CHAR_a + *ascii - 'a';
        else text[n++] = *ascii == '?' ? CHAR_QUESTION : CHAR_SPACE;
    }
    return n;
}

static void TownCaption(const char *ascii, int x, int y, uint32_t shadow)
{
    charcode_t text[32];
    const unsigned n = TownAscii(ascii, text);
    if (x < 0) TownCenter(text, n, y, shadow);
    else TownText(text, n, x, y, 3, shadow);
}

static void TownWrap(const charcode_t *text, unsigned count, int x, int y, int width, int bottom, uint32_t shadow)
{
    unsigned start = 0;
    while (start < count && y + 23 < bottom) {
        while (start < count && (text[start] == CHAR_SPACE || text[start] == CHAR_CR)) ++start;
        unsigned end = start, split = start;
        int pixels = 0;
        while (end < count) {
            const charcode_t code = text[end];
            if (code == CHAR_SPACE || code == CHAR_CR) split = end;
            pixels += TownGlyphWidth(code == CHAR_CR ? CHAR_SPACE : code) * 2;
            if (pixels > width) break;
            ++end;
        }
        if (end < count && split > start) end = split;
        if (end == start) break;
        charcode_t line[128];
        unsigned span = end - start;
        if (span > 128) span = 128;
        for (unsigned i = 0; i < span; ++i) line[i] = text[start+i] == CHAR_CR ? CHAR_SPACE : text[start+i];
        TownText(line, span, x, y, 2, shadow);
        y += 25;
        start = end;
    }
}

static void TownDrawYesNoArt(enum HeapID heap)
{
    if (sTownButtons[0][16 * 48 + 24]) return;
    NARC *archive = NARC_ctor(NARC_INDEX_GRAPHIC__TOUCH_SUBWINDOW, heap);
    NNSG2dCharacterData *tiles;
    NNSG2dPaletteData *palette;
    void *charFile = Graphics_GetCharDataFromOpenNARC(archive, yes_no_button_tiles_NCGR_lz, TRUE, &tiles, heap);
    void *paletteFile = Graphics_GetPlttDataFromOpenNARC(archive, yes_no_button_tiles_NCLR, &palette, heap);
    for (unsigned i = 0; i < 2; ++i) {
        NNSG2dScreenData *screen;
        void *screenFile = Graphics_GetScrnDataFromOpenNARC(archive, yes_button_NSCR_lz + i, TRUE, &screen, heap);
        const u16 *map = (const u16 *)screen->rawData;
        for (int y = 0; y < 32; ++y) for (int x = 0; x < 48; ++x) {
            const u16 tile = map[y/8*6 + x/8];
            const unsigned tx = tile & 0x400 ? 7-(x&7) : (x&7);
            const unsigned ty = tile & 0x800 ? 7-(y&7) : (y&7);
            const unsigned index = tiled((const u8 *)tiles->pRawData + (tile & 1023)*32, 1, tx, ty);
            if (index) sTownButtons[i][y*48 + x] = rgba15(((const u16 *)palette->pRawData)[i*16 + index]);
        }
        Heap_Free(screenFile);
    }
    Heap_Free(paletteFile);
    Heap_Free(charFile);
    NARC_dtor(archive);
}

void Vitanum_ClearTownMap(void) { sTownMapFrame.state = 0; }

void Vitanum_SetTownMapCursor(int x, int y)
{
    sTownMapFrame.cursorX = x;
    sTownMapFrame.cursorY = y;
}

static void TownLoadDefaultCursor(enum HeapID heap)
{
    if (sTownMapFrame.cursor) return;
    NARC *archive = NARC_ctor(NARC_INDEX_GRAPHIC__TMAP_GRA, heap);
    NNSG2dCharacterData *chars;
    NNSG2dPaletteData *palette;
    void *charFile = Graphics_GetCharDataFromOpenNARC(archive, cursor_NCGR, FALSE, &chars, heap);
    void *paletteFile = Graphics_GetPlttDataFromOpenNARC(archive, top_screen_sprites_NCLR, &palette, heap);
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) {
        const unsigned index = tiled(chars->pRawData, 2, x, y);
        if (index) sTownCursor[(15-y)*16+x] = rgba15(((const u16 *)palette->pRawData)[index]);
    }
    Heap_Free(paletteFile);
    Heap_Free(charFile);
    NARC_dtor(archive);
    sTownMapFrame.cursor = sTownCursor;
}

void Vitanum_PaintTownMap(unsigned state, const NNSG2dScreenData *zoomTiles,
    unsigned zoomFrame, const String *header, const String *name, const String *description, enum HeapID heap)
{
    const u16 *mainPalette = (const u16 *)(uintptr_t)HW_BG_PLTT;
    const u16 *subPalette = (const u16 *)(uintptr_t)HW_DB_BG_PLTT;
    const uint32_t paper = rgba15(subPalette[2*16+1]);
    const uint32_t frame = rgba15(mainPalette[1]);
    const uint32_t gold = rgba15(mainPalette[2]);
    const uint32_t goldShadow = abgr(217, 154, 32);
    const uint32_t shadow = abgr(157, 193, 171);
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    if (state & TOWN_VITA_ZOOM) TownLoadDefaultCursor(heap);
    TownFill(0, 0, TOWN_MAP_PANEL_W, TOWN_MAP_PANEL_H, paper);
    TownFill(0, 0, TOWN_MAP_PANEL_W, 3, frame);
    TownFill(0, 0, 4, TOWN_MAP_FOOTER_Y, frame);
    TownFill(TOWN_MAP_PANEL_W - 13, 0, 13, TOWN_MAP_FOOTER_Y, frame);
    TownFill(4, 3, TOWN_MAP_PANEL_W - 17, 12, rgba15(subPalette[2*16+6]));
    TownFill(4, 15, TOWN_MAP_PANEL_W - 17, 15, rgba15(subPalette[2*16+4]));
    TownFill(4, 81, TOWN_MAP_PANEL_W - 17, 57, gold);
    TownFill(0, TOWN_MAP_FOOTER_Y, TOWN_MAP_PANEL_W, 49, gold);
    if (header) TownCenter(String_GetData(header), String_Length(header), 26, shadow);
    if (name) TownCenter(String_GetData(name), String_Length(name), 86, goldShadow);

    if (state & TOWN_VITA_CONFIRM) {
        TownDrawYesNoArt(heap);
        TownFill(18, 174, 234, 147, abgr(36, 39, 38));
        TownFill(22, 180, 226, 135, abgr(117, 94, 77));
        TownFill(30, 180, 210, 135, abgr(213, 213, 213));
        charcode_t text[64];
        unsigned size = TownAscii("Fly to ", text);
        if (name) {
            const unsigned length = String_Length(name);
            memcpy(text + size, String_GetData(name), length * sizeof(*text));
            size += length;
        }
        text[size++] = CHAR_QUESTION;
        TownWrap(text, size, 44, 194, 182, 316, abgr(180, 178, 179));
        for (unsigned i = 0; i < 2; ++i) {
            const int x = (i ? TOWN_MAP_NO_X : TOWN_MAP_CONFIRM_X) + 5 - TOWN_MAP_PANEL_X;
            for (int y = 0; y < 64; ++y) for (int col = 0; col < 96; ++col) {
                const uint32_t color = sTownButtons[i][(y/2)*48 + col/2];
                if (color) TownFill(x + col, 357 + y, 1, 1, color);
            }
        }
        TownCaption("B  No", 150, 495, goldShadow);
    } else {
        if (description) TownWrap(String_GetData(description), String_Length(description), 16, 144, 230, 393, shadow);
        if (state & TOWN_VITA_ELIGIBLE) TownCaption("A  Fly", -1, state & TOWN_VITA_FLY ? 410 : 354, shadow);
        else if (state & TOWN_VITA_LOCKED) TownCaption("Not visited", -1, 410, shadow);
        if (!(state & (TOWN_VITA_WALL | TOWN_VITA_FLY))) {
            const u16 *map = (const u16 *)zoomTiles->rawData;
            const u8 *tiles = Bg_GetCharPtr(BG_LAYER_SUB_1);
            const unsigned stride = zoomTiles->screenWidth / 8;
            const uint32_t land = rgba15(subPalette[2*16+4]);
            for (int y = 0; y < 93; ++y) for (int x = 0; x < 87; ++x) {
                const unsigned sx = x*48/87, sy = 3+y*51/93;
                const u16 entry = map[sy/8*stride + zoomFrame*6 + sx/8];
                const uint32_t color = fieldTile(tiles, subPalette, entry, sx&7, sy&7);
                if (color && color != land && color != paper) TownFill(21 + x, 396 + y, 1, 1, color);
            }
            TownCaption(state & TOWN_VITA_ZOOM ? "Overview" : "Zoom", 120, 414, shadow);
        }
        TownCaption("B  Back", 143, 495, goldShadow);
    }
    sTownMapFrame.state = state;
    ++sTownMapFrame.revision;
}
