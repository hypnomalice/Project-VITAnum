/* Native 480x272 (960x544 2x) Dev Room UI Overlay:
 *   Mode 1: Custom NPC Sprite Sheet Viewer (Name + Overworld + Trainer + Live Anim + 5-Frame Strip + VS)
 *   Mode 2: Dev Room PC Music Player (ALL Platinum SDAT BGM/Fanfares + Custom OGG BGM)
 */
#include "sound.h"
#include "sound_system.h"
#include "dev_room_bgm_table.h"

extern int Vitanum_CustomContentEnabled(void);
extern int Vitanum_CustomBGM_TryPlay(uint16_t seqID);
extern void Vitanum_CustomBGM_Stop(int fadeOutFrames);
extern void Vitanum_CustomBGM_SetSeamless(uint16_t seqID);

typedef struct {
    char magic[4];
    u32 flags;
    char name[32];
    u32 reserved[6];
} Vsh1Header;

typedef struct {
    int mode; /* 0=closed, 1=sprite sheet viewer, 2=music player pc */
    unsigned revision;
    unsigned painted;
    unsigned animTick;
    uint32_t *pixels; /* 480 * 272 ABGR */

    /* Sprite sheet state */
    u8 *sheetBuf;
    u32 sheetFlags;
    char sheetName[32];
    const u32 *owPx;      /* 96 x 128 */
    const u32 *trainerPx; /* 80 x 80 */
    const u32 *animPx;    /* 400 x 80 */
    const u32 *vsPx;      /* 96 x 64 */
    const u32 *bannerPx;  /* 192 x 64 */

    /* Music player state */
    int jukeTab;
    int jukeCursor;
    int jukeScroll;
    int jukePlayingIdx; /* -1 = stopped / default */
    int jukePlayingActive;
} DevRoomUIState;

static DevRoomUIState sDevUI;

static void drRect(int x, int y, int w, int h, u32 col)
{
    if (!sDevUI.pixels) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > 480 ? 480 : x + w;
    int y1 = y + h > 272 ? 272 : y + h;
    for (int py = y0; py < y1; ++py) {
        uint32_t *row = sDevUI.pixels + py * 480;
        for (int px = x0; px < x1; ++px) row[px] = col;
    }
}

static void drBorderBox(int x, int y, int w, int h, u32 border, u32 fill)
{
    drRect(x, y, w, h, border);
    drRect(x + 1, y + 1, w - 2, h - 2, fill);
}

static void drText(const char *text, int x, int y, u32 color, u32 shadow)
{
    if (!sDevUI.pixels || !text || !text[0]) return;
    String *s = Mods_StringFromUtf8(text, HEAP_ID_SYSTEM);
    if (!s) return;
    /* Replace unmapped ASCII chars cleanly */
    for (unsigned i = 0; i < s->size; ++i) {
        if (s->data[i] == CHAR_EOS) break;
        if (s->data[i] == 0) s->data[i] = CHAR_SPACE;
    }
    drawCharsFontBuf(sDevUI.pixels, 480, 272, FONT_SYSTEM, s->data, s->size, x, y, 470, 1, color, shadow, 1);
    String_Free(s);
}

static void drBlitSub(const u32 *src, int srcW, int sx, int sy, int sw, int sh, int dx, int dy, int scale)
{
    if (!sDevUI.pixels || !src || scale < 1) return;
    for (int y = 0; y < sh; ++y) {
        const u32 *srow = src + (sy + y) * srcW + sx;
        for (int x = 0; x < sw; ++x) {
            u32 c = srow[x];
            if ((c >> 24) < 128u) continue;
            u32 opaque = c | 0xFF000000u;
            int bx = dx + x * scale;
            int by = dy + y * scale;
            for (int ky = 0; ky < scale; ++ky) {
                int py = by + ky;
                if (py < 0 || py >= 272) continue;
                uint32_t *drow = sDevUI.pixels + py * 480;
                for (int kx = 0; kx < scale; ++kx) {
                    int px = bx + kx;
                    if (px >= 0 && px < 480) drow[px] = opaque;
                }
            }
        }
    }
}

