#ifndef VITANUM_VIEW_H
#define VITANUM_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int x, y, width, height; } VitanumViewport;
typedef struct { uint16_t x, y; } VitanumTouchPoint;

/* Shared by the renderer and menu/touch routing; there is no resize setter. */
extern const VitanumViewport VITANUM_CENTER_VIEW;

/* Map display pixels to original DS coordinates. The caller chooses which
 * visible menu receives the touch; touches outside the center are rejected. */
bool Vitanum_MapCenterTouch(int x, int y, VitanumTouchPoint *point);

#ifdef __cplusplus
}
#endif

#endif
