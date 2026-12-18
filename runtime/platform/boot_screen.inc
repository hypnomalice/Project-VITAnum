/* Authentic Native-Asset Pokémon Platinum Boot & First-Time Setup Screen (480x272 -> 960x544)
 * Loads genuine unmodified assets directly from platinum/assets/ or platinum.nds (NitroFS):
 *   - graphic/pl_plist_gra.narc   : official Platinum blue scanline & Poké Ball subscreen BG
 *   - demo/title/titledemo.narc   : official Pokémon Platinum Version logo
 *   - graphic/pl_winframe.narc    : official standard_system 9-slice frame & 8-frame wait dial
 *   - graphic/pl_font.narc        : official in-game variable-width Platinum dialogue font & palette
 * Zero custom art or third-party fonts; all temporary buffers are freed on Shutdown(). */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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

static inline uint32_t bootRgb555(uint16_t c) {
    uint8_t r = (uint8_t)(((c & 31u) * 255u) / 31u);
    uint8_t g = (uint8_t)((((c >> 5) & 31u) * 255u) / 31u);
    uint8_t b = (uint8_t)((((c >> 10) & 31u) * 255u) / 31u);
    return bootAbgr(r, g, b, 255);
}

static inline uint16_t bootRd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t bootRd32(const uint8_t *p) {
    return (uint32_t)bootRd16(p) | ((uint32_t)bootRd16(p + 2) << 16);
}

static inline void bootPut(int x, int y, uint32_t col) {
    if (x >= 0 && x < BOOT_W && y >= 0 && y < BOOT_H) {
        sBootScreenBuf[y * BOOT_W + x] = col;
    }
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

/* ---------- Minimal NitroFS + NARC + Nitro 2D/Font Loader ---------- */

struct BootBuf {
    uint8_t *data = nullptr;
    size_t size = 0;
    void reset() { free(data); data = nullptr; size = 0; }
};

struct BootNativeAssets {
    bool loaded = false;
    uint32_t *bgBase = nullptr; /* Pre-composited 480x272 Platinum BG + official logo */
    /* Native Platinum dialogue font (pl_font.narc: font_message_NFGR + font_NCLR) */
    uint8_t *fontRaw = nullptr;
    size_t fontRawSize = 0;
    uint32_t fontDataOff = 0;
    uint32_t fontWidthOff = 0;
    uint32_t fontNumGlyphs = 0;
    uint8_t fontMaxH = 16;
    uint8_t fontTileW = 2;
    uint8_t fontTileH = 2;
    uint32_t fontGlyphBytes = 64;
    uint32_t fontPal[16] = {};
    bool hasFont = false;
    /* Native Platinum standard_system 9-slice frame (pl_winframe.narc: 0 & 24) */
    uint8_t *winTiles = nullptr;
    size_t winTilesSize = 0;
    uint32_t winPal[16] = {};
    bool hasWinFrame = false;
    /* Native Platinum 8-frame spinning wait dial (pl_winframe.narc: 23) */
    uint8_t *dialTiles = nullptr;
    size_t dialTilesSize = 0;
    bool hasWaitDial = false;

    void clear() {
        free(bgBase); bgBase = nullptr;
        free(fontRaw); fontRaw = nullptr; fontRawSize = 0;
        free(winTiles); winTiles = nullptr; winTilesSize = 0;
        free(dialTiles); dialTiles = nullptr; dialTilesSize = 0;
        loaded = false;
        hasFont = false;
        hasWinFrame = false;
        hasWaitDial = false;
    }
};

static BootNativeAssets sBootAssets;

static bool bootReadFileToBuf(const char *path, BootBuf *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long len = ftell(f);
    if (len <= 0 || len > 8 * 1024 * 1024) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }
    uint8_t *buf = (uint8_t *)malloc((size_t)len);
    if (!buf) { fclose(f); return false; }
    size_t got = fread(buf, 1, (size_t)len, f);
    fclose(f);
    if (got != (size_t)len) { free(buf); return false; }
    out->data = buf;
    out->size = (size_t)len;
    return true;
}

static bool bootStrCaseEqN(const char *a, const char *b, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    }
    return true;
}

