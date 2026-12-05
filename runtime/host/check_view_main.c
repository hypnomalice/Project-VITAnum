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
    puts("Fixed center/touch mapping passed all 522240 display pixels; every DS touch coordinate remains reachable.");
    return 0;
}
