/* Authentic Gen 4 Pokémon Platinum Boot & First-Time Setup Screen (480x272 -> 960x544)
 * Shown immediately after VitaGL init (<100ms) while first-boot ROM verification,
 * asset preparation, NARC prewarming, and Cg shader compilation run. */

#include <math.h>
#include <stdio.h>
#include <string.h>

static bool sBootVglReady = false;
static bool sBootScreenActive = false;
static bool sBootIsFirstRun = false;
static GLuint sBootScreenTex = 0;
static uint32_t *sBootScreenBuf = nullptr;
static unsigned sBootSpinStep = 0;
static u64 sBootLastDrawTick = 0;
static int sBootLastPct = -1;

static constexpr int BOOT_W = 480;
static constexpr int BOOT_H = 272;

static inline uint32_t bootAbgr(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

static inline void bootPut(int x, int y, uint32_t col) {
    if (x >= 0 && x < BOOT_W && y >= 0 && y < BOOT_H) {
        sBootScreenBuf[y * BOOT_W + x] = col;
    }
}

static inline void bootBlend(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || x >= BOOT_W || y < 0 || y >= BOOT_H || a == 0) return;
    uint32_t dst = sBootScreenBuf[y * BOOT_W + x];
    uint8_t dr = (uint8_t)(dst & 0xFF);
    uint8_t dg = (uint8_t)((dst >> 8) & 0xFF);
    uint8_t db = (uint8_t)((dst >> 16) & 0xFF);
    unsigned inv = 255u - a;
    uint8_t nr = (uint8_t)((r * a + dr * inv) / 255u);
    uint8_t ng = (uint8_t)((g * a + dg * inv) / 255u);
    uint8_t nb = (uint8_t)((b * a + db * inv) / 255u);
    sBootScreenBuf[y * BOOT_W + x] = bootAbgr(nr, ng, nb, 255);
}

static void bootFillRect(int x, int y, int w, int h, uint32_t col) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > BOOT_W ? BOOT_W : x + w;
    int y1 = y + h > BOOT_H ? BOOT_H : y + h;
    for (int py = y0; py < y1; ++py) {
        uint32_t *row = sBootScreenBuf + py * BOOT_W;
        for (int px = x0; px < x1; ++px) row[px] = col;
    }
}

