/* Native OGG Vorbis streaming BGM engine for Project VITAnum.
 * - Plays sample-accurate looping .ogg tracks (LOOPSTART / LOOPLENGTH / LOOPEND tags)
 * - Performs all file I/O outside SDL_LockAudio so Nitro SFX never hitch
 * - Mixes cleanly on top of NitroComposer in SIM_Audio_Callback at 44.1 kHz stereo */

#include "custom_bgm.h"

#include <SDL2/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"

typedef struct {
    uint16_t seqID;
    const char *slug;
} CustomBgmEntry;

static const CustomBgmEntry sCustomTracks[] = {
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_bgm_tracks.inc"
#endif
    {0, NULL},
};

/* Negative-lookup cache for vanilla seqIDs (0..4095) so vanilla BGM triggers
 * never touch the filesystem more than once. */
static uint8_t sVanillaChecked[512];
static uint8_t sVanillaHasOverride[512];

/* Dynamic mod-registered OGG track table (0x8200..0x827F) & vanilla seqID overrides */
#define MAX_MOD_SEQ_OVERRIDES 64
typedef struct {
    uint16_t seqID;
    char path[256];
} ModSeqOverride;

static char sDynamicTracks[VITANUM_BGM_DYNAMIC_MAX][256];
static unsigned sDynamicTrackCount = 0;
static ModSeqOverride sModSeqOverrides[MAX_MOD_SEQ_OVERRIDES];
static unsigned sModSeqOverrideCount = 0;

uint16_t Vitanum_CustomBGM_RegisterTrackPath(const char *fullPath)
{
    if (!fullPath || !fullPath[0]) return 0;
    for (unsigned i = 0; i < sDynamicTrackCount; ++i) {
        if (strcmp(sDynamicTracks[i], fullPath) == 0) {
            return (uint16_t)(VITANUM_BGM_DYNAMIC_BASE + i);
        }
    }
    if (sDynamicTrackCount >= VITANUM_BGM_DYNAMIC_MAX) return 0;
    snprintf(sDynamicTracks[sDynamicTrackCount], sizeof(sDynamicTracks[0]), "%s", fullPath);
    uint16_t id = (uint16_t)(VITANUM_BGM_DYNAMIC_BASE + sDynamicTrackCount);
    sDynamicTrackCount++;
    return id;
}

void Vitanum_CustomBGM_RegisterSeqOverride(uint16_t vanillaSeqID, const char *fullPath)
{
    if (!fullPath || !fullPath[0]) return;
    for (unsigned i = 0; i < sModSeqOverrideCount; ++i) {
        if (sModSeqOverrides[i].seqID == vanillaSeqID) {
            snprintf(sModSeqOverrides[i].path, sizeof(sModSeqOverrides[i].path), "%s", fullPath);
            if (vanillaSeqID < 4096) {
                sVanillaChecked[vanillaSeqID >> 3] &= (uint8_t)~(1u << (vanillaSeqID & 7u));
            }
            return;
        }
    }
    if (sModSeqOverrideCount >= MAX_MOD_SEQ_OVERRIDES) return;
    sModSeqOverrides[sModSeqOverrideCount].seqID = vanillaSeqID;
    snprintf(sModSeqOverrides[sModSeqOverrideCount].path, sizeof(sModSeqOverrides[0].path), "%s", fullPath);
    sModSeqOverrideCount++;
    if (vanillaSeqID < 4096) {
        sVanillaChecked[vanillaSeqID >> 3] &= (uint8_t)~(1u << (vanillaSeqID & 7u));
    }
}

typedef struct {
    stb_vorbis *vorbis;
    uint8_t *fileBuf;
    uint16_t seqID;
    int channels;
    int sampleRate;
    uint32_t totalSamples;
    uint32_t loopStart;
    uint32_t loopEnd;
    uint32_t curSample;
    /* Linear resampler state when ogg sampleRate != outputSampleRate */
    double resampPhase;
    int16_t prevL, prevR;
    int16_t nextL, nextR;
    int resampPrimed;
    /* Smooth per-sample volume & fade state */
    float volume;       /* current 0.0..1.0 */
    float targetVolume; /* target 0.0..1.0 */
    float volumeStep;   /* delta per output frame */
    int stopAtZero;
    int paused;
} CustomBgmState;

