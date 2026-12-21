#ifndef VITANUM_ARCADE_VIEW_H
#define VITANUM_ARCADE_VIEW_H

#include <stdint.h>

enum {
    VITANUM_ARCADE_STOP_X = 900,
    VITANUM_ARCADE_STOP_Y = 252,
    VITANUM_ARCADE_STOP_SIZE = 116,
    VITANUM_ARCADE_LABEL_W = 48,
    VITANUM_ARCADE_LABEL_H = 16,
};

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_ArcadeActive(void);
void Vitanum_SetArcadeActive(int active);
int Vitanum_ArcadeStopReady(void);
void Vitanum_SetArcadeStopReady(int ready);
const uint32_t *Vitanum_ArcadeLabelPixels(void);
#ifdef __cplusplus
}
#endif

#endif