/* Read a single NitroFS file directly from platinum.nds without extracting the whole ROM */
static bool bootReadFromNdsRom(const char *romPath, const char *relPath, BootBuf *out) {
    FILE *f = fopen(romPath, "rb");
    if (!f) return false;
    uint8_t hdr[0x60];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) { fclose(f); return false; }
    if (memcmp(hdr, "POKEMON PL", 10) != 0 || memcmp(hdr + 12, "CPU", 3) != 0) { fclose(f); return false; }
    uint32_t fntOff = bootRd32(hdr + 0x40), fntSz = bootRd32(hdr + 0x44);
    uint32_t fatOff = bootRd32(hdr + 0x48), fatSz = bootRd32(hdr + 0x4C);
    if (fntSz < 8 || fntSz > 2 * 1024 * 1024 || fatSz < 8 || fatSz > 2 * 1024 * 1024) { fclose(f); return false; }

    uint8_t *fnt = (uint8_t *)malloc(fntSz);
    if (!fnt) { fclose(f); return false; }
    if (fseek(f, (long)fntOff, SEEK_SET) != 0 || fread(fnt, 1, fntSz, f) != fntSz) {
        free(fnt); fclose(f); return false;
    }

    uint16_t dirCount = bootRd16(fnt + 6);
    uint16_t curDir = 0;
    const char *p = relPath;
    int foundFileId = -1;

    while (*p && curDir < dirCount) {
        const char *slash = strchr(p, '/');
        bool wantDir = (slash != nullptr);
        size_t segLen = wantDir ? (size_t)(slash - p) : strlen(p);
        uint32_t off = bootRd32(fnt + (size_t)curDir * 8u);
        uint16_t fid = bootRd16(fnt + (size_t)curDir * 8u + 4u);
        bool matched = false;
        while (off < fntSz) {
            uint8_t type = fnt[off++];
            if (type == 0) break;
            uint8_t nlen = type & 0x7Fu;
            if (off + nlen > fntSz) break;
            const char *name = (const char *)(fnt + off);
            off += nlen;
            if (type & 0x80u) {
                if (off + 2 > fntSz) break;
                uint16_t subDir = bootRd16(fnt + off);
                off += 2;
                if (wantDir && nlen == segLen && bootStrCaseEqN(name, p, segLen) && subDir >= 0xF000u) {
                    curDir = (uint16_t)(subDir - 0xF000u);
                    p = slash + 1;
                    matched = true;
                    break;
                }
            } else {
                if (!wantDir && nlen == segLen && bootStrCaseEqN(name, p, segLen)) {
                    foundFileId = (int)fid;
                    matched = true;
                    break;
                }
                fid++;
            }
        }
        if (!matched || foundFileId >= 0) break;
    }

    free(fnt);
    if (foundFileId < 0 || (uint32_t)(foundFileId * 8 + 8) > fatSz) { fclose(f); return false; }

    uint8_t fatEntry[8];
    if (fseek(f, (long)(fatOff + (uint32_t)foundFileId * 8u), SEEK_SET) != 0
        || fread(fatEntry, 1, 8, f) != 8) {
        fclose(f); return false;
    }
    uint32_t start = bootRd32(fatEntry);
    uint32_t end = bootRd32(fatEntry + 4);
    if (end <= start || (end - start) > 4 * 1024 * 1024) { fclose(f); return false; }

    size_t sz = (size_t)(end - start);
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (!buf) { fclose(f); return false; }
    if (fseek(f, (long)start, SEEK_SET) != 0 || fread(buf, 1, sz, f) != sz) {
        free(buf); fclose(f); return false;
    }
    fclose(f);
    out->data = buf;
    out->size = sz;
    return true;
}

/* Load a NARC from extracted assets first (instant), else directly from platinum.nds */
static bool bootLoadNarc(const char *canonicalPath, const char *altRomPath, BootBuf *out) {
    char diskPath[256];
    static const char *const kAssetRoots[] = { "platinum/assets", "ux0:data/VITAnum/platinum/assets" };
    for (int i = 0; i < 2; ++i) {
        snprintf(diskPath, sizeof(diskPath), "%s/%s", kAssetRoots[i], canonicalPath);
        if (bootReadFileToBuf(diskPath, out)) return true;
    }
    static const char *const kRomPaths[] = { "platinum.nds", "ux0:data/VITAnum/platinum.nds" };
    for (int i = 0; i < 2; ++i) {
        if (bootReadFromNdsRom(kRomPaths[i], canonicalPath, out)) return true;
        if (altRomPath && bootReadFromNdsRom(kRomPaths[i], altRomPath, out)) return true;
    }
    return false;
}

