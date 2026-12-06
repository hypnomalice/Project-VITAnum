#include "view.h"
#include <stdio.h>

static unsigned coverage[192][256];

int main(void)
{
    const VitanumViewport view = VITANUM_CENTER_VIEW;
    if (view.x != 120 || view.y != 2 || view.width != 720 || view.height != 540) return 1;
    VitanumTouchPoint point;
    for (int y = 0; y < 544; ++y) {
        for (int x = 0; x < 960; ++x) {
            const bool inside = x >= 120 && x < 840 && y >= 2 && y < 542;
            const bool mapped = Vitanum_MapCenterTouch(x, y, &point);
            if (mapped != inside) return 1;
            if (mapped) {
                if (point.x >= 256 || point.y >= 192) return 1;
                coverage[point.y][point.x]++;
            }
            // No tap leaks into the hidden lower screen outside the tutorial.
            if (Vitanum_RouteCenterTouch(x, y, false, false, &point)) return 1;
            if (Vitanum_RouteCenterTouch(x, y, false, true, &point) != inside) return 1;
            if (inside && (point.x != 128 || point.y != 100)) return 1;
            VitanumTouchPoint normal;
            if (Vitanum_RouteCenterTouch(x, y, true, false, &point) != mapped) return 1;
            if (mapped && (!Vitanum_MapCenterTouch(x, y, &normal)
                || point.x != normal.x || point.y != normal.y)) return 1;
        }
    }
    for (int y = 0; y < 192; ++y) {
        for (int x = 0; x < 256; ++x) {
            if (!coverage[y][x]) return 1;
        }
    }
    if (!Vitanum_MapCenterTouch(120, 2, &point) || point.x != 0 || point.y != 0) return 1;
    if (!Vitanum_MapCenterTouch(839, 541, &point) || point.x != 255 || point.y != 191) return 1;
    if (Vitanum_MapCenterTouch(-1, 2, &point) || Vitanum_MapCenterTouch(120, 544, &point)) return 1;
    if (Vitanum_MapCenterTouch(120, 2, NULL)) return 1;
    if (Vitanum_RouteCenterTouch(480, 272, false, true, NULL)) return 1;
    VitanumTouchContact contact={0};
    // A held column tap/drag cannot become an item tap in the newly opened Bag.
    if (Vitanum_RouteDisplayContact(&contact,60,120,false,false,&point)) return 1;
    if (Vitanum_RouteDisplayContact(&contact,300,80,true,false,&point)) return 1;
    Vitanum_RouteDisplayContact(&contact,-1,-1,true,false,&point);
    if (!Vitanum_RouteDisplayContact(&contact,300,80,true,false,&point)) return 1;
    if (!Vitanum_RouteDisplayContact(&contact,600,400,true,false,&point)) return 1;
    // Returning and reopening a surface still requires a new contact.
    if (Vitanum_RouteDisplayContact(&contact,600,400,false,false,&point)) return 1;
    if (Vitanum_RouteDisplayContact(&contact,600,400,true,false,&point)) return 1;
    Vitanum_RouteDisplayContact(&contact,-1,-1,false,false,&point);
    if (!Vitanum_RouteDisplayContact(&contact,480,272,false,true,&point) || point.x!=128 || point.y!=100) return 1;
    if (Vitanum_RouteDisplayContact(&contact,480,272,false,false,&point)) return 1;
    puts("Fixed center/touch mapping passed all 522240 display pixels; every DS touch coordinate remains reachable.");
    puts("Rowan's entire center targets the original ball button; borders, side columns and other scenes remain isolated.");
    return 0;
}