static FILE *drOpenGalleryFile(const char *rel)
{
    static const char *kRoots[3] = {
        "app0:assets/custom/gallery/",
        "assets/custom/gallery/",
        "ux0:data/VITAnum/assets/custom/gallery/",
    };
    char path[256];
    for (int i = 0; i < 3; ++i) {
        snprintf(path, sizeof(path), "%s%s", kRoots[i], rel);
        FILE *f = fopen(path, "rb");
        if (f) return f;
    }
    return NULL;
}

static void drEnsurePixels(void)
{
    if (!sDevUI.pixels) {
        sDevUI.pixels = malloc(480u * 272u * sizeof(uint32_t));
    }
}

static void drClose(void)
{
    sDevUI.mode = 0;
    if (sDevUI.sheetBuf) { free(sDevUI.sheetBuf); sDevUI.sheetBuf = NULL; }
    sDevUI.owPx = sDevUI.trainerPx = sDevUI.animPx = sDevUI.vsPx = sDevUI.bannerPx = NULL;
    sDevUI.sheetFlags = 0;
    if (sDevUI.pixels) { free(sDevUI.pixels); sDevUI.pixels = NULL; }
    sDevUI.painted = 0;
}

static int drOpenSpriteSheet(const char *sheetId, const char *fallbackName)
{
    drClose();
    drEnsurePixels();
    if (!sDevUI.pixels) return 0;

    char fn[64];
    snprintf(fn, sizeof(fn), "%s_sheet.bin", sheetId);
    FILE *f = drOpenGalleryFile(fn);
    if (!f) {
        fprintf(stderr, "[dev_room_ui] missing gallery sheet: %s\n", fn);
        drClose();
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < (long)sizeof(Vsh1Header) || sz > 1024 * 1024) {
        fclose(f);
        drClose();
        return 0;
    }
    sDevUI.sheetBuf = malloc((size_t)sz);
    if (!sDevUI.sheetBuf) {
        fclose(f);
        drClose();
        return 0;
    }
    size_t got = fread(sDevUI.sheetBuf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz || memcmp(sDevUI.sheetBuf, "VSH1", 4) != 0) {
        drClose();
        return 0;
    }
    const Vsh1Header *hdr = (const Vsh1Header *)sDevUI.sheetBuf;
    sDevUI.sheetFlags = hdr->flags;
    snprintf(sDevUI.sheetName, sizeof(sDevUI.sheetName), "%s", hdr->name[0] ? hdr->name : fallbackName);

    const u8 *p = sDevUI.sheetBuf + sizeof(Vsh1Header);
    const u8 *end = sDevUI.sheetBuf + sz;
    if ((hdr->flags & 1u) && p + 96u * 128u * 4u <= end) { sDevUI.owPx = (const u32 *)p; p += 96u * 128u * 4u; }
    if ((hdr->flags & 2u) && p + 80u * 80u * 4u <= end)  { sDevUI.trainerPx = (const u32 *)p; p += 80u * 80u * 4u; }
    if ((hdr->flags & 4u) && p + 400u * 80u * 4u <= end) { sDevUI.animPx = (const u32 *)p; p += 400u * 80u * 4u; }
    if ((hdr->flags & 8u) && p + 96u * 64u * 4u <= end)  { sDevUI.vsPx = (const u32 *)p; p += 96u * 64u * 4u; }
    if ((hdr->flags & 16u) && p + 192u * 64u * 4u <= end){ sDevUI.bannerPx = (const u32 *)p; p += 192u * 64u * 4u; }

    sDevUI.mode = 1;
    sDevUI.animTick = 0;
    sDevUI.revision++;
    sDevUI.painted = 0;
    return 1;
}

static int drJukeTabCount(void)
{
    return Vitanum_CustomContentEnabled() ? JUKE_CAT_COUNT : (JUKE_CAT_COUNT - 1);
}

static int drJukeCollect(int tab, int *outIndices, int maxOut)
{
    int allowCustom = Vitanum_CustomContentEnabled();
    int n = 0;
    for (int i = 0; i < DEV_JUKE_TRACK_COUNT && n < maxOut; ++i) {
        if (sDevJukeTracks[i].isCustom && !allowCustom) continue;
        if (tab == JUKE_CAT_ALL || sDevJukeTracks[i].cat == (u8)tab) {
            outIndices[n++] = i;
        }
    }
    return n;
}