static bool bootNarcMember(const BootBuf &narc, uint32_t idx, const uint8_t **outPtr, size_t *outSize) {
    if (!narc.data || narc.size < 32 || memcmp(narc.data, "NARC", 4) != 0) return false;
    size_t btafOff = 16;
    if (memcmp(narc.data + btafOff, "BTAF", 4) != 0) return false;
    uint32_t btafSz = bootRd32(narc.data + btafOff + 4);
    uint32_t count = bootRd32(narc.data + btafOff + 8);
    if (idx >= count || btafOff + 12 + (size_t)(idx + 1) * 8u > narc.size) return false;
    uint32_t s = bootRd32(narc.data + btafOff + 12 + idx * 8u);
    uint32_t e = bootRd32(narc.data + btafOff + 16 + idx * 8u);
    size_t btnfOff = btafOff + btafSz;
    if (btnfOff + 8 > narc.size) return false;
    uint32_t btnfSz = bootRd32(narc.data + btnfOff + 4);
    size_t gmifOff = btnfOff + btnfSz;
    if (gmifOff + 8 > narc.size || memcmp(narc.data + gmifOff, "GMIF", 4) != 0) return false;
    size_t base = gmifOff + 8;
    if (e < s || base + e > narc.size) return false;
    *outPtr = narc.data + base + s;
    *outSize = (size_t)(e - s);
    return true;
}

static bool bootParseNclr(const uint8_t *p, size_t sz, uint32_t *outPal, size_t maxColors, size_t *outCount) {
    if (!p || sz < 40 || memcmp(p, "RLCN", 4) != 0 || memcmp(p + 16, "TTLP", 4) != 0) return false;
    uint32_t pSz = bootRd32(p + 16 + 16);
    uint32_t pOff = bootRd32(p + 16 + 20);
    size_t start = 16 + 8 + (size_t)pOff;
    if (start + pSz > sz) pSz = (start < sz) ? (uint32_t)(sz - start) : 0;
    size_t n = pSz / 2;
    if (n > maxColors) n = maxColors;
    for (size_t i = 0; i < n; ++i) {
        outPal[i] = bootRgb555(bootRd16(p + start + i * 2));
    }
    if (outCount) *outCount = n;
    return n > 0;
}

static bool bootParseNcgr(const uint8_t *p, size_t sz, uint32_t *outFmt, const uint8_t **outTiles, size_t *outBytes) {
    if (!p || sz < 48 || memcmp(p, "RGCN", 4) != 0 || memcmp(p + 16, "RAHC", 4) != 0) return false;
    uint32_t fmt = bootRd32(p + 16 + 12);
    uint32_t tSz = bootRd32(p + 16 + 24);
    uint32_t tOff = bootRd32(p + 16 + 28);
    size_t start = 16 + 8 + (size_t)tOff;
    if (start >= sz) return false;
    if (start + tSz > sz) tSz = (uint32_t)(sz - start);
    if (outFmt) *outFmt = fmt;
    *outTiles = p + start;
    *outBytes = tSz;
    return tSz > 0;
}

static bool bootParseNscr(const uint8_t *p, size_t sz, uint16_t *outW, uint16_t *outH, const uint8_t **outEntries, size_t *outCount) {
    if (!p || sz < 36 || memcmp(p, "RCSN", 4) != 0 || memcmp(p + 16, "NRCS", 4) != 0) return false;
    uint16_t w = bootRd16(p + 16 + 8);
    uint16_t h = bootRd16(p + 16 + 10);
    uint32_t mSz = bootRd32(p + 16 + 16);
    size_t start = 16 + 20;
    if (start >= sz) return false;
    if (start + mSz > sz) mSz = (uint32_t)(sz - start);
    *outW = w;
    *outH = h;
    *outEntries = p + start;
    *outCount = mSz / 2;
    return w > 0 && h > 0 && mSz >= 2;
}

