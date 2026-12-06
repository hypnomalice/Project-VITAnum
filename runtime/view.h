#ifndef VITANUM_VIEW_H
#define VITANUM_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int x, y, width, height; } VitanumViewport;
typedef struct { uint16_t x, y; } VitanumTouchPoint;
typedef struct { bool held, centerOwned, lowerAtStart, rowanAtStart; } VitanumTouchContact;

/* Shared by the renderer and menu/touch routing; there is no resize setter. */
extern const VitanumViewport VITANUM_CENTER_VIEW;

/* Map display pixels to original DS coordinates. The caller chooses which
 * visible menu receives the touch; touches outside the center are rejected. */
bool Vitanum_MapCenterTouch(int x, int y, VitanumTouchPoint *point);

/* Rowan's Poké Ball tutorial receives a central tap at its original button.
 * Other scenes receive DS coordinates only while the lower screen is visible. */
bool Vitanum_RouteCenterTouch(int x, int y, bool lowerScreenVisible,
    bool rowanBallActive, VitanumTouchPoint *point);
/* Keep a physical contact with its starting surface until pen-up. A held
 * side-button tap must not become a fresh tap in the child menu it opens. */
bool Vitanum_RouteDisplayContact(VitanumTouchContact *contact,int x,int y,
    bool lowerScreenVisible,bool rowanBallActive,VitanumTouchPoint *point);

#ifdef __cplusplus
}
#endif

#endif
