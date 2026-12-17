#include "arcade_view.h"

const uint32_t *Vitanum_ArcadeLabelPixels(void)
{
    static uint32_t pixels[VITANUM_ARCADE_LABEL_W * VITANUM_ARCADE_LABEL_H];
    static BOOL loaded;
    if (loaded) return pixels;

    const charcode_t text[] = {CHAR_S, CHAR_T, CHAR_O, CHAR_P};
    const unsigned count = sizeof(text) / sizeof(text[0]);
    int x = (VITANUM_ARCADE_LABEL_W - measureCharsFont(FONT_SYSTEM, text, count, 1)) / 2;
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    for (unsigned i = 0; i < count; ++i) {
        const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, text[i]);
        for (int y = 0; y < glyph->height && y < VITANUM_ARCADE_LABEL_H; ++y) {
            for (int col = 0; col < glyph->width && x + col < VITANUM_ARCADE_LABEL_W; ++col) {
                const unsigned pixel = tiled(glyph->gfx, 2, col, y);
                if (pixel) pixels[(VITANUM_ARCADE_LABEL_H - 1 - y) * VITANUM_ARCADE_LABEL_W + x + col] =
                    pixel == 1 ? abgr(255, 242, 206) : abgr(38, 13, 10);
            }
        }
        x += glyph->width;
    }
    loaded = TRUE;
    return pixels;
}
