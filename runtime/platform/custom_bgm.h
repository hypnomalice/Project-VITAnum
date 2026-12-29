#ifndef VITANUM_CUSTOM_BGM_H
#define VITANUM_CUSTOM_BGM_H

#include <stdint.h>
#include "private_mod_detect.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Dedicated custom BGM ID range (outside Platinum's 0..2132 SDAT sequence table). */
enum VitanumCustomBGMID {
    VITANUM_BGM_BASE              = 0x8000,
#if VITANUM_HAS_PRIVATE_MOD
#include "../../local-mods/private/code/private_bgm_ids.inc"
#endif
};

/* Dedicated custom BGM ID range (outside Platinum's 0..2132 SDAT sequence table).
 * 0x8200..0x82FF are dynamically allocated by Vitanum_CustomBGM_RegisterTrackPath(). */
#define VITANUM_BGM_DYNAMIC_BASE 0x8200u
#define VITANUM_BGM_DYNAMIC_MAX  128u

/* Registers an arbitrary .ogg file path from an external mod pack and returns a
 * dynamic seqID (0x8200..0x827F), or 0 on failure. Deduplicates identical paths. */
uint16_t Vitanum_CustomBGM_RegisterTrackPath(const char *fullPath);

/* Registers a mod-supplied .ogg override for any vanilla Platinum SDAT seqID (0..4095). */
void Vitanum_CustomBGM_RegisterSeqOverride(uint16_t vanillaSeqID, const char *fullPath);

/* Clears all dynamically registered external-mod tracks and vanilla seqID overrides
 * (called when reloading external mods from the Main Menu). */
void Vitanum_CustomBGM_ResetModTracks(void);

/* Attempts to start a custom OGG BGM for seqID (either a VITANUM_BGM_* ID, a dynamic
 * mod track ID, or an explicit assets/custom/bgm/seq_<id>.ogg override). Returns 1 if handled. */
int Vitanum_CustomBGM_TryPlay(uint16_t seqID);

/* Stops the active custom BGM immediately (fadeOutFrames <= 0) or fades out over
 * the given number of 60fps DS frames. */
void Vitanum_CustomBGM_Stop(int fadeOutFrames);

/* Fades custom BGM volume to targetVolume (0..127 Platinum scale) over frames. */
void Vitanum_CustomBGM_Fade(int targetVolume, int frames, int fromZero);

/* Pauses or resumes custom BGM (e.g. during item/heal fanfares). */
void Vitanum_CustomBGM_SetPaused(int paused);

/* Smoothly ducks custom BGM while a Pokemon cry is playing so cries stay clear. */
void Vitanum_CustomBGM_SetCryDuck(int duckActive);

int Vitanum_CustomBGM_IsActive(void);
uint16_t Vitanum_CustomBGM_CurrentID(void);

/* Locks a custom BGM ID so encounter transitions / battle start / victory
 * fanfares never stop, fade, or restart it until unlocked (seqID = 0). */
void Vitanum_CustomBGM_SetSeamless(uint16_t seqID);

/* Called from SIM_Audio_Callback (SDL audio thread) to mix custom stereo OGG
 * samples cleanly into Nitro's 16-bit signed interleaved PCM output buffer. */
void Vitanum_CustomBGM_Mix(int16_t *stereoInterleaved, int numFrames, int outputSampleRate);

/* Plays a one-shot stereo OGG SFX (e.g. "sfx/deoxys_triangle_beep.ogg") mixed
 * cleanly in SIM_Audio_Callback alongside Nitro audio & silent/active BGM. */
void Vitanum_CustomSFX_Play(const char *relPath);
void Vitanum_CustomSFX_Stop(void);

#ifdef __cplusplus
}
#endif

#endif /* VITANUM_CUSTOM_BGM_H */