/* Crisp 5x7 pixel font (ASCII 32..126 + 0xE9 = 'é') for pre-ROM boot rendering */
static const uint8_t *bootGlyph5x7(unsigned char ch) {
    static const uint8_t kBlank[7] = {0,0,0,0,0,0,0};
    static const uint8_t kEAcute[7] = {0x02,0x04,0x0E,0x11,0x1F,0x10,0x0E}; /* é */
    if (ch == 0xE9) return kEAcute;
    static const uint8_t kFont[95][7] = {
        {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
        {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, /* ! */
        {0x0A,0x0A,0x00,0x00,0x00,0x00,0x00}, /* " */
        {0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00}, /* # */
        {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, /* $ */
        {0x18,0x19,0x02,0x04,0x08,0x13,0x03}, /* % */
        {0x08,0x14,0x14,0x08,0x15,0x12,0x0D}, /* & */
        {0x04,0x04,0x08,0x00,0x00,0x00,0x00}, /* ' */
        {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, /* ( */
        {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, /* ) */
        {0x00,0x0A,0x04,0x1F,0x04,0x0A,0x00}, /* * */
        {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, /* + */
        {0x00,0x00,0x00,0x00,0x04,0x04,0x08}, /* , */
        {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, /* - */
        {0x00,0x00,0x00,0x00,0x00,0x06,0x06}, /* . */
        {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, /* / */
        {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, /* 0 */
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
        {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, /* 2 */
        {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E}, /* 3 */
        {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, /* 4 */
        {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, /* 5 */
        {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, /* 6 */
        {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, /* 7 */
        {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 8 */
        {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, /* 9 */
        {0x00,0x06,0x06,0x00,0x06,0x06,0x00}, /* : */
        {0x00,0x04,0x04,0x00,0x04,0x04,0x08}, /* ; */
        {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, /* < */
        {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}, /* = */
        {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, /* > */
        {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* ? */
        {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}, /* @ */
        {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
        {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* B */
        {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* C */
        {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, /* D */
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* E */
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
        {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* G */
        {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
        {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
        {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}, /* J */
        {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* K */
        {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* L */
        {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
        {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, /* N */
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
        {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
        {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* Q */
        {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* R */
        {0x0E,0x11,0x10,0x0E,0x01,0x11,0x0E}, /* S */
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
        {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
        {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
        {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* W */
        {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
        {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
        {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, /* Z */
        {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}, /* [ */
        {0x10,0x10,0x08,0x04,0x02,0x01,0x01}, /* \ */
        {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}, /* ] */
        {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}, /* ^ */
        {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}, /* _ */
        {0x08,0x04,0x02,0x00,0x00,0x00,0x00}, /* ` */
        {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F}, /* a */
        {0x10,0x10,0x1E,0x11,0x11,0x11,0x1E}, /* b */
        {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E}, /* c */
        {0x01,0x01,0x0F,0x11,0x11,0x11,0x0F}, /* d */
        {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E}, /* e */
        {0x06,0x08,0x1C,0x08,0x08,0x08,0x08}, /* f */
        {0x00,0x00,0x0F,0x11,0x0F,0x01,0x0E}, /* g */
        {0x10,0x10,0x1E,0x11,0x11,0x11,0x11}, /* h */
        {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E}, /* i */
        {0x02,0x00,0x06,0x02,0x02,0x12,0x0C}, /* j */
        {0x10,0x10,0x12,0x14,0x18,0x14,0x12}, /* k */
        {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E}, /* l */
        {0x00,0x00,0x1A,0x15,0x15,0x15,0x15}, /* m */
        {0x00,0x00,0x1E,0x11,0x11,0x11,0x11}, /* n */
        {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}, /* o */
        {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10}, /* p */
        {0x00,0x00,0x0F,0x11,0x0F,0x01,0x01}, /* q */
        {0x00,0x00,0x16,0x19,0x10,0x10,0x10}, /* r */
        {0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E}, /* s */
        {0x08,0x08,0x1C,0x08,0x08,0x09,0x06}, /* t */
        {0x00,0x00,0x11,0x11,0x11,0x11,0x0F}, /* u */
        {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}, /* v */
        {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}, /* w */
        {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}, /* x */
        {0x00,0x00,0x11,0x11,0x0F,0x01,0x0E}, /* y */
        {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F}, /* z */
        {0x02,0x04,0x04,0x08,0x04,0x04,0x02}, /* { */
        {0x04,0x04,0x04,0x04,0x04,0x04,0x04}, /* | */
        {0x08,0x04,0x04,0x02,0x04,0x04,0x08}, /* } */
        {0x00,0x08,0x15,0x02,0x00,0x00,0x00}, /* ~ */
    };
    if (ch >= 32 && ch <= 126) return kFont[ch - 32];
    return kBlank;
}

static int bootMeasureText(const char *s, int scale) {
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) ++n;
    return n > 0 ? (n * 6 - 1) * scale : 0;
}

static void bootDrawText(int x, int y, const char *s, int scale, uint32_t fg, uint32_t shadow) {
    int cx = x;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        const uint8_t *g = bootGlyph5x7(*p);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = g[row];
            if (!bits) continue;
            for (int col = 0; col < 5; ++col) {
                if (!(bits & (0x10u >> col))) continue;
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sx = 0; sx < scale; ++sx) {
                        if (shadow) bootPut(cx + col * scale + sx + scale, y + row * scale + sy + scale, shadow);
                    }
                }
            }
        }
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = g[row];
            if (!bits) continue;
            for (int col = 0; col < 5; ++col) {
                if (!(bits & (0x10u >> col))) continue;
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sx = 0; sx < scale; ++sx) {
                        bootPut(cx + col * scale + sx, y + row * scale + sy, fg);
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

static void bootDrawWatermarkPokeball(int cx, int cy, int r) {
    int r2 = r * r;
    int innerR2 = (r * 35 / 100) * (r * 35 / 100);
    int btnR2 = (r * 19 / 100) * (r * 19 / 100);
    int bandH = r / 8;
    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 > r2) continue;
            bool inRing = (d2 > innerR2) && (dy < -bandH || dy > bandH);
            bool inBtn = (d2 <= btnR2);
            if (inRing || inBtn) {
                bootBlend(cx + dx, cy + dy, 0x70, 0x94, 0xB8, 22);
            }
        }
    }
}

static void bootDrawPokeball(int cx, int cy, int r, unsigned spinStep) {
    int rOut2 = r * r;
    int rIn = r - 2;
    int rIn2 = rIn * rIn;
    int rHub = r * 32 / 100;
    int rHub2 = rHub * rHub;
    int rBtn = r * 18 / 100;
    int rBtn2 = rBtn * rBtn;

    /* Subtle drop shadow beneath the Poké Ball */
    for (int dy = -3; dy <= 4; ++dy) {
        for (int dx = -r + 3; dx <= r - 3; ++dx) {
            float nx = (float)dx / (float)(r - 3);
            float ny = (float)dy / 4.0f;
            if (nx * nx + ny * ny <= 1.0f) {
                bootBlend(cx + dx, cy + r + 3 + dy, 0x06, 0x0A, 0x12, 95);
            }
        }
    }

    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 > rOut2) continue;
            uint32_t col;
            if (d2 > rIn2 || (dy >= -2 && dy <= 2) || (d2 <= rHub2 && d2 > rBtn2)) {
                col = bootAbgr(0x20, 0x26, 0x30);
            } else if (d2 <= rBtn2) {
                /* Gentle pulse on center button */
                bool pulse = ((spinStep / 2) & 1u) != 0;
                if (dx <= 0 && dy <= 0)
                    col = pulse ? bootAbgr(0xE8, 0xFC, 0xFF) : bootAbgr(0xFF, 0xFF, 0xFF);
                else
                    col = pulse ? bootAbgr(0xA8, 0xE0, 0xF8) : bootAbgr(0xD4, 0xDC, 0xE6);
            } else if (dy < -2) {
                /* Top red dome with authentic Gen 4 cel shading */
                int hiDx = dx + r / 3, hiDy = dy + r / 2;
                if (hiDx * hiDx + hiDy * hiDy <= (r / 4) * (r / 4)) {
                    col = bootAbgr(0xFC, 0xA8, 0x98);
                } else if (dx + dy > r / 2) {
                    col = bootAbgr(0xB4, 0x20, 0x20);
                } else {
                    col = bootAbgr(0xE4, 0x34, 0x30);
                }
            } else {
                /* Bottom white dome with cool grey shadow */
                if (dx + dy > r / 2) {
                    col = bootAbgr(0xC0, 0xC8, 0xD4);
                } else {
                    col = bootAbgr(0xF6, 0xF8, 0xFA);
                }
            }
            bootPut(cx + dx, cy + dy, col);
        }
    }

    /* Classic 8-dot Platinum wait-dial orbiting around the Poké Ball */
    const float kPi2 = 6.2831853f;
    for (int i = 0; i < 8; ++i) {
        float ang = (float)i * (kPi2 / 8.0f) - 1.5707963f;
        int dotX = cx + (int)lroundf(cosf(ang) * (float)(r + 12));
        int dotY = cy + (int)lroundf(sinf(ang) * (float)(r + 12));
        int dist = (i - (int)(spinStep & 7u) + 8) & 7;
        uint8_t cr, cg, cb;
        int rad = 2;
        if (dist == 0) {
            cr = 0xF0; cg = 0xFC; cb = 0xFF; rad = 3;
        } else if (dist == 7) {
            cr = 0x88; cg = 0xD0; cb = 0xF0; rad = 2;
        } else if (dist == 6) {
            cr = 0x58; cg = 0x94; cb = 0xBC; rad = 2;
        } else {
            cr = 0x38; cg = 0x52; cb = 0x70; rad = 2;
        }
        for (int dy = -rad; dy <= rad; ++dy) {
            for (int dx = -rad; dx <= rad; ++dx) {
                if (dx * dx + dy * dy <= rad * rad) {
                    bootPut(dotX + dx, dotY + dy, bootAbgr(cr, cg, cb));
                }
            }
        }
    }
}

static void bootDrawPlatinumDialogueBox(int x, int y, int w, int h) {
    const uint32_t darkOuter = bootAbgr(0x28, 0x30, 0x38);
    const uint32_t bevelHi   = bootAbgr(0x88, 0xAC, 0xCC);
    const uint32_t bevelMid  = bootAbgr(0x5C, 0x7A, 0x9C);
    const uint32_t bevelLo   = bootAbgr(0x3C, 0x52, 0x6C);
    const uint32_t innerRim  = bootAbgr(0xD4, 0xDC, 0xE4);
    const uint32_t cream     = bootAbgr(0xF8, 0xF8, 0xFA);

    /* Outer rounded frame */
    bootFillRect(x + 2, y, w - 4, h, darkOuter);
    bootFillRect(x, y + 2, w, h - 4, darkOuter);
    bootFillRect(x + 1, y + 1, w - 2, h - 2, darkOuter);

    /* Steel-blue Platinum Gen 4 bevel */
    bootFillRect(x + 2, y + 2, w - 4, h - 4, bevelMid);
    bootFillRect(x + 3, y + 2, w - 6, 2, bevelHi);
    bootFillRect(x + 2, y + 3, 2, h - 6, bevelHi);
    bootFillRect(x + 3, y + h - 4, w - 6, 2, bevelLo);
    bootFillRect(x + w - 4, y + 3, 2, h - 6, bevelLo);

    /* Subtle dark separator + cream interior */
    bootFillRect(x + 6, y + 6, w - 12, h - 12, darkOuter);
    bootFillRect(x + 7, y + 7, w - 14, h - 14, cream);
    bootFillRect(x + 7, y + 7, w - 14, 1, innerRim);
    bootFillRect(x + 7, y + h - 9, w - 14, 2, innerRim);

    /* Classic Platinum dialogue box corner accents */
    bootFillRect(x + 3, y + 3, 3, 3, bootAbgr(0xB8, 0xD8, 0xF0));
    bootFillRect(x + w - 6, y + 3, 3, 3, bootAbgr(0xB8, 0xD8, 0xF0));
    bootFillRect(x + 3, y + h - 6, 3, 3, bootAbgr(0x70, 0x94, 0xB8));
    bootFillRect(x + w - 6, y + h - 6, 3, 3, bootAbgr(0x70, 0x94, 0xB8));
}

static void bootRenderFrame(int pct, const char *status, const char *subNote) {
    if (!sBootScreenBuf) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    /* 1. Sinnoh slate-indigo vertical gradient + diagonal Platinum diamond lattice */
    for (int y = 0; y < BOOT_H; ++y) {
        uint8_t br = (uint8_t)(0x22 - (y * 0x10) / BOOT_H);
        uint8_t bg = (uint8_t)(0x32 - (y * 0x14) / BOOT_H);
        uint8_t bb = (uint8_t)(0x4A - (y * 0x1A) / BOOT_H);
        uint32_t baseCol = bootAbgr(br, bg, bb);
        uint32_t gridCol = bootAbgr((uint8_t)(br + 8), (uint8_t)(bg + 10), (uint8_t)(bb + 14));
        uint32_t *row = sBootScreenBuf + y * BOOT_W;
        for (int x = 0; x < BOOT_W; ++x) {
            bool diag = (((x + y) & 15) == 0) || (((x - y + 512) & 15) == 0);
            row[x] = diag ? gridCol : baseCol;
        }
    }

    /* Faint Trainer-Card style oversized Poké Ball watermarks */
    bootDrawWatermarkPokeball(424, 118, 66);
    bootDrawWatermarkPokeball(52, 134, 54);

    /* 2. Top Platinum header bar */
    bootFillRect(0, 0, BOOT_W, 34, bootAbgr(0x28, 0x3B, 0x56));
    bootFillRect(0, 32, BOOT_W, 2, bootAbgr(0x78, 0xA8, 0xD0));
    bootFillRect(0, 34, BOOT_W, 2, bootAbgr(0x10, 0x18, 0x24));

    const char *title = "POK\xE9MON PLATINUM";
    int tw = bootMeasureText(title, 2);
    bootDrawText((BOOT_W - tw) / 2, 10, title, 2, bootAbgr(0xF8, 0xFC, 0xFF), bootAbgr(0x14, 0x20, 0x34));

    /* Subtle right badge */
    const char *sub = "VITAnum";
    int sw = bootMeasureText(sub, 1);
    bootDrawText(BOOT_W - sw - 12, 14, sub, 1, bootAbgr(0x98, 0xC4, 0xE4), bootAbgr(0x14, 0x20, 0x34));

    /* 3. Centerpiece animated Poké Ball + 8-dot Platinum wait-dial */
    bootDrawPokeball(BOOT_W / 2, 100, 22, sBootSpinStep);

    /* 4. Authentic Gen 4 Platinum Dialogue / Progress Box */
    bootDrawPlatinumDialogueBox(22, 162, BOOT_W - 44, 92);

    const uint32_t ink = bootAbgr(0x30, 0x38, 0x42);
    const uint32_t inkShad = bootAbgr(0xD4, 0xD8, 0xE0);
    const uint32_t subInk = bootAbgr(0x5C, 0x68, 0x78);

    if (status && *status) {
        bootDrawText(40, 178, status, 1, ink, inkShad);
    }

    /* Classic Platinum HP-bar styled progress capsule */
    const int bx = 40, by = 199, bw = 356, bh = 14;
    bootFillRect(bx + 1, by, bw - 2, bh, bootAbgr(0x34, 0x3C, 0x46));
    bootFillRect(bx, by + 1, bw, bh - 2, bootAbgr(0x34, 0x3C, 0x46));
    bootFillRect(bx + 2, by + 2, bw - 4, bh - 4, bootAbgr(0xDC, 0xE4, 0xE8));
    bootFillRect(bx + 2, by + 2, bw - 4, 2, bootAbgr(0xB8, 0xC4, 0xCE));

    int fillW = ((bw - 4) * pct) / 100;
    if (fillW > 0) {
        bootFillRect(bx + 2, by + 2, fillW, bh - 4, bootAbgr(0x28, 0xC8, 0x68));
        bootFillRect(bx + 2, by + 2, fillW, 3, bootAbgr(0x78, 0xF0, 0xA4));
        bootFillRect(bx + 2, by + bh - 4, fillW, 2, bootAbgr(0x18, 0x90, 0x4C));
    }

    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%3d%%", pct);
    bootDrawText(bx + bw + 8, by + 3, pctBuf, 1, ink, inkShad);

    const char *note = subNote ? subNote
        : (sBootIsFirstRun
            ? "First-time setup takes ~1 minute. Future launches will be fast!"
            : "Preparing display and Sinnoh region data...");
    bootDrawText(40, 224, note, 1, subInk, 0);
}

static void bootPresentNow() {
    if (!sBootVglReady || !sBootScreenBuf) return;
    if (!sBootScreenTex) {
        glGenTextures(1, &sBootScreenTex);
        glBindTexture(GL_TEXTURE_2D, sBootScreenTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, BOOT_W, BOOT_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, sBootScreenBuf);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, sBootScreenTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BOOT_W, BOOT_H, GL_RGBA, GL_UNSIGNED_BYTE, sBootScreenBuf);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, 960, 544);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    /* Flip V (1 -> 0) because sBootScreenBuf row 0 is top of screen */
    FastBlitBattleQuad(sBootScreenTex, 0, 0, 960, 544, 0.0f, 1.0f, 1.0f, 0.0f, false);
    vglSwapBuffers(GL_FALSE);
}

static void EnsureBootVitaGLInitialized() {
    if (sBootVglReady) return;
    vglSetDisplayBufferCount(3);
    vglInitExtended(0, 960, 544, 32 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_TRUE);
    {
        extern uint32_t vsync_interval;
        vsync_interval = 1;
    }
    vglSetupRuntimeShaderCompiler(SHARK_OPT_FAST, 0, 0, 0);
    vglSetSemanticBindingMode(VGL_MODE_GLOBAL);
    EnsureBattleUiProgram();
    sBootVglReady = true;
}

extern "C" void Vitanum_BootScreen_Init(int isFirstRun) {
    EnsureBootVitaGLInitialized();
    sBootIsFirstRun = (isFirstRun != 0);
    sBootScreenActive = true;
    sBootSpinStep = 0;
    sBootLastPct = -1;
    sBootLastDrawTick = 0;
    if (!sBootScreenBuf) {
        sBootScreenBuf = (uint32_t *)malloc((size_t)BOOT_W * (size_t)BOOT_H * sizeof(uint32_t));
    }
    const char *msg = sBootIsFirstRun
        ? "Verifying Pok\xE9mon Platinum ROM..."
        : "Loading Pok\xE9mon Platinum...";
    bootRenderFrame(sBootIsFirstRun ? 4 : 15, msg, nullptr);
    bootPresentNow();
    /* QA snapshot hook: when boot-preview.enabled exists, dump both first-boot and normal-boot frames */
    if (FILE *pf = fopen("boot-preview.enabled", "rb")) {
        fclose(pf);
        sBootIsFirstRun = true;
        sBootSpinStep = 3;
        bootRenderFrame(47, "Preparing Sinnoh region data... (160 / 341)", nullptr);
        if (FILE *out = fopen("boot-preview-first.rgba", "wb")) {
            fwrite(sBootScreenBuf, 1, (size_t)BOOT_W * (size_t)BOOT_H * 4u, out);
            fclose(out);
        }
        sBootIsFirstRun = false;
        sBootSpinStep = 6;
        bootRenderFrame(68, "Warming display shaders...", nullptr);
        if (FILE *out = fopen("boot-preview-normal.rgba", "wb")) {
            fwrite(sBootScreenBuf, 1, (size_t)BOOT_W * (size_t)BOOT_H * 4u, out);
            fclose(out);
        }
        sBootIsFirstRun = (isFirstRun != 0);
        if (FILE *done = fopen("boot-preview.done", "wb")) {
            fprintf(done, "done\n");
            fclose(done);
        }
    }
}

extern "C" void Vitanum_BootScreen_Update(int pct, const char *status, const char *subNote) {
    if (!sBootScreenActive || !sBootVglReady) return;
    sBootSpinStep++;
    sBootLastPct = pct;
    sBootLastDrawTick = SDL_GetPerformanceCounter();
    bootRenderFrame(pct, status, subNote);
    bootPresentNow();
}

extern "C" void Vitanum_BootScreen_OnExtractProgress(unsigned current, unsigned total) {
    if (!sBootScreenActive || !sBootVglReady || total == 0) return;
    u64 now = SDL_GetPerformanceCounter();
    u64 freq = SDL_GetPerformanceFrequency();
    /* Throttle redraws to ~15 FPS so SD card writes stay at full speed, always draw final item */
    if (current < total && sBootLastDrawTick != 0 && (now - sBootLastDrawTick) * 15 < freq) {
        return;
    }
    int pct = 15 + (int)((current * 65u) / total);
    char msg[96];
    snprintf(msg, sizeof(msg), "Preparing Sinnoh region data... (%u / %u)", current, total);
    Vitanum_BootScreen_Update(pct, msg, nullptr);
}

extern "C" void Vitanum_BootScreen_Shutdown(void) {
    if (!sBootScreenActive) return;
    sBootScreenActive = false;
    if (sBootScreenTex) {
        glDeleteTextures(1, &sBootScreenTex);
        sBootScreenTex = 0;
    }
    if (sBootScreenBuf) {
        free(sBootScreenBuf);
        sBootScreenBuf = nullptr;
    }
}