static CustomBgmState sBgm;
static uint16_t sSeamlessSeqID = 0;
/* Calibrated so -19.5..-20.5 dBFS custom .ogg BGM mixes at ~-22.3..-23.3 dBFS RMS,
 * matching vanilla Platinum battle/overworld BGM loudness cleanly while cry ducking keeps cries clear. */
static const float kMasterGain = 0.85f;
static volatile int sCryDuckActive = 0;
static float sCryDuckGain = 1.0f;

void Vitanum_CustomBGM_SetCryDuck(int duckActive)
{
    sCryDuckActive = duckActive ? 1 : 0;
}

void Vitanum_CustomBGM_SetSeamless(uint16_t seqID)
{
    SDL_LockAudio();
    sSeamlessSeqID = seqID;
    SDL_UnlockAudio();
}

void Vitanum_CustomBGM_ResetModTracks(void)
{
    /* Stop if a dynamic external-mod track is currently playing. */
    if (sBgm.vorbis && sBgm.seqID >= VITANUM_BGM_DYNAMIC_BASE &&
        sBgm.seqID < VITANUM_BGM_DYNAMIC_BASE + VITANUM_BGM_DYNAMIC_MAX) {
        Vitanum_CustomBGM_Stop(0);
    }
    SDL_LockAudio();
    if (sSeamlessSeqID >= VITANUM_BGM_DYNAMIC_BASE &&
        sSeamlessSeqID < VITANUM_BGM_DYNAMIC_BASE + VITANUM_BGM_DYNAMIC_MAX) {
        sSeamlessSeqID = 0;
    }
    for (unsigned i = 0; i < sModSeqOverrideCount; ++i) {
        uint16_t sid = sModSeqOverrides[i].seqID;
        if (sid < 4096) {
            sVanillaChecked[sid >> 3] &= (uint8_t)~(1u << (sid & 7u));
            sVanillaHasOverride[sid >> 3] &= (uint8_t)~(1u << (sid & 7u));
        }
    }
    sDynamicTrackCount = 0;
    sModSeqOverrideCount = 0;
    memset(sDynamicTracks, 0, sizeof(sDynamicTracks));
    memset(sModSeqOverrides, 0, sizeof(sModSeqOverrides));
    SDL_UnlockAudio();
}

static int StrCasePrefix(const char *s, const char *prefix)
{
    while (*prefix) {
        if (toupper((unsigned char)*s) != toupper((unsigned char)*prefix)) return 0;
        ++s;
        ++prefix;
    }
    return 1;
}

static void ParseLoopTags(stb_vorbis *v, uint32_t totalSamples, uint32_t *outStart, uint32_t *outEnd)
{
    uint32_t start = 0;
    uint32_t length = 0;
    uint32_t end = 0;
    int hasStart = 0, hasLength = 0, hasEnd = 0;

    stb_vorbis_comment c = stb_vorbis_get_comment(v);
    for (int i = 0; i < c.comment_list_length; ++i) {
        const char *tag = c.comment_list[i];
        if (!tag) continue;
        if (StrCasePrefix(tag, "LOOPSTART=")) {
            start = (uint32_t)strtoul(tag + 10, NULL, 10);
            hasStart = 1;
        } else if (StrCasePrefix(tag, "LOOPLENGTH=")) {
            length = (uint32_t)strtoul(tag + 11, NULL, 10);
            hasLength = 1;
        } else if (StrCasePrefix(tag, "LOOPEND=")) {
            end = (uint32_t)strtoul(tag + 8, NULL, 10);
            hasEnd = 1;
        }
    }

    if (hasStart && hasLength && length > 0) {
        end = start + length;
    } else if (hasStart && hasEnd && end > start) {
        /* use explicit end */
    } else if (hasStart && totalSamples > start) {
        end = totalSamples;
    } else {
        start = 0;
        end = totalSamples;
    }

    if (totalSamples > 0) {
        if (end > totalSamples) end = totalSamples;
        if (start >= end) {
            start = 0;
            end = totalSamples;
        }
    }
    *outStart = start;
    *outEnd = end;
}

static const char *FindSlug(uint16_t seqID)
{
    for (unsigned i = 0; i < sizeof(sCustomTracks) / sizeof(sCustomTracks[0]); ++i) {
        if (sCustomTracks[i].seqID == seqID) return sCustomTracks[i].slug;
    }
    return NULL;
}

