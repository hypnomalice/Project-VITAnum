#ifndef VITANUM_TOWN_MAP_VIEW_H
#define VITANUM_TOWN_MAP_VIEW_H

#include <stdint.h>

enum {
    TOWN_VITA_ACTIVE = 1, TOWN_VITA_ZOOM = 2, TOWN_VITA_FLY = 4,
    TOWN_VITA_ELIGIBLE = 8, TOWN_VITA_CONFIRM = 16, TOWN_VITA_WALL = 32,
    TOWN_VITA_LOCKED = 64, TOWN_VITA_TRANSITION = 128,
};
enum {
    TOWN_MAP_SRC_X = 17, TOWN_MAP_SRC_Y = 1, TOWN_MAP_SRC_W = 222, TOWN_MAP_SRC_H = 162,
    TOWN_MAP_X = 12, TOWN_MAP_Y = 3, TOWN_MAP_SCALE = 3, TOWN_MAP_PANEL_X = 684,
    TOWN_MAP_PANEL_W = 276, TOWN_MAP_PANEL_H = 544, TOWN_MAP_FOOTER_Y = 495,
    TOWN_MAP_ACTION_Y = 394, TOWN_MAP_CONFIRM_X = 710, TOWN_MAP_CONFIRM_Y = 348,
    TOWN_MAP_CONFIRM_W = 108, TOWN_MAP_CONFIRM_H = 84, TOWN_MAP_NO_X = 822,
};

typedef struct {
    unsigned state, revision;
    const uint32_t *pixels;
    const uint32_t *cursor;
    int cursorX, cursorY;
} VitanumTownMapFrame;

#ifdef __cplusplus
extern "C" {
#endif
const VitanumTownMapFrame *Vitanum_TownMapFrame(void);
unsigned Vitanum_TownMapMode(void);
int Vitanum_TownMapContact(int *x, int *y);
#ifdef __cplusplus
}
#endif

#endif
