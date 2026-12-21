/* Authentic Native-Asset Pokémon Platinum Boot & First-Time Setup Screen (480x272 -> 960x544)
 * Pure black backdrop matching the start screen for a seamless transition, using genuine
 * unmodified assets loaded directly from platinum/assets/ or platinum.nds (NitroFS):
 *   - demo/title/titledemo.narc        : official Pokémon Platinum Version logo (white-matte defringed for black BG)
 *   - poketool/pokegra/pl_pokegra.narc : official Drifloon front sprite (species #425, gentle ease-in-out float)
 *   - graphic/pl_winframe.narc         : official standard_system 9-slice frame & 8-frame wait dial
 *   - graphic/pl_font.narc             : official in-game variable-width Platinum dialogue font & palette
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
static u64 sBootStartTick = 0;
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

/* ---------- Minimal NitroFS + NARC + Nitro 2D/Font/Sprite Loader ---------- */

struct BootBuf {
    uint8_t *data = nullptr;
    size_t size = 0;
    void reset() { free(data); data = nullptr; size = 0; }
};

struct BootNativeAssets {
    bool loaded = false;
    uint32_t *bgBase = nullptr; /* Pre-composited 480x272 pure black BG + defringed official Platinum logo */
    /* Native Platinum Drifloon front sprite (pl_pokegra.narc: species 425 frame 0, tightly cropped) */
    uint32_t *drifPixels = nullptr;
    int drifW = 0;
    int drifH = 0;
    bool hasDrifloon = false;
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
        free(drifPixels); drifPixels = nullptr; drifW = drifH = 0;
        free(fontRaw); fontRaw = nullptr; fontRawSize = 0;
        free(winTiles); winTiles = nullptr; winTilesSize = 0;
        free(dialTiles); dialTiles = nullptr; dialTilesSize = 0;
        loaded = false;
        hasDrifloon = false;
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
    if (len <= 0 || len > 16 * 1024 * 1024) { fclose(f); return false; }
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

/* Locate a single NitroFS file inside platinum.nds and return its (start, size) range */
static bool bootLocateInNdsRom(FILE *f, const char *relPath, uint32_t *outStart, uint32_t *outSize) {
    uint8_t hdr[0x60];
    if (fseek(f, 0, SEEK_SET) != 0 || fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) return false;
    if (memcmp(hdr, "POKEMON PL", 10) != 0 || memcmp(hdr + 12, "CPU", 3) != 0) return false;
    uint32_t fntOff = bootRd32(hdr + 0x40), fntSz = bootRd32(hdr + 0x44);
    uint32_t fatOff = bootRd32(hdr + 0x48), fatSz = bootRd32(hdr + 0x4C);
    if (fntSz < 8 || fntSz > 2 * 1024 * 1024 || fatSz < 8 || fatSz > 2 * 1024 * 1024) return false;

    uint8_t *fnt = (uint8_t *)malloc(fntSz);
    if (!fnt) return false;
    if (fseek(f, (long)fntOff, SEEK_SET) != 0 || fread(fnt, 1, fntSz, f) != fntSz) {
        free(fnt); return false;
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
    if (foundFileId < 0 || (uint32_t)(foundFileId * 8 + 8) > fatSz) return false;

    uint8_t fatEntry[8];
    if (fseek(f, (long)(fatOff + (uint32_t)foundFileId * 8u), SEEK_SET) != 0
        || fread(fatEntry, 1, 8, f) != 8) return false;
    uint32_t start = bootRd32(fatEntry);
    uint32_t end = bootRd32(fatEntry + 4);
    if (end <= start) return false;
    *outStart = start;
    *outSize = end - start;
    return true;
}

static bool bootReadFromNdsRom(const char *romPath, const char *relPath, BootBuf *out) {
    FILE *f = fopen(romPath, "rb");
    if (!f) return false;
    uint32_t start = 0, sz = 0;
    if (!bootLocateInNdsRom(f, relPath, &start, &sz) || sz > 4 * 1024 * 1024) { fclose(f); return false; }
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

/* Read just ONE member from a large NARC (like 15MB pl_pokegra.narc) without reading the whole archive */
static bool bootReadSingleNarcMemberFromFile(FILE *f, uint32_t narcOff, uint32_t narcSz, uint32_t idx, BootBuf *out) {
    uint8_t hdr[28];
    if (narcSz < 32 || fseek(f, (long)narcOff, SEEK_SET) != 0 || fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) return false;
    if (memcmp(hdr, "NARC", 4) != 0 || memcmp(hdr + 16, "BTAF", 4) != 0) return false;
    uint32_t btafSz = bootRd32(hdr + 20);
    uint32_t count = bootRd32(hdr + 24);
    if (idx >= count) return false;

    uint8_t se[8];
    if (fseek(f, (long)(narcOff + 28u + idx * 8u), SEEK_SET) != 0 || fread(se, 1, 8, f) != 8) return false;
    uint32_t s = bootRd32(se), e = bootRd32(se + 4);
    if (e <= s || (e - s) > 512 * 1024) return false;

    uint8_t btnf[8];
    uint32_t btnfOff = 16u + btafSz;
    if (btnfOff + 8u > narcSz || fseek(f, (long)(narcOff + btnfOff), SEEK_SET) != 0 || fread(btnf, 1, 8, f) != 8) return false;
    uint32_t btnfSz = bootRd32(btnf + 4);
    uint32_t gmifOff = btnfOff + btnfSz;
    if (gmifOff + 8u + e > narcSz) return false;

    size_t sz = (size_t)(e - s);
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (!buf) return false;
    if (fseek(f, (long)(narcOff + gmifOff + 8u + s), SEEK_SET) != 0 || fread(buf, 1, sz, f) != sz) {
        free(buf); return false;
    }
    out->data = buf;
    out->size = sz;
    return true;
}

static bool bootLoadSingleNarcMember(const char *canonicalPath, uint32_t memberIdx, BootBuf *out) {
    char diskPath[256];
    static const char *const kAssetRoots[] = { "platinum/assets", "ux0:data/VITAnum/platinum/assets" };
    for (int i = 0; i < 2; ++i) {
        snprintf(diskPath, sizeof(diskPath), "%s/%s", kAssetRoots[i], canonicalPath);
        FILE *f = fopen(diskPath, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            long len = ftell(f);
            bool ok = (len > 32) && bootReadSingleNarcMemberFromFile(f, 0, (uint32_t)len, memberIdx, out);
            fclose(f);
            if (ok) return true;
        }
    }
    static const char *const kRomPaths[] = { "platinum.nds", "ux0:data/VITAnum/platinum.nds" };
    for (int i = 0; i < 2; ++i) {
        FILE *f = fopen(kRomPaths[i], "rb");
        if (f) {
            uint32_t start = 0, sz = 0;
            bool ok = bootLocateInNdsRom(f, canonicalPath, &start, &sz)
                      && bootReadSingleNarcMemberFromFile(f, start, sz, memberIdx, out);
            fclose(f);
            if (ok) return true;
        }
    }
    return false;
}

/* Load a small NARC from extracted assets first (instant), else directly from platinum.nds */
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

/* Remove Game Freak's white-matte outer anti-aliasing fringe on logo_NCGR so it renders
 * cleanly on a pure black background (leaves interior white PLATINUM letters 100% untouched). */
static void bootDefringeLogoOnBlack(uint32_t *logo, int w, int h) {
    const int n = w * h;
    uint8_t *ext = (uint8_t *)calloc((size_t)n, 1);
    int *queue = (int *)malloc((size_t)n * sizeof(int));
    uint32_t *next = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    if (!ext || !queue || !next) {
        free(ext); free(queue); free(next);
        return;
    }

    int qh = 0, qt = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if ((x == 0 || x == w - 1 || y == 0 || y == h - 1) && logo[y * w + x] == 0) {
                ext[y * w + x] = 1;
                queue[qt++] = y * w + x;
            }
        }
    }
    static const int kD4[4][2] = { {-1,0}, {1,0}, {0,-1}, {0,1} };
    while (qh < qt) {
        int cur = queue[qh++];
        int cx = cur % w, cy = cur / w;
        for (int d = 0; d < 4; ++d) {
            int nx = cx + kD4[d][0], ny = cy + kD4[d][1];
            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                int ni = ny * w + nx;
                if (!ext[ni] && logo[ni] == 0) {
                    ext[ni] = 1;
                    queue[qt++] = ni;
                }
            }
        }
    }