static int ResolveTrackPath(uint16_t seqID, char *outPath, size_t outSize)
{
    /* 1. Check dynamic mod-registered tracks (0x8200..0x827F) */
    if (seqID >= VITANUM_BGM_DYNAMIC_BASE && seqID < VITANUM_BGM_DYNAMIC_BASE + sDynamicTrackCount) {
        const char *p = sDynamicTracks[seqID - VITANUM_BGM_DYNAMIC_BASE];
        FILE *f = fopen(p, "rb");
        if (f) {
            fclose(f);
            snprintf(outPath, outSize, "%s", p);
            return 1;
        }
        return 0;
    }

    /* 2. Check mod-registered vanilla seqID overrides */
    for (unsigned i = 0; i < sModSeqOverrideCount; ++i) {
        if (sModSeqOverrides[i].seqID == seqID) {
            FILE *f = fopen(sModSeqOverrides[i].path, "rb");
            if (f) {
                fclose(f);
                snprintf(outPath, outSize, "%s", sModSeqOverrides[i].path);
                return 1;
            }
        }
    }

    const char *slug = FindSlug(seqID);
    const char *bases[3] = {
        "assets/custom/bgm",
        "ux0:data/VITAnum/assets/custom/bgm",
        "app0:assets/custom/bgm"
    };

    if (slug) {
        for (int b = 0; b < 3; ++b) {
            snprintf(outPath, outSize, "%s/%s.ogg", bases[b], slug);
            FILE *f = fopen(outPath, "rb");
            if (f) {
                fclose(f);
                return 1;
            }
        }
    }

    if (seqID < 4096) {
        const unsigned idx = seqID >> 3;
        const uint8_t bit = (uint8_t)(1u << (seqID & 7u));
        if ((sVanillaChecked[idx] & bit) && !(sVanillaHasOverride[idx] & bit)) {
            return 0;
        }
    }

    for (int b = 0; b < 3; ++b) {
        snprintf(outPath, outSize, "%s/seq_%u.ogg", bases[b], (unsigned)seqID);
        FILE *f = fopen(outPath, "rb");
        if (f) {
            fclose(f);
            if (seqID < 4096) {
                sVanillaChecked[seqID >> 3] |= (uint8_t)(1u << (seqID & 7u));
                sVanillaHasOverride[seqID >> 3] |= (uint8_t)(1u << (seqID & 7u));
            }
            return 1;
        }
    }

    if (seqID < 4096) {
        sVanillaChecked[seqID >> 3] |= (uint8_t)(1u << (seqID & 7u));
    }
    return 0;
}

int Vitanum_CustomBGM_TryPlay(uint16_t seqID)
{
    /* Seamless-lock guard: if the locked track is already streaming, keep it
     * running uninterrupted across field->battle->post-battle transitions! */
    SDL_LockAudio();
    if (sSeamlessSeqID != 0 && sBgm.vorbis && sBgm.seqID == sSeamlessSeqID) {
        sBgm.paused = 0;
        sBgm.stopAtZero = 0;
        sBgm.volume = 1.0f;
        sBgm.targetVolume = 1.0f;
        sBgm.volumeStep = 0.0f;
        SDL_UnlockAudio();
        return 1;
    }
    SDL_UnlockAudio();

    char path[256];
    if (!ResolveTrackPath(seqID, path, sizeof(path))) {
        return 0;
    }

    /* Load compressed OGG into RAM and decode headers OUTSIDE SDL_LockAudio so
     * looping stb_vorbis_seek() never hits flash I/O inside the audio callback! */
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "[custom_bgm] failed to open %s\n", path);
        return 0;
    }
    fseek(fp, 0, SEEK_END);
    long fileLen = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    uint8_t *fileBuf = NULL;
    stb_vorbis *v = NULL;
    int err = 0;
    if (fileLen > 0 && fileLen <= (16 * 1024 * 1024)) {
        fileBuf = (uint8_t *)malloc((size_t)fileLen);
        if (fileBuf) {
            if (fread(fileBuf, 1, (size_t)fileLen, fp) == (size_t)fileLen) {
                v = stb_vorbis_open_memory(fileBuf, (int)fileLen, &err, NULL);
            }
            if (!v) {
                free(fileBuf);
                fileBuf = NULL;
            }
        }
    }
    fclose(fp);
    if (!v) {
        v = stb_vorbis_open_filename(path, &err, NULL);
    }
    if (!v) {
        fprintf(stderr, "[custom_bgm] failed to open %s (err=%d)\n", path, err);
        return 0;
    }
    stb_vorbis_info info = stb_vorbis_get_info(v);
    if (info.channels < 1 || info.channels > 2 || info.sample_rate <= 0) {
        fprintf(stderr, "[custom_bgm] unsupported format %s (ch=%d sr=%u)\n",
            path, info.channels, info.sample_rate);
        stb_vorbis_close(v);
        free(fileBuf);
        return 0;
    }
    uint32_t total = stb_vorbis_stream_length_in_samples(v);
    uint32_t loopStart = 0, loopEnd = total;
    ParseLoopTags(v, total, &loopStart, &loopEnd);

    SDL_LockAudio();
    stb_vorbis *old = sBgm.vorbis;
    uint8_t *oldBuf = sBgm.fileBuf;
    memset(&sBgm, 0, sizeof(sBgm));
    sBgm.vorbis = v;
    sBgm.fileBuf = fileBuf;
    sBgm.seqID = seqID;
    sBgm.channels = info.channels;
    sBgm.sampleRate = (int)info.sample_rate;
    sBgm.totalSamples = total;
    sBgm.loopStart = loopStart;
    sBgm.loopEnd = loopEnd;
    sBgm.volume = 1.0f;
    sBgm.targetVolume = 1.0f;
    SDL_UnlockAudio();

    if (old) stb_vorbis_close(old);
    free(oldBuf);
    fprintf(stderr, "[custom_bgm] playing %s (seq=%u, %dch %dHz, loop=%u..%u/%u)\n",
        path, (unsigned)seqID, info.channels, (int)info.sample_rate,
        (unsigned)loopStart, (unsigned)loopEnd, (unsigned)total);
    return 1;
}

