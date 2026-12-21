#ifndef VITANUM_POFFIN_CASE_VIEW_H
#define VITANUM_POFFIN_CASE_VIEW_H

enum {
    VITANUM_POFFIN_VIEW_OFF,
    VITANUM_POFFIN_VIEW_CASE,
    VITANUM_POFFIN_VIEW_ACTION,
    VITANUM_POFFIN_VIEW_DISCARD,
    VITANUM_POFFIN_VIEW_FEED,
};

enum {
    VITANUM_POFFIN_FILTER_DS_X = 30,
    VITANUM_POFFIN_FILTER_DS_Y = 30,
    VITANUM_POFFIN_FILTER_DS_W = 196,
    VITANUM_POFFIN_FILTER_DS_H = 153,
    VITANUM_POFFIN_FILTER_X = 566,
    VITANUM_POFFIN_FILTER_Y = 209,
    VITANUM_POFFIN_FILTER_W = 372,
    VITANUM_POFFIN_FILTER_H = 290,
};

static inline int Vitanum_MapPoffinFilters(int x, int y, int *dsX, int *dsY)
{
    x -= VITANUM_POFFIN_FILTER_X;
    y -= VITANUM_POFFIN_FILTER_Y;
    if (x < 0 || y < 0 || x >= VITANUM_POFFIN_FILTER_W || y >= VITANUM_POFFIN_FILTER_H)
        return 0;
    *dsX = VITANUM_POFFIN_FILTER_DS_X + x * VITANUM_POFFIN_FILTER_DS_W / VITANUM_POFFIN_FILTER_W;
    *dsY = VITANUM_POFFIN_FILTER_DS_Y + y * VITANUM_POFFIN_FILTER_DS_H / VITANUM_POFFIN_FILTER_H;
    return 1;
}

#ifdef __cplusplus
extern "C" {
#endif
void Vitanum_SetPoffinCaseView(int mode);
int Vitanum_PoffinCaseView(void);
#ifdef __cplusplus
}
#endif

#endif
