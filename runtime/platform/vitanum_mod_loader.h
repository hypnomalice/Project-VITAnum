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

/* Initializes the mod loader once on first use, scanning:
 *   1. ux0:data/VITAnum/mods/  (PS Vita)
 *   2. mods/                   (PC / Vita3K / local workspace)
 * Safe to call repeatedly (no-op after init). */
void VitanumMod_Init(void);

/* Returns number of enabled mod packs currently mounted. */
int VitanumMod_GetLoadedModCount(void);

/* Persistent named mod flags (stored separately from vanilla save.bin in mods_flags.ini). */
int  VitanumMod_GetFlag(const char *flagName);
void VitanumMod_SetFlag(const char *flagName, int value);

#ifdef __cplusplus
}
#endif

#endif /* VITANUM_MOD_LOADER_H */