static void bootLoadNativeAssetsOnce() {
    if (sBootAssets.loaded) return;
    sBootAssets.loaded = true;

    sBootAssets.bgBase = (uint32_t *)malloc((size_t)BOOT_W * (size_t)BOOT_H * sizeof(uint32_t));
    if (sBootAssets.bgBase) {
        /* Safe fallback Platinum blue scanlines if pl_plist_gra isn't present (e.g. missing ROM) */
        for (int y = 0; y < BOOT_H; ++y) {
            uint32_t c = ((y & 3) < 2) ? bootAbgr(0x63, 0x94, 0xB5) : bootAbgr(0x52, 0x84, 0xAD);
            uint32_t *row = sBootAssets.bgBase + y * BOOT_W;
            for (int x = 0; x < BOOT_W; ++x) row[x] = c;
        }
    }

    /* 1. Native Platinum blue scanline + Poké Ball subscreen BG (graphic/pl_plist_gra.narc: 12, 13, 14) */
    {
        BootBuf narc;
        if (sBootAssets.bgBase && bootLoadNarc("graphic/pl_plist_gra.narc", "pokelist/pl_plist_gra.narc", &narc)) {
            const uint8_t *mTiles = nullptr, *mPal = nullptr, *mMap = nullptr;
            size_t szTiles = 0, szPal = 0, szMap = 0;
            uint32_t pal[256] = {};
            size_t palCnt = 0;
            uint32_t fmt = 0;
            const uint8_t *tiles = nullptr;
            size_t tilesBytes = 0;
            uint16_t sw = 0, sh = 0;
            const uint8_t *entries = nullptr;
            size_t entryCnt = 0;
            if (bootNarcMember(narc, 12, &mTiles, &szTiles)
                && bootNarcMember(narc, 13, &mPal, &szPal)
                && bootNarcMember(narc, 14, &mMap, &szMap)
                && bootParseNclr(mPal, szPal, pal, 256, &palCnt)
                && bootParseNcgr(mTiles, szTiles, &fmt, &tiles, &tilesBytes)
                && bootParseNscr(mMap, szMap, &sw, &sh, &entries, &entryCnt)
                && sw >= 256 && sh >= 192 && fmt == 3) {
                uint32_t *bg256 = (uint32_t *)malloc(256u * 192u * sizeof(uint32_t));
                if (bg256) {
                    for (int y = 0; y < 192; ++y) {
                        for (int x = 0; x < 256; ++x) {
                            size_t cell = (size_t)(y / 8) * (size_t)(sw / 8) + (size_t)(x / 8);
                            if (cell >= entryCnt) { bg256[y * 256 + x] = pal[0]; continue; }
                            uint16_t e = bootRd16(entries + cell * 2);
                            unsigned col = (unsigned)(x & 7) ^ ((e & 0x400u) ? 7u : 0u);
                            unsigned row = (unsigned)(y & 7) ^ ((e & 0x800u) ? 7u : 0u);
                            size_t boff = (size_t)(e & 1023u) * 32u + (size_t)row * 4u + (size_t)(col >> 1);
                            unsigned idx = (boff < tilesBytes) ? ((tiles[boff] >> ((col & 1u) * 4u)) & 15u) : 0u;
                            unsigned cidx = ((unsigned)(e >> 12) * 16u) + idx;
                            bg256[y * 256 + x] = (cidx < palCnt) ? pal[cidx] : pal[0];
                        }
                    }
                    const int bx0 = (BOOT_W - 256) / 2;
                    const int by0 = 16; /* Multiple of 16 so horizontal scanline phase aligns seamlessly */
                    for (int y = 0; y < BOOT_H; ++y) {
                        int srcRow = ((y - by0) % 16 + 16) % 16;
                        uint32_t stripe = bg256[srcRow * 256];
                        uint32_t *dst = sBootAssets.bgBase + y * BOOT_W;
                        for (int x = 0; x < BOOT_W; ++x) dst[x] = stripe;
                    }
                    for (int y = 0; y < 192; ++y) {
                        int dy = by0 + y;
                        if (dy < 0 || dy >= BOOT_H) continue;
                        memcpy(sBootAssets.bgBase + dy * BOOT_W + bx0, bg256 + y * 256, 256u * sizeof(uint32_t));
                    }
                    free(bg256);
                }
            }
            narc.reset();
        }
    }

    /* 2. Official Pokémon Platinum Version Logo (demo/title/titledemo.narc: 11, 12, 22) */
    {
        BootBuf narc;
        if (sBootAssets.bgBase && bootLoadNarc("demo/title/titledemo.narc", "title/titledemo.narc", &narc)) {
            const uint8_t *mPal = nullptr, *mTiles = nullptr, *mMap = nullptr;
            size_t szPal = 0, szTiles = 0, szMap = 0;
            uint32_t pal[256] = {};
            size_t palCnt = 0;
            uint32_t fmt = 0;
            const uint8_t *tiles = nullptr;
            size_t tilesBytes = 0;
            uint16_t lw = 0, lh = 0;
            const uint8_t *entries = nullptr;
            size_t entryCnt = 0;
            if (bootNarcMember(narc, 11, &mPal, &szPal)
                && bootNarcMember(narc, 12, &mTiles, &szTiles)
                && bootNarcMember(narc, 22, &mMap, &szMap)
                && bootParseNclr(mPal, szPal, pal, 256, &palCnt)
                && bootParseNcgr(mTiles, szTiles, &fmt, &tiles, &tilesBytes)
                && bootParseNscr(mMap, szMap, &lw, &lh, &entries, &entryCnt)
                && lw >= 256 && lh >= 192 && fmt == 4) {
                /* Find tight bounding box of non-transparent logo pixels so it centers cleanly */
                int minX = 256, minY = 192, maxX = -1, maxY = -1;
                uint32_t *logo = (uint32_t *)calloc(256u * 192u, sizeof(uint32_t));
                if (logo) {
                    for (int y = 0; y < 192; ++y) {
                        for (int x = 0; x < 256; ++x) {
                            size_t cell = (size_t)(y / 8) * (size_t)(lw / 8) + (size_t)(x / 8);
                            if (cell >= entryCnt) continue;
                            uint16_t e = bootRd16(entries + cell * 2);
                            unsigned col = (unsigned)(x & 7) ^ ((e & 0x400u) ? 7u : 0u);
                            unsigned row = (unsigned)(y & 7) ^ ((e & 0x800u) ? 7u : 0u);
                            size_t boff = (size_t)(e & 1023u) * 64u + (size_t)row * 8u + (size_t)col;
                            unsigned idx = (boff < tilesBytes) ? tiles[boff] : 0u;
                            if (idx != 0 && idx < palCnt) {
                                logo[y * 256 + x] = pal[idx];
                                if (x < minX) minX = x;
                                if (y < minY) minY = y;
                                if (x > maxX) maxX = x;
                                if (y > maxY) maxY = y;
                            }
                        }
                    }
                    if (maxX >= minX && maxY >= minY) {
                        int cw = maxX - minX + 1;
                        int ch = maxY - minY + 1;
                        int lx0 = (BOOT_W - cw) / 2;
                        int ly0 = 26;
                        for (int y = 0; y < ch; ++y) {
                            int dy = ly0 + y;
                            if (dy < 0 || dy >= BOOT_H) continue;
                            for (int x = 0; x < cw; ++x) {
                                int dx = lx0 + x;
                                if (dx < 0 || dx >= BOOT_W) continue;
                                uint32_t c = logo[(minY + y) * 256 + (minX + x)];
                                if (c) sBootAssets.bgBase[dy * BOOT_W + dx] = c;
                            }
                        }
                    }
                    free(logo);
                }
            }
            narc.reset();
        }
    }

    /* 3. Official Platinum standard_system window frame + 8-frame wait dial (graphic/pl_winframe.narc) */
    {
        BootBuf narc;
        if (bootLoadNarc("graphic/pl_winframe.narc", nullptr, &narc)) {
            const uint8_t *mFrame = nullptr, *mPal = nullptr, *mDial = nullptr;
            size_t szFrame = 0, szPal = 0, szDial = 0;
            uint32_t fmt = 0;
            const uint8_t *tiles = nullptr;
            size_t tilesBytes = 0;
            size_t palCnt = 0;
            if (bootNarcMember(narc, 0, &mFrame, &szFrame)
                && bootNarcMember(narc, 24, &mPal, &szPal)
                && bootParseNclr(mPal, szPal, sBootAssets.winPal, 16, &palCnt)
                && bootParseNcgr(mFrame, szFrame, &fmt, &tiles, &tilesBytes)
                && fmt == 3 && tilesBytes >= 9u * 32u) {
                sBootAssets.winTiles = (uint8_t *)malloc(tilesBytes);
                if (sBootAssets.winTiles) {
                    memcpy(sBootAssets.winTiles, tiles, tilesBytes);
                    sBootAssets.winTilesSize = tilesBytes;
                    sBootAssets.hasWinFrame = true;
                }
            }
            if (bootNarcMember(narc, 23, &mDial, &szDial)
                && bootParseNcgr(mDial, szDial, &fmt, &tiles, &tilesBytes)
                && fmt == 3 && tilesBytes >= 32u * 32u) {
                sBootAssets.dialTiles = (uint8_t *)malloc(tilesBytes);
                if (sBootAssets.dialTiles) {
                    memcpy(sBootAssets.dialTiles, tiles, tilesBytes);
                    sBootAssets.dialTilesSize = tilesBytes;
                    sBootAssets.hasWaitDial = true;
                }
            }
            narc.reset();
        }
    }

    /* 4. Official In-Game Pokémon Platinum Font (graphic/pl_font.narc: font_message_NFGR=1, font_NCLR=6) */
    {
        BootBuf narc;
        if (bootLoadNarc("graphic/pl_font.narc", nullptr, &narc)) {
            const uint8_t *mFont = nullptr, *mPal = nullptr;
            size_t szFont = 0, szPal = 0;
            size_t palCnt = 0;
            if (bootNarcMember(narc, 6, &mPal, &szPal)) {
                bootParseNclr(mPal, szPal, sBootAssets.fontPal, 16, &palCnt);
            }
            if (bootNarcMember(narc, 1, &mFont, &szFont) && szFont >= 16) {
                uint32_t dataOff = bootRd32(mFont + 0);
                uint32_t widthOff = bootRd32(mFont + 4);
                uint32_t numGlyphs = bootRd32(mFont + 8);
                uint8_t maxH = mFont[13];
                uint8_t gW = mFont[14];
                uint8_t gH = mFont[15];
                uint32_t gBytes = 16u * (uint32_t)gW * (uint32_t)gH;
                if (gW >= 1 && gW <= 2 && gH >= 1 && gH <= 2 && numGlyphs > 0
                    && (size_t)dataOff + (size_t)numGlyphs * gBytes <= szFont
                    && (size_t)widthOff + (size_t)numGlyphs <= szFont) {
                    sBootAssets.fontRaw = (uint8_t *)malloc(szFont);
                    if (sBootAssets.fontRaw) {
                        memcpy(sBootAssets.fontRaw, mFont, szFont);
                        sBootAssets.fontRawSize = szFont;
                        sBootAssets.fontDataOff = dataOff;
                        sBootAssets.fontWidthOff = widthOff;
                        sBootAssets.fontNumGlyphs = numGlyphs;
                        sBootAssets.fontMaxH = maxH ? maxH : 16;
                        sBootAssets.fontTileW = gW;
                        sBootAssets.fontTileH = gH;
                        sBootAssets.fontGlyphBytes = gBytes;
                        sBootAssets.hasFont = true;
                    }
                }
            }
            narc.reset();
        }
    }
}

