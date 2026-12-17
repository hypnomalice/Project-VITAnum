#ifndef VITANUM_CUSTOM_BGM_H
#define VITANUM_CUSTOM_BGM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Dedicated custom BGM ID range (outside Platinum's 0..2132 SDAT sequence table). */
enum VitanumCustomBGMID {
    VITANUM_BGM_BASE              = 0x8000,
    VITANUM_BGM_REPLICANT_VILLAGE = 0x8001, /* Song of the Ancients (Devola) */
    VITANUM_BGM_REPLICANT_LIBRARY = 0x8002, /* Song of the Ancients (Popola / Library) */
    VITANUM_BGM_RINAS_ROOM        = 0x8003, /* Rina's Room */
    VITANUM_BGM_RUINED_CITY       = 0x8004, /* Drakengard 3 Ruined City */
    VITANUM_BGM_STELLAR_COMET     = 0x8005, /* Suisei / Jirachi Stellar Comet */
    VITANUM_BGM_DEVILS_PALM       = 0x8006, /* Devil's Palm */
    VITANUM_BGM_CAVE_KAINE        = 0x8007, /* Lunar Tear Cave & Kaine Seamless Theme */
    VITANUM_BGM_PEAK_WIND         = 0x8008, /* Mt. Coronet Peak Ambient Wind (Accord Post-Credits) */

    VITANUM_BGM_BATTLE_ZERO       = 0x8010, /* Zero (Drakengard 3) */
    VITANUM_BGM_BATTLE_AIZEN      = 0x8011, /* Aizen Sosuke (BLEACH) */
    VITANUM_BGM_BATTLE_RUKIA      = 0x8012, /* Rukia Kuchiki (BLEACH) */
    VITANUM_BGM_BATTLE_RINA       = 0x8013, /* Rina Tennoji (Nijigasaki) */
    VITANUM_BGM_BATTLE_YOHANE     = 0x8014, /* Yohane / Yoshiko Tsushima */
    VITANUM_BGM_BATTLE_EVILTWIN   = 0x8015, /* Evil*Twin Ki-sikil & Lil-la */
    VITANUM_BGM_BATTLE_DEOXYS     = 0x8016, /* Battle! Deoxys (Original Emerald Song 551) */
    VITANUM_BGM_FARAWAY_ISLAND    = 0x8017, /* Faraway Island / Southern Island (Original Emerald Song 381) */
    VITANUM_BGM_BATTLE_MEW        = 0x8018, /* Battle! Mew (Original Emerald Song 553) */
    VITANUM_BGM_BATTLE_REBORN_GYM = 0x8019, /* Pokemon Reborn Gym Leader (Victoria & Serra) */
    VITANUM_BGM_BATTLE_ZINNIA     = 0x801A, /* Battle! Lorekeeper Zinnia (Sky Pillar) */
    VITANUM_BGM_BATTLE_RAYQUAZA   = 0x801B, /* Battle! Rayquaza (Original Emerald Weather Trio) */
    VITANUM_BGM_SKY_PILLAR        = 0x801C, /* Sky Pillar Overworld (Original Emerald Song 406) */
};

/* Attempts to start a custom OGG BGM for seqID (either a VITANUM_BGM_* ID or an
 * explicit assets/custom/bgm/seq_<id>.ogg override). Returns 1 if handled. */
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
