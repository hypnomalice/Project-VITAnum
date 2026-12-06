#ifndef VITANUM_FIRST_RUN_SETTINGS_H
#define VITANUM_FIRST_RUN_SETTINGS_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum VitanumQoLFlag {
    VITANUM_QOL_REUSABLE_TMS       = 1u << 0,
    VITANUM_QOL_BW2_REPEL          = 1u << 1,
    VITANUM_QOL_FAST_HP_BAR        = 1u << 2,
    VITANUM_QOL_BAG_HMS            = 1u << 3,
    VITANUM_QOL_INSTANT_HONEY      = 1u << 4,
    VITANUM_QOL_NO_TRADE_EVOS      = 1u << 5,
    VITANUM_QOL_ROWAN_STARTERS     = 1u << 6,
    VITANUM_QOL_PAL_PARK_FREE      = 1u << 7,
    VITANUM_QOL_DP_EXCLUSIVES      = 1u << 8,
    VITANUM_QOL_EVENT_LEGENDARIES  = 1u << 9,
    VITANUM_QOL_FOSSIL_TRADER      = 1u << 10,
    VITANUM_QOL_INSTANT_SPIRITOMB  = 1u << 11,
    VITANUM_QOL_NATURE_HINTS       = 1u << 12,
    VITANUM_QOL_ROUTE218_DITTO     = 1u << 13,
    VITANUM_QOL_FISHING_100        = 1u << 14,
    VITANUM_QOL_FAST_EGGS_256      = 1u << 15,
    VITANUM_QOL_DECAP_BATTLE_NAMES = 1u << 16,
    VITANUM_QOL_WIDESCREEN         = 1u << 17,
    VITANUM_QOL_CLASSIC_CONTROLS   = 1u << 18,
};

typedef struct {
    uint32_t choices[4];
    uint32_t qolMask;
} VitanumFirstRunSettings;

bool Vitanum_ReadFirstRunSettings(const char *path, VitanumFirstRunSettings *settings);
bool Vitanum_WriteFirstRunSettings(const char *path, const VitanumFirstRunSettings *settings);
/* UI order Normal, Slow, Fast, Instant -> original saved option values. */
unsigned Vitanum_FirstRunTextOption(const VitanumFirstRunSettings *settings);
void Vitanum_SetActiveQoLMask(uint32_t mask);
uint32_t Vitanum_GetActiveQoLMask(void);
bool Vitanum_QoLEnabled(uint32_t flag);

#ifdef __cplusplus
}
#endif
#endif