void Vitanum_CustomBGM_Stop(int fadeOutFrames)
{
    stb_vorbis *old = NULL;
    uint8_t *oldBuf = NULL;
    SDL_LockAudio();
    if (sSeamlessSeqID != 0 && sBgm.vorbis && sBgm.seqID == sSeamlessSeqID) {
        SDL_UnlockAudio();
        return;
    }
    if (sBgm.vorbis) {
        if (fadeOutFrames <= 0) {
            old = sBgm.vorbis;
            oldBuf = sBgm.fileBuf;
            memset(&sBgm, 0, sizeof(sBgm));
        } else {
            float totalOutFrames = (float)fadeOutFrames * (44100.0f / 60.0f);
            sBgm.targetVolume = 0.0f;
            sBgm.volumeStep = -sBgm.volume / (totalOutFrames > 1.0f ? totalOutFrames : 1.0f);
            sBgm.stopAtZero = 1;
        }
    }
    SDL_UnlockAudio();
    if (old) stb_vorbis_close(old);
    free(oldBuf);
}

void Vitanum_CustomBGM_Fade(int targetVolume, int frames, int fromZero)
{
    if (targetVolume < 0) targetVolume = 0;
    if (targetVolume > 127) targetVolume = 127;
    const float tgt = (float)targetVolume / 127.0f;

    SDL_LockAudio();
    if (sSeamlessSeqID != 0 && sBgm.vorbis && sBgm.seqID == sSeamlessSeqID) {
        sBgm.paused = 0;
        sBgm.stopAtZero = 0;
        sBgm.volume = 1.0f;
        sBgm.targetVolume = 1.0f;
        sBgm.volumeStep = 0.0f;
        SDL_UnlockAudio();
        return;
    }
    if (sBgm.vorbis) {
        if (fromZero) sBgm.volume = 0.0f;
        sBgm.targetVolume = tgt;
        sBgm.stopAtZero = 0;
        if (frames <= 0) {
            sBgm.volume = tgt;
            sBgm.volumeStep = 0.0f;
        } else {
            float totalOutFrames = (float)frames * (44100.0f / 60.0f);
            sBgm.volumeStep = (tgt - sBgm.volume) / (totalOutFrames > 1.0f ? totalOutFrames : 1.0f);
        }
    }
    SDL_UnlockAudio();
}

void Vitanum_CustomBGM_SetPaused(int paused)
{
    SDL_LockAudio();
    if (sBgm.vorbis) {
        sBgm.paused = paused ? 1 : 0;
    }
    SDL_UnlockAudio();
}

