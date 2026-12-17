#ifndef VITANUM_PRESS_START_H
#define VITANUM_PRESS_START_H

#include <stdint.h>

typedef struct VitanumTitleImage {
    uint32_t *pixels;
    int width;
    int height;
} VitanumTitleImage;

typedef struct VitanumTitleArt {
    VitanumTitleImage logo;
    VitanumTitleImage prompt;
    VitanumTitleImage copyright;
    unsigned revision;
} VitanumTitleArt;

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_LoadPressStartArt(const void *promptWindow);
void Vitanum_ClearPressStartArt(void);
const VitanumTitleArt *Vitanum_GetPressStartArt(void);
void Vitanum_ShowPressStart(int active, int showPrompt);
#ifdef __cplusplus
}
#endif

#endif