static void drJukeStopAllAudio(void)
{
    Vitanum_CustomBGM_SetSeamless(0);
    Vitanum_CustomBGM_Stop(0);
    NNS_SndPlayerStopSeq(SoundSystem_GetSoundHandle(SOUND_HANDLE_TYPE_BGM), 0);
    NNS_SndPlayerStopSeq(SoundSystem_GetSoundHandle(SOUND_HANDLE_TYPE_FIELD_BGM), 0);
    NNS_SndPlayerStopSeq(SoundSystem_GetSoundHandle(SOUND_HANDLE_TYPE_FANFARE), 0);
}

static void drJukePlayTrack(int trackIdx)
{
    if (trackIdx < 0 || trackIdx >= DEV_JUKE_TRACK_COUNT) return;
    const DevJukeTrack *tr = &sDevJukeTracks[trackIdx];
    drJukeStopAllAudio();

    if (tr->seqID >= VITANUM_BGM_BASE) {
        if (Vitanum_CustomBGM_TryPlay(tr->seqID)) {
            Sound_SetCurrentBGM(tr->seqID);
            SoundSystem_SetState(SOUND_SYSTEM_STATE_PLAY);
        }
    } else {
        u8 pl = Sound_GetPlayerForSequence(tr->seqID);
        if (pl == PLAYER_BGM || pl == PLAYER_FIELD) {
            Sound_PlayBGM(tr->seqID);
        } else {
            Sound_PlayFanfare(tr->seqID);
        }
    }
    sDevUI.jukePlayingIdx = trackIdx;
    sDevUI.jukePlayingActive = 1;
}

static void drOpenJukebox(void)
{
    drClose();
    drEnsurePixels();
    if (!sDevUI.pixels) return;
    if (sDevUI.jukeTab >= drJukeTabCount()) {
        sDevUI.jukeTab = 0;
        sDevUI.jukeCursor = 0;
        sDevUI.jukeScroll = 0;
    }
    sDevUI.mode = 2;
    sDevUI.animTick = 0;
    sDevUI.revision++;
    sDevUI.painted = 0;
}

