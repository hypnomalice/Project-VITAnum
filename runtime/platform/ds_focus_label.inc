#include "ds_focus.h"

const uint32_t *Vitanum_FocusLabelPixels(int mode)
{
    static uint32_t images[3][VITANUM_FOCUS_LABEL_W * VITANUM_FOCUS_LABEL_H];
    static BOOL painted[3];
    const int width = VITANUM_FOCUS_LABEL_W, height = VITANUM_FOCUS_LABEL_H;
    uint32_t *pixels = images[mode];
    if (painted[mode]) return pixels;
    // Native system glyphs on a crisp, padded Platinum-styled button in the side margin.
    for (int y = 1; y < height - 1; ++y) {
        const int inset = y == 1 || y == height - 2 ? 4 : y == 2 || y == height - 3 ? 2 : 1;
        for (int x = inset; x < width - inset; ++x) {
            const bool outer = x == inset || x == width - inset - 1 || y == 1 || y == height - 2;
            const bool bevel = x == inset + 1 || x == width - inset - 2 || y == 2 || y == height - 3;
            pixels[y * width + x] = outer ? abgr(32, 40, 38)
                : bevel ? abgr(138, 154, 130)
                : abgr(92, 108, 90);
        }
    }
    static const charcode_t words[][2][7] = {
        {{CHAR_V, CHAR_i, CHAR_e, CHAR_w}, {CHAR_L, CHAR_PLUS, CHAR_R}},
        {{CHAR_B, CHAR_a, CHAR_c, CHAR_k}, {CHAR_L, CHAR_PLUS, CHAR_R}},
        {{CHAR_B, CHAR_l, CHAR_o, CHAR_w}, {CHAR_H, CHAR_o, CHAR_l, CHAR_d, CHAR_SPACE, CHAR_R}},
    };
    static const unsigned lengths[][2] = {{4,3}, {4,3}, {4,6}};
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    for (unsigned row = 0; row < 2; ++row) {
        const charcode_t *text = words[mode][row];
        const unsigned count = lengths[mode][row];
        int x = (width - measureCharsFont(FONT_SYSTEM, text, count, 1)) / 2;
        const int topY = height - 5 - (int)row * 13;
        for (unsigned i = 0; i < count; ++i) {
            const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, text[i]);
            for (int y = 0; y < glyph->height && y < 13; ++y) {
                const int py = topY - y;
                if (py < 3 || py >= height - 3) continue;
                for (int col = 0; col < glyph->width && x + col < width - 2; ++col) {
                    if (x + col < 2) continue;
                    const unsigned pixel = tiled(glyph->gfx, 2, col, y);
                    if (pixel) pixels[py * width + x + col] =
                        pixel == 1 ? abgr(252, 250, 232) : abgr(34, 42, 38);
                }
            }
            x += glyph->width;
        }
    }
    painted[mode] = TRUE;
    return pixels;
}