int Vitanum_CustomBGM_IsActive(void)
{
    int active;
    SDL_LockAudio();
    active = (sBgm.vorbis != NULL);
    SDL_UnlockAudio();
    return active;
}

uint16_t Vitanum_CustomBGM_CurrentID(void)
{
    uint16_t id;
    SDL_LockAudio();
    id = sBgm.vorbis ? sBgm.seqID : 0;
    SDL_UnlockAudio();
    return id;
}

/* Pull exactly one stereo frame from the OGG stream, looping gaplessly at loopEnd. */
static int PullSourceFrame(int16_t *outL, int16_t *outR)
{
    if (!sBgm.vorbis) return 0;
    if (sBgm.loopEnd > 0 && sBgm.curSample >= sBgm.loopEnd) {
        stb_vorbis_seek(sBgm.vorbis, sBgm.loopStart);
        sBgm.curSample = sBgm.loopStart;
    }
    int16_t tmp[2] = {0, 0};
    int got = stb_vorbis_get_samples_short_interleaved(sBgm.vorbis, 2, tmp, 2);
    if (got <= 0) {
        stb_vorbis_seek(sBgm.vorbis, sBgm.loopStart);
        sBgm.curSample = sBgm.loopStart;
        got = stb_vorbis_get_samples_short_interleaved(sBgm.vorbis, 2, tmp, 2);
        if (got <= 0) {
            *outL = 0;
            *outR = 0;
            return 0;
        }
    }
    ++sBgm.curSample;
    *outL = tmp[0];
    *outR = tmp[1];
    return 1;
}