static void drPaintSpriteSheet(void)
{
    const u32 bgOuter   = abgr(0x22, 0x2A, 0x34);
    const u32 bgPanel   = abgr(0xF2, 0xF0, 0xE6);
    const u32 hdrBg     = abgr(0x2E, 0x3C, 0x4E);
    const u32 cardBg    = abgr(0xE4, 0xE2, 0xD6);
    const u32 cardDark  = abgr(0x28, 0x32, 0x40);
    const u32 cardRim   = abgr(0x64, 0x74, 0x88);
    const u32 hiRim     = abgr(0xE0, 0xA8, 0x28);
    const u32 ink       = abgr(0x24, 0x2C, 0x34);
    const u32 light     = abgr(0xFA, 0xFA, 0xF6);
    const u32 shDark    = abgr(0x16, 0x1E, 0x28);
    const u32 shLight   = abgr(0xD4, 0xD2, 0xC6);

    drRect(0, 0, 480, 272, bgOuter);
    drRect(4, 4, 472, 264, bgPanel);

    /* Name Header (and nothing else!) */
    drRect(6, 6, 468, 24, hdrBg);
    drText(sDevUI.sheetName, 16, 10, light, shDark);

    /* Live animation cadence (30Hz field tick):
     * 5 entrance frames: 0..3 for 6 ticks each, frame 4 holds 18 ticks, repeat! */
    int cycle = (int)(sDevUI.animTick % 42u);
    int animFrame = (cycle < 24) ? (cycle / 6) : 4;
    /* Overworld walk cycle: idle(1) -> walk1(0) -> idle(1) -> walk2(2) */
    static const int kWalkCol[4] = { 1, 0, 1, 2 };
    int owWalkCol = kWalkCol[(sDevUI.animTick / 8u) & 3u];

    if ((sDevUI.sheetFlags & 2u) && sDevUI.trainerPx) {
        /* FULL TRAINER SHEET LAYOUT (Overworld + Trainer + Live Anim + VS + 5-Frame Strip) */
        /* 1. Overworld 2x2 (x=10..86, y=35..143) */
        drBorderBox(10, 35, 76, 108, cardRim, cardBg);
        drRect(11, 36, 74, 15, hdrBg);
        drText("OVERWORLD", 15, 36, light, shDark);
        if (sDevUI.owPx) {
            drBlitSub(sDevUI.owPx, 96, owWalkCol * 32, 0 * 32, 32, 32, 14, 58, 1); /* Down animated */
            drBlitSub(sDevUI.owPx, 96, 1 * 32,         1 * 32, 32, 32, 48, 58, 1); /* Up */
            drBlitSub(sDevUI.owPx, 96, 1 * 32,         2 * 32, 32, 32, 14, 98, 1); /* Left */
            drBlitSub(sDevUI.owPx, 96, 1 * 32,         3 * 32, 32, 32, 48, 98, 1); /* Right */
        }

        /* 2. Trainer 80x80 (x=90..178, y=35..143) */
        drBorderBox(90, 35, 88, 108, cardRim, cardBg);
        drRect(91, 36, 86, 15, hdrBg);
        drText("TRAINER", 104, 36, light, shDark);
        drBlitSub(sDevUI.trainerPx, 80, 0, 0, 80, 80, 94, 57, 1);

        /* 3. Live Looping Animation 80x80 (x=182..270, y=35..143) */
        drBorderBox(182, 35, 88, 108, cardRim, cardBg);
        drRect(183, 36, 86, 15, hdrBg);
        drText("ANIMATION", 190, 36, light, shDark);
        if (sDevUI.animPx) {
            drBlitSub(sDevUI.animPx, 400, animFrame * 80, 0, 80, 80, 186, 57, 1);
        } else {
            drBlitSub(sDevUI.trainerPx, 80, 0, 0, 80, 80, 186, 57, 1);
        }

        /* 4. VS Banner + Mugshot composited (x=274..470, y=35..143) */
        drBorderBox(274, 35, 196, 108, cardRim, cardDark);
        drRect(275, 36, 194, 15, hdrBg);
        drText("VS", 364, 36, light, shDark);
        if (sDevUI.bannerPx) {
            drBlitSub(sDevUI.bannerPx, 192, 0, 0, 192, 64, 276, 65, 1);
        }
        if (sDevUI.vsPx) {
            drBlitSub(sDevUI.vsPx, 96, 0, 0, 96, 64, 324, 65, 1);
        }

        /* 5. Bottom 5-Frame Animation Strip (x=10..470, y=148..250) */
        drBorderBox(10, 148, 460, 102, cardRim, cardBg);
        drRect(11, 149, 458, 15, hdrBg);
        drText("ANIMATION FRAMES", 18, 149, light, shDark);
        if (sDevUI.animPx) {
            for (int f = 0; f < 5; ++f) {
                int fx = 28 + f * 86;
                u32 rim = (f == animFrame) ? hiRim : cardRim;
                drBorderBox(fx - 2, 166, 84, 82, rim, abgr(0xEC, 0xEA, 0xDF));
                drBlitSub(sDevUI.animPx, 400, f * 80, 0, 80, 80, fx, 167, 1);
            }
        }
    } else {
        /* OVERWORLD-ONLY OR OVERWORLD + PORTRAIT LAYOUT (Accord, Devola, Popola, Maya, Suisei) */
        int hasPortrait = ((sDevUI.sheetFlags & 8u) && sDevUI.vsPx) ? 1 : 0;
        int owBoxX = hasPortrait ? 18 : 66;
        drBorderBox(owBoxX, 42, 224, 200, cardRim, cardBg);
        drRect(owBoxX + 1, 43, 222, 16, hdrBg);
        drText("OVERWORLD SHEET", owBoxX + 12, 43, light, shDark);
        if (sDevUI.owPx) {
            /* Full 4x3 sheet at 1:1 on left + 2x live walking preview on right */
            drBlitSub(sDevUI.owPx, 96, 0, 0, 96, 128, owBoxX + 14, 78, 1);
            int dirRow = (int)((sDevUI.animTick / 32u) & 3u);
            drBorderBox(owBoxX + 124, 96, 84, 84, hiRim, abgr(0xEC, 0xEA, 0xDF));
            drBlitSub(sDevUI.owPx, 96, owWalkCol * 32, dirRow * 32, 32, 32, owBoxX + 134, 106, 2);
        }
        if (hasPortrait) {
            drBorderBox(254, 42, 208, 200, cardRim, cardDark);
            drRect(255, 43, 206, 16, hdrBg);
            drText("PORTRAIT", 322, 43, light, shDark);
            drBlitSub(sDevUI.vsPx, 96, 0, 0, 96, 64, 262, 82, 2);
        } else {
            /* Also show 4 directions at 2x cleanly on right for Accord/Devola/Popola */
            drBorderBox(302, 42, 112, 200, cardRim, cardBg);
            drRect(303, 43, 110, 16, hdrBg);
            drText("DIRECTIONS", 314, 43, light, shDark);
            if (sDevUI.owPx) {
                for (int r = 0; r < 4; ++r) {
                    drBlitSub(sDevUI.owPx, 96, 1 * 32, r * 32, 32, 32, 342, 68 + r * 42, 1);
                }
            }
        }
    }

    drText("B / A: Close", 386, 253, ink, shLight);
}

