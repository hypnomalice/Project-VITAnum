#ifndef VITANUM_ACTING_VIEW_H
#define VITANUM_ACTING_VIEW_H

enum {
    VITANUM_ACTING_STAGE = 0,
    VITANUM_ACTING_MOVES = 2,
    VITANUM_ACTING_JUDGES = 3,
    VITANUM_ACTING_CONTROL_COUNT = 4,
};

typedef struct VitanumActingRect {
    int x, y, w, h;
} VitanumActingRect;

typedef struct VitanumActingControl {
    VitanumActingRect art, screen;
    int touchX, touchY;
} VitanumActingControl;

static const VitanumActingControl VITANUM_ACTING_MOVE_CARDS[VITANUM_ACTING_CONTROL_COUNT] = {
    {{7,   7, 114, 89}, {24,  382, 222, 154},  64,  52},
    {{135, 7, 114, 89}, {254, 382, 222, 154}, 192,  52},
    {{7, 103, 114, 89}, {484, 382, 222, 154},  64, 148},
    {{135,103,114, 89}, {714, 382, 222, 154}, 192, 148},
};

static const VitanumActingControl VITANUM_ACTING_JUDGE_CARDS[VITANUM_ACTING_CONTROL_COUNT] = {
    {{0,   7,  81, 122}, {24,  382, 210, 154},  40, 68},
    {{87,  7,  82, 122}, {248, 382, 210, 154}, 128, 68},
    {{175, 7,  81, 122}, {472, 382, 210, 154}, 215, 68},
    {{0, 135, 256,  57}, {714, 410, 222,  98}, 128, 164},
};

static inline int Vitanum_ActingControlAt(const VitanumActingControl *controls, int x, int y)
{
    for (int i = 0; i < VITANUM_ACTING_CONTROL_COUNT; ++i) {
        const VitanumActingRect *rect = &controls[i].screen;
        if (x >= rect->x && x < rect->x + rect->w && y >= rect->y && y < rect->y + rect->h)
            return i;
    }
    return -1;
}

#ifdef __cplusplus
extern "C" {
#endif
int Vitanum_ActingActive(void);
int Vitanum_ActingMenu(void);
void Vitanum_SetActingActive(int active);
void Vitanum_SetActingMenu(int menu);
void Vitanum_SetActingRoster(int visible);
#ifdef __cplusplus
}
#endif

#endif