    for (int pass = 0; pass < 3; ++pass) {
        memcpy(next, logo, (size_t)n * sizeof(uint32_t));
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int idx = y * w + x;
                uint32_t c = logo[idx];
                if (c == 0) continue;
                bool touchesExt = false;
                for (int dy = -1; dy <= 1 && !touchesExt; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = x + dx, ny = y + dy;
                        if (nx >= 0 && nx < w && ny >= 0 && ny < h && ext[ny * w + nx]) {
                            touchesExt = true;
                            break;
                        }
                    }
                }
                if (!touchesExt) continue;
                int r = (int)(c & 0xFFu);
                int g = (int)((c >> 8) & 0xFFu);
                int b = (int)((c >> 16) & 0xFFu);
                int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
                int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
                if (mn >= 130) {
                    next[idx] = 0;
                } else if (mn >= 68 && (mx - mn) < 88) {
                    /* Un-premultiply white matte (255,255,255) onto pure black */
                    int nr = r - mn; if (nr < 0) nr = 0;
                    int ng = g - mn; if (ng < 0) ng = 0;
                    int nb = b - mn; if (nb < 0) nb = 0;
                    int nmax = nr > ng ? (nr > nb ? nr : nb) : (ng > nb ? ng : nb);
                    next[idx] = (nmax < 36) ? 0u : bootAbgr((uint8_t)nr, (uint8_t)ng, (uint8_t)nb, 255);
                }
            }
        }
        memcpy(logo, next, (size_t)n * sizeof(uint32_t));
        for (int i = 0; i < n; ++i) {
            if (logo[i] == 0 && !ext[i]) {
                int x = i % w, y = i / w;
                for (int d = 0; d < 4; ++d) {
                    int nx = x + kD4[d][0], ny = y + kD4[d][1];
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h && ext[ny * w + nx]) {
                        ext[i] = 1;
                        break;
                    }
                }
            }
        }
    }

    free(ext);
    free(queue);
    free(next);
}

