#ifndef VITANUM_DS_FOCUS_H
#define VITANUM_DS_FOCUS_H

#include "view.h"

#ifdef __cplusplus
extern "C" {
#endif

enum VitanumFocusMode {
    VITANUM_FOCUS_NONE,
    VITANUM_FOCUS_BERRY,
    VITANUM_FOCUS_MAIN,
    VITANUM_FOCUS_MAIN_WITH_DETAIL,
    VITANUM_FOCUS_TOUCH,
    VITANUM_FOCUS_TOUCH_WITH_DETAIL,
    VITANUM_FOCUS_CHAT,
    VITANUM_FOCUS_ROWAN,
    VITANUM_FOCUS_DECORATION,
    VITANUM_FOCUS_TRAP,
    VITANUM_FOCUS_BLOW_TRAP,
    VITANUM_FOCUS_WOBBUFFET,
    VITANUM_FOCUS_SIGNATURE,
    VITANUM_FOCUS_HALL,
    VITANUM_FOCUS_FACTORY,
    VITANUM_FOCUS_GEONET,
    VITANUM_FOCUS_MAIL,
};

enum { VITANUM_FOCUS_LABEL_W = 64, VITANUM_FOCUS_LABEL_H = 34 };

typedef struct {
    VitanumViewport original;
    VitanumViewport vita;
} VitanumFocusRegion;

static inline unsigned Vitanum_FocusRegions(int mode, const VitanumFocusRegion **regions)
{
    static const VitanumFocusRegion rowan[] = {
        {{96, 64, 48, 32}, {848, 196, 104, 70}},
        {{96, 104, 48, 32}, {848, 282, 104, 70}},
    };
    static const VitanumFocusRegion chat[] = {
        {{24, 24, 88, 56}, {6, 140, 108, 69}},
        {{24, 112, 88, 56}, {6, 224, 108, 69}},
        {{176, 40, 32, 32}, {864, 140, 72, 72}},
        {{176, 120, 32, 32}, {864, 226, 72, 72}},
    };
    static const VitanumFocusRegion wobbuffet[] = {
        {{144, 8, 80, 16}, {6, 142, 108, 22}},
        {{8, 112, 80, 16}, {6, 316, 108, 22}},
        {{168, 112, 80, 16}, {846, 316, 108, 22}},
    };
    if (mode == VITANUM_FOCUS_ROWAN) {
        *regions = rowan;
        return sizeof(rowan) / sizeof(*rowan);
    }
    if (mode == VITANUM_FOCUS_CHAT) {
        *regions = chat;
        return sizeof(chat) / sizeof(*chat);
    }
    if (mode == VITANUM_FOCUS_WOBBUFFET) {
        *regions = wobbuffet;
        return sizeof(wobbuffet) / sizeof(*wobbuffet);
    }
    *regions = 0;
    return 0;
}

static inline bool Vitanum_FocusHasDetail(int mode)
{
    return mode == VITANUM_FOCUS_MAIN_WITH_DETAIL || mode == VITANUM_FOCUS_TOUCH_WITH_DETAIL
        || mode == VITANUM_FOCUS_CHAT || mode == VITANUM_FOCUS_WOBBUFFET
        || mode == VITANUM_FOCUS_GEONET || mode == VITANUM_FOCUS_MAIL;
}

static inline bool Vitanum_FocusUsesSub(int mode, bool detail, bool mainOnTop)
{
    const bool touchEngine = mode == VITANUM_FOCUS_TOUCH || mode == VITANUM_FOCUS_TOUCH_WITH_DETAIL
        || mode == VITANUM_FOCUS_WOBBUFFET || mode == VITANUM_FOCUS_SIGNATURE
        || mode == VITANUM_FOCUS_GEONET;
    return (touchEngine && mainOnTop) != detail;
}

int Vitanum_FocusedMode(void);
int Vitanum_FocusInput(unsigned *buttons, unsigned *brief, int x, int y, VitanumTouchPoint *point);
void Vitanum_FocusModal(int mode, int active);
const uint32_t *Vitanum_FocusLabelPixels(int mode);

#ifdef __cplusplus
}
#endif
#endif
