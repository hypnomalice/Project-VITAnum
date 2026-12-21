#ifndef VITANUM_ASSETS_H
#define VITANUM_ASSETS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Verify the supported dump before extracting its resources to directory/assets. */
int Vitanum_HasVerifiedGameData(const char *rom, const char *directory);
int Vitanum_ImportGameData(const char *rom, const char *directory, char *error, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