static void bootLoadNativeAssetsOnce() {
    if (sBootAssets.loaded) return;
    sBootAssets.loaded = true;

    /* 1. Plain pure-black backdrop matching the start screen for a seamless transition */
    sBootAssets.bgBase = (uint32_t *)malloc((size_t)BOOT_W * (size_t)BOOT_H * sizeof(uint32_t));
    if (sBootAssets.bgBase) {
        const uint32_t black = bootAbgr(0, 0, 0, 255);
        for (int i = 0; i < BOOT_W * BOOT_H; ++i) sBootAssets.bgBase[i] = black;
    }

    /* 2. Official Pokémon Platinum Version Logo (demo/title/titledemo.narc: 11, 12, 22), defringed for black BG */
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
                            }
                        }
                    }
                    bootDefringeLogoOnBlack(logo, 256, 192);
                    int minX = 256, minY = 192, maxX = -1, maxY = -1;
                    for (int y = 0; y < 192; ++y) {
                        for (int x = 0; x < 256; ++x) {
                            if (logo[y * 256 + x]) {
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

    /* 3. Official Platinum Drifloon front sprite (poketool/pokegra/pl_pokegra.narc, species #425) */
    {
        BootBuf ncgrBuf, nclrBuf;
        const uint32_t kDrifloonFront = 425u * 6u + 2u;
        const uint32_t kDrifloonPal = 425u * 6u + 4u;
        if (bootLoadSingleNarcMember("poketool/pokegra/pl_pokegra.narc", kDrifloonFront, &ncgrBuf)
            && bootLoadSingleNarcMember("poketool/pokegra/pl_pokegra.narc", kDrifloonPal, &nclrBuf)) {
            uint32_t dpal[16] = {};
            size_t dpalCnt = 0;
            uint32_t fmt = 0;
            const uint8_t *tiles = nullptr;
            size_t tilesBytes = 0;
            if (bootParseNclr(nclrBuf.data, nclrBuf.size, dpal, 16, &dpalCnt)
                && bootParseNcgr(ncgrBuf.data, ncgrBuf.size, &fmt, &tiles, &tilesBytes)
                && fmt == 3 && tilesBytes >= 6400u) {
                uint8_t *dec = (uint8_t *)malloc(tilesBytes);
                if (dec) {
                    memcpy(dec, tiles, tilesBytes);
                    /* PokemonSprite_DecryptPt (LCRNG: seed = seed * 0x41C64E6D + 0x6073) */
                    size_t nWords = 6400u / 2u;
                    uint32_t seed = bootRd16(dec);
                    for (size_t i = 0; i < nWords; ++i) {
                        uint16_t w = bootRd16(dec + i * 2u) ^ (uint16_t)(seed & 0xFFFFu);
                        dec[i * 2u] = (uint8_t)(w & 0xFFu);
                        dec[i * 2u + 1u] = (uint8_t)(w >> 8);
                        seed = seed * 0x41C64E6Du + 0x6073u;
                    }
                    /* Frame 0 is left 80x80 of the 160x80 linear 4bpp sprite */
                    int minX = 80, minY = 80, maxX = -1, maxY = -1;
                    for (int y = 0; y < 80; ++y) {
                        for (int x = 0; x < 80; ++x) {
                            unsigned idx = (dec[y * 80 + (x >> 1)] >> ((x & 1) * 4)) & 15u;
                            if (idx != 0 && idx < dpalCnt) {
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
                        uint32_t *pix = (uint32_t *)calloc((size_t)cw * (size_t)ch, sizeof(uint32_t));
                        if (pix) {
                            for (int y = 0; y < ch; ++y) {
                                for (int x = 0; x < cw; ++x) {
                                    int sx = minX + x, sy = minY + y;
                                    unsigned idx = (dec[sy * 80 + (sx >> 1)] >> ((sx & 1) * 4)) & 15u;
                                    if (idx != 0 && idx < dpalCnt) {
                                        pix[y * cw + x] = dpal[idx];
                                    }
                                }
                            }
                            sBootAssets.drifPixels = pix;
                            sBootAssets.drifW = cw;
                            sBootAssets.drifH = ch;
                            sBootAssets.hasDrifloon = true;
                        }
                    }
                    free(dec);
                }
            }
        }
        ncgrBuf.reset();
        nclrBuf.reset();
    }

    /* 4. Official Platinum standard_system window frame + 8-frame wait dial (graphic/pl_winframe.narc) */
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

    /* 5. Official In-Game Pokémon Platinum Font (graphic/pl_font.narc: font_message_NFGR=1, font_NCLR=6) */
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
    if (!s || !*s || !sBootAssets.hasFont) return;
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

static void bootDrawDrifloon(int dx, int dy) {
    if (!sBootAssets.hasDrifloon || !sBootAssets.drifPixels) return;
    for (int y = 0; y < sBootAssets.drifH; ++y) {
        for (int x = 0; x < sBootAssets.drifW; ++x) {
            uint32_t c = sBootAssets.drifPixels[y * sBootAssets.drifW + x];
            if (c) bootPut(dx + x, dy + y, c);
        }
    }
}

static void bootRenderFrame(int pct, const char *status, const char *subNote, int drifBobOverride = 9999) {
    if (!sBootScreenBuf) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    bootLoadNativeAssetsOnce();

    /* 1. Pure black backdrop + white-defringed official Pokémon Platinum logo */
    if (sBootAssets.bgBase) {
        memcpy(sBootScreenBuf, sBootAssets.bgBase, (size_t)BOOT_W * (size_t)BOOT_H * sizeof(uint32_t));
    }

    /* 2. Authentic Platinum standard_system window frame (48x8 tiles interior = 384x64) */
    const int wx = 48, wy = 178, wwTiles = 48, whTiles = 8;
    bootDrawNativeWindow(wx, wy, wwTiles, whTiles);

    /* 3. Drifloon gently floating up and down (smooth sinusoidal ease-in-out) above top-left of box */
    if (sBootAssets.hasDrifloon) {
        int bobY = 0;
        if (drifBobOverride != 9999) {
            bobY = drifBobOverride;
        } else {
            u64 freq = SDL_GetPerformanceFrequency();
            float tSec = freq ? (float)(SDL_GetPerformanceCounter() - sBootStartTick) / (float)freq : 0.0f;
            /* Slow easy-ease sinusoidal float (~2.8s full cycle, ±4px vertical travel) */
            bobY = (int)lroundf(sinf(tSec * 2.25f) * 4.0f);
        }
        int drifX = wx + 2;
        int drifY = wy - 8 - sBootAssets.drifH - 6 + bobY;
        bootDrawDrifloon(drifX, drifY);
    }

    /* 4. Official 8-frame Platinum spinning wait dial (top-right inside window) */
    bootDrawNativeWaitDial(wx + wwTiles * 8 - 22, wy + 2, sBootSpinStep);

    /* 5. Official in-game Pokémon Platinum font (font_message_NFGR + font_NCLR[1]/[2]) */
    const uint32_t fg = sBootAssets.hasFont ? sBootAssets.fontPal[1] : bootAbgr(0x5A, 0x5A, 0x52);
    const uint32_t sh = sBootAssets.hasFont ? sBootAssets.fontPal[2] : bootAbgr(0xAC, 0xBD, 0xBD);

    if (status && *status) {
        bootDrawPlatinumText(wx + 8, wy + 3, status, fg, sh);
    }

    /* 6. Authentic Gen 4 Platinum EXP-bar styled progress capsule (sleek cyan-blue gradient) */
    const int bx = wx + 8, by = wy + 27, bw = 324, bh = 9;
    bootFillRect(bx, by, bw, bh, bootAbgr(0x38, 0x40, 0x48));
    bootFillRect(bx + 1, by + 1, bw - 2, bh - 2, bootAbgr(0xE8, 0xF0, 0xF8));
    bootFillRect(bx + 2, by + 2, bw - 4, bh - 4, bootAbgr(0x48, 0x50, 0x58));

    int fillW = ((bw - 4) * pct) / 100;
    if (fillW > 0) {
        bootFillRect(bx + 2, by + 2, fillW, 1, bootAbgr(0x80, 0xE8, 0xFF));
        bootFillRect(bx + 2, by + 3, fillW, 2, bootAbgr(0x38, 0xC0, 0xF8));
        bootFillRect(bx + 2, by + 5, fillW, 1, bootAbgr(0x20, 0x98, 0xE8));
        bootFillRect(bx + 2, by + 6, fillW, 1, bootAbgr(0x18, 0x70, 0xC8));
    }

    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
    bootDrawPlatinumText(bx + bw + 8, by - 4, pctBuf, fg, sh);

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
    sBootStartTick = SDL_GetPerformanceCounter();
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
        bootRenderFrame(47, "Preparing Sinnoh region data... (160 / 341)", nullptr, -3);
        if (FILE *out = fopen("boot-preview-first.rgba", "wb")) {
            fwrite(sBootScreenBuf, 1, (size_t)BOOT_W * (size_t)BOOT_H * 4u, out);
            fclose(out);
        }
        sBootIsFirstRun = false;
        sBootSpinStep = 5;
        bootRenderFrame(68, "Warming display shaders...", nullptr, 3);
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
    /* Throttle redraws to ~30 FPS so Drifloon floats smoothly while SD card writes stay fast */
    if (current < total && sBootLastDrawTick != 0 && (now - sBootLastDrawTick) * 30 < freq) {
        return;
    }
    int pct = 15 + (int)((current * 65u) / total);
    char msg[96];
    snprintf(msg, sizeof(msg), "Preparing Sinnoh region data... (%u / %u)", current, total);
    Vitanum_BootScreen_Update(pct, msg, nullptr);
}

extern "C" void Vitanum_BootScreen_Shutdown(void) {
    if (!sBootScreenActive) return;
    /* Brief 6-frame fade to pure black so the boot screen transitions seamlessly into the start screen */
    if (sBootVglReady && sBootScreenBuf) {
        for (int step = 5; step >= 0; --step) {
            unsigned scale = (unsigned)(step * 255 / 6);
            for (int i = 0; i < BOOT_W * BOOT_H; ++i) {
                uint32_t c = sBootScreenBuf[i];
                uint8_t r = (uint8_t)(((c & 0xFFu) * scale) >> 8);
                uint8_t g = (uint8_t)((((c >> 8) & 0xFFu) * scale) >> 8);
                uint8_t b = (uint8_t)((((c >> 16) & 0xFFu) * scale) >> 8);
                sBootScreenBuf[i] = bootAbgr(r, g, b, 255);
            }
            bootPresentNow();
        }
    }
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