/* Map ASCII / Latin-1 / UTF-8 'é' to Platinum's exact charcode.h index */
static uint16_t bootNextCharCode(const unsigned char **pp) {
    unsigned char c = **pp;
    if (!c) return 0;
    (*pp)++;
    /* Handle UTF-8 'é' (0xC3 0xA9) as well as Latin-1 0xE9 */
    if (c == 0xC3 && **pp == 0xA9) { (*pp)++; return 0x0188u; }
    if (c == 0xE9) return 0x0188u;
    if (c >= '0' && c <= '9') return (uint16_t)(0x0121u + (c - '0'));
    if (c >= 'A' && c <= 'Z') return (uint16_t)(0x012Bu + (c - 'A'));
    if (c >= 'a' && c <= 'z') return (uint16_t)(0x0145u + (c - 'a'));
    switch (c) {
    case ' ':  return 0x01DEu;
    case '!':  return 0x01ABu;
    case '?':  return 0x01ACu;
    case ',':  return 0x01ADu;
    case '.':  return 0x01AEu;
    case '/':  return 0x01B1u;
    case '\'': return 0x01B3u;
    case '"':  return 0x01B5u;
    case '(':  return 0x01B9u;
    case ')':  return 0x01BAu;
    case '+':  return 0x01BDu;
    case '-':  return 0x01BEu;
    case '*':  return 0x01BFu;
    case '#':  return 0x01C0u;
    case '=':  return 0x01C1u;
    case '&':  return 0x01C2u;
    case '~':  return 0x01C3u;
    case ':':  return 0x01C4u;
    case ';':  return 0x01C5u;
    case '%':  return 0x01D2u;
    case '_':  return 0x01E9u;
    default:   return 0x01DEu;
    }
}

