#ifndef VITANUM_MOD_LOADER_H
#define VITANUM_MOD_LOADER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Script ID ranges reserved for data-driven external mods (disjoint from 0xF200..0xF4FF). */
#define VITANUM_MOD_SCRIPT_NPC_BASE     0xF500u
#define VITANUM_MOD_SCRIPT_TRAINER_BASE 0xF600u
#define VITANUM_MOD_SCRIPT_WILD_BASE    0xF700u
#define VITANUM_MOD_LOCAL_ID_BASE       230u
#define VITANUM_MOD_LOCAL_ID_MAX        253u

/* Summary of a discovered mod pack in the mods/ directory. */
typedef struct VitanumModInfo {
    char id[48];
    char name[64];
    char author[64];
    char version[24];
    char description[96];
    int enabled;
    int npcCount;
    int trainerCount;
    int wildCount;
    int narcCount;
    int bgmCount;
} VitanumModInfo;

/* Initializes the mod loader once on first use, scanning:
 *   1. ux0:data/VITAnum/mods/  (PS Vita)
 *   2. mods/                   (PC / Vita3K / local workspace)
 * Safe to call repeatedly (no-op after init). */
void VitanumMod_Init(void);

/* Frees cached mod data, rescans the mods/ folder, and remounts enabled packs. */
void VitanumMod_Reload(void);

/* Returns total number of discovered mod packs (both enabled and disabled). */
int VitanumMod_GetModCount(void);

/* Returns number of enabled mod packs currently mounted. */
int VitanumMod_GetLoadedModCount(void);

/* Copies metadata for discovered mod pack [index] into *out. Returns 1 on success. */
int VitanumMod_GetModInfo(int index, VitanumModInfo *out);

/* Sets the pending enabled state (0 or 1) for discovered mod pack [index]. */
void VitanumMod_SetModEnabled(int index, int enabled);

/* Saves current mod enabled/disabled toggles to mods_config.ini and reloads active mods.
 * Returns 1 on success, 0 if writing mods_config.ini failed. */
int VitanumMod_SaveAndApplyConfig(void);

/* Display path of the mods folder for UI hints. */
const char *VitanumMod_GetModsDirDisplay(void);

/* Persistent named mod flags (stored separately from vanilla save.bin in mods_flags.ini). */
int  VitanumMod_GetFlag(const char *flagName);
void VitanumMod_SetFlag(const char *flagName, int value);

#ifdef __cplusplus
}
#endif

#endif /* VITANUM_MOD_LOADER_H */
