#ifndef VITANUM_FIRST_RUN_SETTINGS_H
#define VITANUM_FIRST_RUN_SETTINGS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint32_t choices[4]; } VitanumFirstRunSettings;
bool Vitanum_ReadFirstRunSettings(const char *path, VitanumFirstRunSettings *settings);
bool Vitanum_WriteFirstRunSettings(const char *path, const VitanumFirstRunSettings *settings);
/* UI order Normal, Slow, Fast, Instant -> original saved option values. */
unsigned Vitanum_FirstRunTextOption(const VitanumFirstRunSettings *settings);
#endif