static void bootDrawPlatinumText(int x, int y, const char *s, uint32_t fg, uint32_t shadow) {
    if (!s || !*s) return;
    if (!sBootAssets.hasFont) return;
    const uint8_t *widths = sBootAssets.fontRaw + sBootAssets.fontWidthOff;
    int cx = x;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        uint16_t cc = bootNextCharCode(&p);
        if (cc == 0 || cc > sBootAssets.fontNumGlyphs) continue;
        uint32_t gi = (uint32_t)(cc - 1u);
        uint8_t gw = widths[gi];
        const uint8_t *gbase = sBootAssets.fontRaw + sBootAssets.fontDataOff + gi * sBootAssets.fontGlyphBytes;
        unsigned nTiles = (unsigned)sBootAssets.fontTileW * (unsigned)sBootAssets.fontTileH;
        for (unsigned t = 0; t < nTiles; ++t) {
            int tx = (int)(t % sBootAssets.fontTileW) * 8;
            int ty = (int)(t / sBootAssets.fontTileW) * 8;
            const uint8_t *tptr = gbase + t * 16u;
            for (int row = 0; row < 8; ++row) {
                uint16_t word = bootRd16(tptr + row * 2);
                uint8_t hi = (uint8_t)(word >> 8);
                uint8_t lo = (uint8_t)(word & 0xFFu);
                for (int col = 0; col < 8; ++col) {
                    uint8_t byte = (col < 4) ? hi : lo;
                    unsigned shift = (unsigned)(3 - (col & 3)) * 2u;
                    unsigned val = (byte >> shift) & 3u;
                    if (val == 1u) {
                        bootPut(cx + tx + col, y + ty + row, fg);
                    } else if (val == 2u && shadow) {
                        bootPut(cx + tx + col, y + ty + row, shadow);
                    }
                }
            }
        }
        cx += (int)gw;
    }
}