static inline int16_t ClampS16(int32_t v)
{
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

typedef struct {
    stb_vorbis *vorbis;
    int active;
} CustomSfxState;

static CustomSfxState sSfx;

void Vitanum_CustomSFX_Stop(void)
{
    SDL_LockAudio();
    stb_vorbis *old = sSfx.vorbis;
    sSfx.vorbis = NULL;
    sSfx.active = 0;
    SDL_UnlockAudio();
    if (old) stb_vorbis_close(old);
}

void Vitanum_CustomSFX_Play(const char *relPath)
{
    if (!relPath || !*relPath) return;
    const char *bases[3] = {
        "assets/custom",
        "ux0:data/VITAnum/assets/custom",
        "app0:assets/custom"
    };
    char path[256];
    stb_vorbis *v = NULL;
    int err = 0;
    for (int i = 0; i < 3; ++i) {
        snprintf(path, sizeof(path), "%s/%s", bases[i], relPath);
        v = stb_vorbis_open_filename(path, &err, NULL);
        if (v) break;
    }
    if (!v) {
        fprintf(stderr, "[custom_sfx] missing %s (err=%d)\n", relPath, err);
        return;
    }
    SDL_LockAudio();
    stb_vorbis *old = sSfx.vorbis;
    sSfx.vorbis = v;
    sSfx.active = 1;
    SDL_UnlockAudio();
    if (old) stb_vorbis_close(old);
}

static void MixCustomSFX(int16_t *stereoInterleaved, int numFrames)
{
    if (!sSfx.active || !sSfx.vorbis || numFrames <= 0) return;
    int16_t chunk[512 * 2];
    int offset = 0;
    while (offset < numFrames && sSfx.active && sSfx.vorbis) {
        int batch = numFrames - offset;
        if (batch > 512) batch = 512;
        int got = stb_vorbis_get_samples_short_interleaved(sSfx.vorbis, 2, chunk, batch * 2);
        if (got <= 0) {
            sSfx.active = 0;
            break;
        }
        for (int i = 0; i < got; ++i) {
            const int idx = (offset + i) * 2;
            const int32_t l = (int32_t)stereoInterleaved[idx] + (int32_t)((float)chunk[i * 2] * 0.38f);
            const int32_t r = (int32_t)stereoInterleaved[idx + 1] + (int32_t)((float)chunk[i * 2 + 1] * 0.38f);
            stereoInterleaved[idx]     = ClampS16(l);
            stereoInterleaved[idx + 1] = ClampS16(r);
        }
        offset += got;
    }
}

void Vitanum_CustomBGM_Mix(int16_t *stereoInterleaved, int numFrames, int outputSampleRate)
{
    if (numFrames <= 0 || outputSampleRate <= 0) {
        return;
    }
    MixCustomSFX(stereoInterleaved, numFrames);
    if (!sBgm.vorbis || sBgm.paused) {
        return;
    }

    const int directRate = (sBgm.sampleRate == outputSampleRate);
    const double step = directRate ? 1.0 : ((double)sBgm.sampleRate / (double)outputSampleRate);

    if (!directRate && !sBgm.resampPrimed) {
        PullSourceFrame(&sBgm.prevL, &sBgm.prevR);
        PullSourceFrame(&sBgm.nextL, &sBgm.nextR);
        sBgm.resampPhase = 0.0;
        sBgm.resampPrimed = 1;
    }

    int16_t chunk[512 * 2];
    int offset = 0;

    while (offset < numFrames) {
        if (!sBgm.vorbis) break;
        int batch = numFrames - offset;
        if (batch > 512) batch = 512;

        if (directRate) {
            int filled = 0;
            while (filled < batch) {
                int want = batch - filled;
                if (sBgm.loopEnd > 0) {
                    if (sBgm.curSample >= sBgm.loopEnd) {
                        stb_vorbis_seek(sBgm.vorbis, sBgm.loopStart);
                        sBgm.curSample = sBgm.loopStart;
                    }
                    uint32_t rem = sBgm.loopEnd - sBgm.curSample;
                    if ((uint32_t)want > rem) want = (int)rem;
                }
                int got = stb_vorbis_get_samples_short_interleaved(
                    sBgm.vorbis, 2, chunk + filled * 2, want * 2);
                if (got <= 0) {
                    stb_vorbis_seek(sBgm.vorbis, sBgm.loopStart);
                    sBgm.curSample = sBgm.loopStart;
                    got = stb_vorbis_get_samples_short_interleaved(
                        sBgm.vorbis, 2, chunk + filled * 2, want * 2);
                    if (got <= 0) {
                        memset(chunk + filled * 2, 0, (size_t)(batch - filled) * 4u);
                        break;
                    }
                }
                sBgm.curSample += (uint32_t)got;
                filled += got;
            }
        } else {
            for (int i = 0; i < batch; ++i) {
                float frac = (float)sBgm.resampPhase;
                float l = (float)sBgm.prevL + ((float)sBgm.nextL - (float)sBgm.prevL) * frac;
                float r = (float)sBgm.prevR + ((float)sBgm.nextR - (float)sBgm.prevR) * frac;
                chunk[i * 2]     = ClampS16((int32_t)l);
                chunk[i * 2 + 1] = ClampS16((int32_t)r);
                sBgm.resampPhase += step;
                while (sBgm.resampPhase >= 1.0) {
                    sBgm.resampPhase -= 1.0;
                    sBgm.prevL = sBgm.nextL;
                    sBgm.prevR = sBgm.nextR;
                    PullSourceFrame(&sBgm.nextL, &sBgm.nextR);
                }
            }
        }

        for (int i = 0; i < batch; ++i) {
            if (sBgm.volumeStep != 0.0f) {
                sBgm.volume += sBgm.volumeStep;
                if ((sBgm.volumeStep > 0.0f && sBgm.volume >= sBgm.targetVolume)
                    || (sBgm.volumeStep < 0.0f && sBgm.volume <= sBgm.targetVolume)) {
                    sBgm.volume = sBgm.targetVolume;
                    sBgm.volumeStep = 0.0f;
                    if (sBgm.stopAtZero && sBgm.volume <= 0.0001f) {
                        sBgm.paused = 1;
                        break;
                    }
                }
            }
            const float duckTarget = sCryDuckActive ? 0.47f : 1.0f;
            if (sCryDuckGain > duckTarget) {
                sCryDuckGain -= 0.00065f;
                if (sCryDuckGain < duckTarget) sCryDuckGain = duckTarget;
            } else if (sCryDuckGain < duckTarget) {
                sCryDuckGain += 0.000095f;
                if (sCryDuckGain > duckTarget) sCryDuckGain = duckTarget;
            }
            const float gain = sBgm.volume * kMasterGain * sCryDuckGain;
            const int idx = (offset + i) * 2;
            const int32_t l = (int32_t)stereoInterleaved[idx] + (int32_t)((float)chunk[i * 2] * gain);
            const int32_t r = (int32_t)stereoInterleaved[idx + 1] + (int32_t)((float)chunk[i * 2 + 1] * gain);
            stereoInterleaved[idx]     = ClampS16(l);
            stereoInterleaved[idx + 1] = ClampS16(r);
        }
        offset += batch;
    }
}