static void drPaintJukebox(void)
{
    const u32 bgOuter   = abgr(0x1C, 0x26, 0x36);
    const u32 bgPanel   = abgr(0xF2, 0xF4, 0xF8);
    const u32 hdrBg     = abgr(0x22, 0x44, 0x6A);
    const u32 tabOff    = abgr(0x46, 0x5C, 0x76);
    const u32 tabOn     = abgr(0x88, 0xD0, 0xF0);
    const u32 rowHi     = abgr(0x2B, 0x5B, 0x8C);
    const u32 playBar   = abgr(0x1E, 0x30, 0x44);
    const u32 eqGreen   = abgr(0x50, 0xDC, 0x88);
    const u32 eqCyan    = abgr(0x60, 0xD4, 0xF8);
    const u32 ink       = abgr(0x1E, 0x28, 0x34);
    const u32 light     = abgr(0xFA, 0xFC, 0xFF);
    const u32 shDark    = abgr(0x12, 0x1C, 0x28);
    const u32 shLight   = abgr(0xD4, 0xDC, 0xE6);

    drRect(0, 0, 480, 272, bgOuter);
    drRect(4, 4, 472, 264, bgPanel);

    int indices[DEV_JUKE_TRACK_COUNT];
    int totalAll = drJukeCollect(JUKE_CAT_ALL, indices, DEV_JUKE_TRACK_COUNT);
    int count = drJukeCollect(sDevUI.jukeTab, indices, DEV_JUKE_TRACK_COUNT);

    /* Header */
    drRect(6, 6, 468, 22, hdrBg);
    drText("DEV ROOM PC  -  MUSIC PLAYER", 14, 9, light, shDark);
    char cntBuf[32];
    snprintf(cntBuf, sizeof(cntBuf), "%d TRACKS", totalAll);
    drText(cntBuf, 386, 9, tabOn, shDark);

    /* Category Tabs */
    static const char *kTabNames[JUKE_CAT_COUNT] = { "ALL", "TOWNS", "PLACES", "BATTLE", "JINGLE", "CUSTOM" };
    int nTabs = drJukeTabCount();
    int tabW = (464 - (nTabs - 1) * 4) / nTabs;
    for (int t = 0; t < nTabs; ++t) {
        int tx = 8 + t * (tabW + 4);
        int sel = (t == sDevUI.jukeTab);
        drRect(tx, 32, tabW, 18, sel ? tabOn : tabOff);
        drText(kTabNames[t], tx + 8, 33, sel ? ink : light, sel ? shLight : shDark);
    }

    /* Now Playing Bar */
    drRect(8, 54, 464, 20, playBar);
    if (sDevUI.jukePlayingActive && sDevUI.jukePlayingIdx >= 0 && sDevUI.jukePlayingIdx < DEV_JUKE_TRACK_COUNT) {
        /* Animated mini EQ bars */
        for (int b = 0; b < 5; ++b) {
            int bh = 3 + (int)(((sDevUI.animTick * (unsigned)(b + 2) + (unsigned)(b * 5)) % 10u));
            if (bh > 12) bh = 12;
            drRect(14 + b * 4, 70 - bh, 3, bh, (b & 1) ? eqCyan : eqGreen);
        }
        char np[72];
        snprintf(np, sizeof(np), "NOW: %s", sDevJukeTracks[sDevUI.jukePlayingIdx].title);
        drText(np, 40, 56, eqCyan, shDark);
    } else {
        drText("NOW: Dev Room Default (Press A to play any track)", 16, 56, light, shDark);
    }

    /* Scrollable Track List (9 visible rows x 17px = 153px) */
    const int vis = 9;
    if (count > 0) {
        if (sDevUI.jukeCursor >= count) sDevUI.jukeCursor = count - 1;
        if (sDevUI.jukeCursor < 0) sDevUI.jukeCursor = 0;
        if (sDevUI.jukeCursor < sDevUI.jukeScroll) sDevUI.jukeScroll = sDevUI.jukeCursor;
        if (sDevUI.jukeCursor >= sDevUI.jukeScroll + vis) sDevUI.jukeScroll = sDevUI.jukeCursor - vis + 1;
    } else {
        sDevUI.jukeCursor = 0;
        sDevUI.jukeScroll = 0;
    }

    drBorderBox(8, 78, 464, 158, tabOff, abgr(0xFC, 0xFD, 0xFF));
    for (int i = 0; i < vis && (sDevUI.jukeScroll + i) < count; ++i) {
        int row = sDevUI.jukeScroll + i;
        int tidx = indices[row];
        const DevJukeTrack *tr = &sDevJukeTracks[tidx];
        int y = 81 + i * 17;
        int isSel = (row == sDevUI.jukeCursor);
        int isPlaying = (sDevUI.jukePlayingActive && tidx == sDevUI.jukePlayingIdx);
        if (isSel) {
            drRect(10, y - 1, 460, 17, rowHi);
            drText(">", 14, y, tabOn, shDark);
        }
        u32 fg = isSel ? light : (isPlaying ? hdrBg : ink);
        u32 sh = isSel ? shDark : shLight;
        char line[72];
        snprintf(line, sizeof(line), "%03d. %s%s", row + 1, isPlaying ? "(PLAY) " : "", tr->title);
        drText(line, 26, y, fg, sh);

        char tag[16];
        if (tr->isCustom) snprintf(tag, sizeof(tag), "CUSTOM");
        else snprintf(tag, sizeof(tag), "S%u", (unsigned)tr->seqID);
        drText(tag, 408, y, isSel ? tabOn : tabOff, sh);
    }

    /* Footer controls */
    drText("L/R: Tab  Up/Dn: Move  Lt/Rt: +/-10  A: Play  X: Stop  B: Close", 14, 245, ink, shLight);
}