static void bootBlitTile4(int tx, int ty, unsigned tileIdx, const uint8_t *tiles, size_t tilesBytes, const uint32_t *pal) {
    size_t base = (size_t)tileIdx * 32u;
    if (!tiles || base + 32u > tilesBytes) return;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            unsigned idx = (tiles[base + (size_t)y * 4u + (size_t)(x >> 1)] >> ((x & 1) * 4)) & 15u;
            if (idx != 0) bootPut(tx + x, ty + y, pal[idx]);
        }
    }
}

static void bootDrawNativeWindow(int wx, int wy, int wwTiles, int whTiles) {
    const uint32_t white = sBootAssets.hasFont ? sBootAssets.fontPal[15] : bootAbgr(0xFF, 0xFF, 0xFF);
    bootFillRect(wx, wy, wwTiles * 8, whTiles * 8, white);
    if (sBootAssets.hasWinFrame) {
        const uint8_t *ft = sBootAssets.winTiles;
        const size_t fsz = sBootAssets.winTilesSize;
        const uint32_t *fp = sBootAssets.winPal;
        bootBlitTile4(wx - 8, wy - 8, 0, ft, fsz, fp);
        for (int i = 0; i < wwTiles; ++i) bootBlitTile4(wx + i * 8, wy - 8, 1, ft, fsz, fp);
        bootBlitTile4(wx + wwTiles * 8, wy - 8, 2, ft, fsz, fp);
        for (int j = 0; j < whTiles; ++j) {
            bootBlitTile4(wx - 8, wy + j * 8, 3, ft, fsz, fp);
            bootBlitTile4(wx + wwTiles * 8, wy + j * 8, 5, ft, fsz, fp);
        }
        bootBlitTile4(wx - 8, wy + whTiles * 8, 6, ft, fsz, fp);
        for (int i = 0; i < wwTiles; ++i) bootBlitTile4(wx + i * 8, wy + whTiles * 8, 7, ft, fsz, fp);
        bootBlitTile4(wx + wwTiles * 8, wy + whTiles * 8, 8, ft, fsz, fp);
    } else {
        /* Fallback border only when ROM isn't present yet */
        const uint32_t border = bootAbgr(0x4A, 0x52, 0x5A);
        bootFillRect(wx - 4, wy - 4, wwTiles * 8 + 8, 4, border);
        bootFillRect(wx - 4, wy + whTiles * 8, wwTiles * 8 + 8, 4, border);
        bootFillRect(wx - 4, wy, 4, whTiles * 8, border);
        bootFillRect(wx + wwTiles * 8, wy, 4, whTiles * 8, border);
    }
}

