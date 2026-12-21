#ifndef VITANUM_DANCE_VIEW_H
#define VITANUM_DANCE_VIEW_H

enum {
    VITANUM_DANCE_BEAT_X = 205,
    VITANUM_DANCE_BEAT_W = 550,
    VITANUM_DANCE_PAD_Y = 490,
    VITANUM_DANCE_PAD_SIZE = 88,
    VITANUM_DANCE_PAD_COUNT = 4,
};

typedef struct VitanumDancePad {
    int x;
    int sourceX, sourceY;
    int touchX, touchY;
} VitanumDancePad;

// The original 80-pixel square crops and the centers of the game's four touch targets.
static const VitanumDancePad VITANUM_DANCE_PADS[VITANUM_DANCE_PAD_COUNT] = {
    {52,   8,  40,  48,  80},
    {154,  88,  0, 128,  40},
    {806,  88, 96, 128, 136},
    {908, 168, 40, 208,  80},
};

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_DanceActive(void);
int Vitanum_DanceControls(void);
void Vitanum_SetDanceActive(int active);
void Vitanum_SetDanceControls(int visible);
int Vitanum_DanceMarkerX(int nativeX);
#ifdef __cplusplus
}
#endif

#endif
