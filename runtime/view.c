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

bool Vitanum_RouteCenterTouch(int x, int y, bool lowerScreenVisible,
    bool rowanBallActive, VitanumTouchPoint *point)
{
    if ((!lowerScreenVisible && !rowanBallActive)
        || !Vitanum_MapCenterTouch(x, y, point)) return false;
    if (rowanBallActive) {
        point->x = 128;
        point->y = 100;
    }
    return true;
}

bool Vitanum_RouteDisplayContact(VitanumTouchContact *contact,int x,int y,
    bool lowerScreenVisible,bool rowanBallActive,VitanumTouchPoint *point)
{
    if (!contact || !point) return false;
    if (x<0 || y<0) { contact->held=contact->centerOwned=false;return false; }
    if (!contact->held) {
        contact->held=true;
        contact->lowerAtStart=lowerScreenVisible;
        contact->rowanAtStart=rowanBallActive;
        contact->centerOwned=Vitanum_RouteCenterTouch(x,y,lowerScreenVisible,rowanBallActive,point);
    }
    if (contact->lowerAtStart!=lowerScreenVisible || contact->rowanAtStart!=rowanBallActive)
        contact->centerOwned=false;
    return contact->centerOwned && Vitanum_RouteCenterTouch(x,y,lowerScreenVisible,rowanBallActive,point);
}