static void bootDrawNativeWaitDial(int dx, int dy, unsigned frameIdx) {
    if (!sBootAssets.hasWaitDial || !sBootAssets.hasFont) return;
    unsigned f = frameIdx & 7u;
    for (int ty = 0; ty < 2; ++ty) {
        for (int tx = 0; tx < 2; ++tx) {
            bootBlitTile4(dx + tx * 8, dy + ty * 8, f * 4u + (unsigned)(ty * 2 + tx),
                          sBootAssets.dialTiles, sBootAssets.dialTilesSize, sBootAssets.fontPal);
        }
    }
}

static void bootRenderFrame(int pct, const char *status, const char *subNote) {
    if (!sBootScreenBuf) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    bootLoadNativeAssetsOnce();

    /* 1. Pre-composited native Platinum blue scanline + Poké Ball + official Platinum logo */
    if (sBootAssets.bgBase) {
        memcpy(sBootScreenBuf, sBootAssets.bgBase, (size_t)BOOT_W * (size_t)BOOT_H * sizeof(uint32_t));
    }

    /* 2. Authentic Platinum standard_system window frame (48x8 tiles interior = 384x64) */
    const int wx = 48, wy = 178, wwTiles = 48, whTiles = 8;
    bootDrawNativeWindow(wx, wy, wwTiles, whTiles);

    /* 3. Official 8-frame Platinum spinning wait dial (top-right inside window) */
    bootDrawNativeWaitDial(wx + wwTiles * 8 - 22, wy + 2, sBootSpinStep);

    /* 4. Official in-game Pokémon Platinum font (font_message_NFGR + font_NCLR[1]/[2]) */
    const uint32_t fg = sBootAssets.hasFont ? sBootAssets.fontPal[1] : bootAbgr(0x5A, 0x5A, 0x52);
    const uint32_t sh = sBootAssets.hasFont ? sBootAssets.fontPal[2] : bootAbgr(0xAC, 0xBD, 0xBD);

    if (status && *status) {
        bootDrawPlatinumText(wx + 8, wy + 3, status, fg, sh);
    }

    /* 5. Platinum HP-bar styled progress capsule (exact Gen 4 HP bar colors) */
    const int bx = wx + 8, by = wy + 25, bw = 324, bh = 11;
    bootFillRect(bx, by, bw, bh, bootAbgr(0x4A, 0x52, 0x5A));
    bootFillRect(bx + 1, by + 1, bw - 2, bh - 2, bootAbgr(0xE8, 0xE8, 0xE8));
    bootFillRect(bx + 2, by + 2, bw - 4, bh - 4, bootAbgr(0x52, 0x52, 0x52));

    int fillW = ((bw - 4) * pct) / 100;
    if (fillW > 0) {
        bootFillRect(bx + 2, by + 2, fillW, 2, bootAbgr(0x58, 0xF8, 0x88));
        bootFillRect(bx + 2, by + 4, fillW, 3, bootAbgr(0x20, 0xC8, 0x58));
        bootFillRect(bx + 2, by + 7, fillW, 2, bootAbgr(0x18, 0x98, 0x40));
    }

    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
    bootDrawPlatinumText(bx + bw + 8, by - 3, pctBuf, fg, sh);

    const char *note = subNote ? subNote
        : (sBootIsFirstRun
            ? "First-time setup takes ~1 minute. Future launches will be fast!"
            : "Preparing display and Sinnoh region data...");
    bootDrawPlatinumText(wx + 8, wy + 43, note, fg, sh);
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
        sBootSpinStep = 1;
        bootRenderFrame(47, "Preparing Sinnoh region data... (160 / 341)", nullptr);
        if (FILE *out = fopen("boot-preview-first.rgba", "wb")) {
            fwrite(sBootScreenBuf, 1, (size_t)BOOT_W * (size_t)BOOT_H * 4u, out);
            fclose(out);
        }
        sBootIsFirstRun = false;
        sBootSpinStep = 5;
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
    sBootAssets.clear();
    if (sBootScreenTex) {
        glDeleteTextures(1, &sBootScreenTex);
        sBootScreenTex = 0;
    }
    if (sBootScreenBuf) {
        free(sBootScreenBuf);
        sBootScreenBuf = nullptr;
    }
}
