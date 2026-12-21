#ifndef VITANUM_UNDERGROUND_RADAR_VIEW_H
#define VITANUM_UNDERGROUND_RADAR_VIEW_H

enum {
    VITANUM_RADAR_X = 653, VITANUM_RADAR_Y = 258,
    VITANUM_RADAR_W = 288, VITANUM_RADAR_H = 268,
};

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_UndergroundRadarInput(unsigned buttons, int x, int y, int allow, int *captureTouch);
void Vitanum_SetUndergroundRadarReady(int ready);
int Vitanum_TakeUndergroundRadarPulse(void);
#ifdef __cplusplus
}
#endif

#endif
