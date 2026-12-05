#include "view.h"

const VitanumViewport VITANUM_CENTER_VIEW = { 120, 2, 720, 540 };

bool Vitanum_MapCenterTouch(int x, int y, VitanumTouchPoint *point)
{
    const VitanumViewport *view = &VITANUM_CENTER_VIEW;
    if (!point || x < view->x || y < view->y
        || x >= view->x + view->width || y >= view->y + view->height) {
        return false;
    }
    point->x = (uint16_t)((x - view->x) * 256 / view->width);
    point->y = (uint16_t)((y - view->y) * 192 / view->height);
    return true;
}