int Vitanum_DevRoomUIActive(void)
{
    return (sDevUI.mode != 0 && sDevUI.pixels != NULL) ? 1 : 0;
}

const uint32_t *Vitanum_DevRoomUIPixels(unsigned *revision)
{
    if (!sDevUI.mode || !sDevUI.pixels) return NULL;
    if (sDevUI.painted != sDevUI.revision) {
        if (sDevUI.mode == 1) drPaintSpriteSheet();
        else if (sDevUI.mode == 2) drPaintJukebox();
        sDevUI.painted = sDevUI.revision;
    }
    if (revision) *revision = sDevUI.revision;
    return sDevUI.pixels;
}

/* FieldTask driving Sprite Sheet Viewer (mode 1) or PC Music Player (mode 2) */
typedef struct {
    int mode;
    int waitRelease;
    int holdDir;
    int holdTicks;
} DevRoomUITaskEnv;

static BOOL devRoomUITask(FieldTask *task)
{
    DevRoomUITaskEnv *e = FieldTask_GetEnv(task);
    u32 held = gSystem.heldKeys;
    u32 pressed = gSystem.pressedKeys;

    if (e->waitRelease) {
        if ((held & (PAD_BUTTON_A | PAD_BUTTON_B)) == 0) e->waitRelease = 0;
        return FALSE;
    }

    sDevUI.animTick++;

    if (sDevUI.mode == 1) {
        /* Advance animation redraw smoothly every 2 ticks (~15fps visual update, matches DS battle cadence) */
        if ((sDevUI.animTick & 1u) == 0u) sDevUI.revision++;
        if (pressed & (PAD_BUTTON_B | PAD_BUTTON_A)) {
            Sound_PlayEffect(SE_CONFIRM_sseq);
            drClose();
            Heap_Free(e);
            return TRUE;
        }
        return FALSE;
    }

    if (sDevUI.mode == 2) {
        if (sDevUI.jukePlayingActive && (sDevUI.animTick % 3u) == 0u) {
            sDevUI.revision++; /* Animate EQ bars */
        }

        /* Auto-repeat Up/Down after holding for 12 ticks */
        u32 nav = pressed;
        int curDir = (held & PAD_KEY_UP) ? 1 : ((held & PAD_KEY_DOWN) ? 2 : 0);
        if (curDir && curDir == e->holdDir) {
            e->holdTicks++;
            if (e->holdTicks >= 12 && (e->holdTicks % 3) == 0) {
                nav |= (curDir == 1) ? PAD_KEY_UP : PAD_KEY_DOWN;
            }
        } else {
            e->holdDir = curDir;
            e->holdTicks = 0;
        }

        int indices[DEV_JUKE_TRACK_COUNT];
        int count = drJukeCollect(sDevUI.jukeTab, indices, DEV_JUKE_TRACK_COUNT);
        int nTabs = drJukeTabCount();

        if (pressed & PAD_BUTTON_B) {
            Sound_PlayEffect(SE_CONFIRM_sseq);
            drClose();
            Heap_Free(e);
            return TRUE;
        }
        if (pressed & PAD_BUTTON_L) {
            sDevUI.jukeTab = (sDevUI.jukeTab + nTabs - 1) % nTabs;
            sDevUI.jukeCursor = 0;
            sDevUI.jukeScroll = 0;
            sDevUI.revision++;
            Sound_PlayEffect(SE_CONFIRM_sseq);
        } else if (pressed & PAD_BUTTON_R) {
            sDevUI.jukeTab = (sDevUI.jukeTab + 1) % nTabs;
            sDevUI.jukeCursor = 0;
            sDevUI.jukeScroll = 0;
            sDevUI.revision++;
            Sound_PlayEffect(SE_CONFIRM_sseq);
        } else if (count > 0 && (nav & PAD_KEY_UP)) {
            sDevUI.jukeCursor = (sDevUI.jukeCursor + count - 1) % count;
            sDevUI.revision++;
        } else if (count > 0 && (nav & PAD_KEY_DOWN)) {
            sDevUI.jukeCursor = (sDevUI.jukeCursor + 1) % count;
            sDevUI.revision++;
        } else if (count > 0 && (pressed & PAD_KEY_LEFT)) {
            sDevUI.jukeCursor = (sDevUI.jukeCursor >= 10) ? (sDevUI.jukeCursor - 10) : 0;
            sDevUI.revision++;
        } else if (count > 0 && (pressed & PAD_KEY_RIGHT)) {
            sDevUI.jukeCursor = (sDevUI.jukeCursor + 10 < count) ? (sDevUI.jukeCursor + 10) : (count - 1);
            sDevUI.revision++;
        } else if (count > 0 && (pressed & PAD_BUTTON_A)) {
            drJukePlayTrack(indices[sDevUI.jukeCursor]);
            sDevUI.revision++;
        } else if (pressed & PAD_BUTTON_X) {
            drJukeStopAllAudio();
            Sound_PlayBGM(SEQ_BF_TOWWER_sseq);
            sDevUI.jukePlayingIdx = -1;
            sDevUI.jukePlayingActive = 0;
            sDevUI.revision++;
        }
        return FALSE;
    }

    drClose();
    Heap_Free(e);
    return TRUE;
}
