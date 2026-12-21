#include "view.h"
#include <math.h>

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
        contact->miningAtStart=false;
        contact->lowerAtStart=lowerScreenVisible;
        contact->rowanAtStart=rowanBallActive;
        contact->centerOwned=Vitanum_RouteCenterTouch(x,y,lowerScreenVisible,rowanBallActive,point);
    }
    if (contact->miningAtStart || contact->lowerAtStart!=lowerScreenVisible || contact->rowanAtStart!=rowanBallActive)
        contact->centerOwned=false;
    return contact->centerOwned && Vitanum_RouteCenterTouch(x,y,lowerScreenVisible,rowanBallActive,point);
}

bool Vitanum_MapPoffinPrompt(int x, int y, VitanumTouchPoint *point)
{
    const int halfWidth = VITANUM_POFFIN_BUTTON_W / 2;
    const int yesX = x - (VITANUM_POFFIN_YES_X - halfWidth);
    const int noX = x - (VITANUM_POFFIN_NO_X - halfWidth);
    const int localY = y - VITANUM_POFFIN_BUTTON_Y;
    if (localY < 0 || localY >= VITANUM_POFFIN_BUTTON_H)
        return false;
    const bool yes = yesX >= 0 && yesX < VITANUM_POFFIN_BUTTON_W;
    if (!yes && (noX < 0 || noX >= VITANUM_POFFIN_BUTTON_W))
        return false;

    return Vitanum_MapCenterTouch(x, y, point);
}

void Vitanum_PoffinPromptBounds(unsigned button, uint8_t bounds[4])
{
    const int center = button == 0 ? VITANUM_POFFIN_YES_X : VITANUM_POFFIN_NO_X;
    const int left = center - VITANUM_POFFIN_BUTTON_W / 2;
    const int top = VITANUM_POFFIN_BUTTON_Y;
    VitanumTouchPoint first, last;
    Vitanum_MapCenterTouch(left, top, &first);
    Vitanum_MapCenterTouch(left + VITANUM_POFFIN_BUTTON_W - 1,
        top + VITANUM_POFFIN_BUTTON_H - 1, &last);
    bounds[0] = first.x;
    bounds[1] = first.y;
    bounds[2] = last.x + 1;
    bounds[3] = last.y + 1;
}

bool Vitanum_MapPoffinStick(int x, int y, VitanumTouchPoint *point)
{
    const int dx = x - 128;
    const int dy = y - 128;
    const int distanceSquared = dx * dx + dy * dy;
    if (distanceSquared < 32 * 32)
        return false;

    /* Keep the virtual stylus within the mixing ring. The native game
     * measures the direction and speed of the resulting arc. */
    const float scale = 42.0f / sqrtf(distanceSquared);
    point->x = 128 + (int)lroundf(dx * scale);
    point->y = 96 + (int)lroundf(dy * scale);
    return true;
}

const VitanumViewport VITANUM_SCRATCH_BOARD_DS = {29, 18, 199, 132};
const VitanumViewport VITANUM_SCRATCH_BOARD_VITA = {62, 100, 485, 324};
const VitanumViewport VITANUM_SCRATCH_FOOT_DS = {68, 160, 117, 32};
const VitanumViewport VITANUM_SCRATCH_FOOT_VITA = {373, 448, 174, 48};
const VitanumViewport VITANUM_SCRATCH_FULL_VITA = {38, 82, 540, 416};
const VitanumViewport VITANUM_SCRATCH_PICK_VITA = {120, 0, 720, 500};

static bool MapViewRect(VitanumViewport from, VitanumViewport to, int x, int y,
    VitanumTouchPoint *point)
{
    const int localX = x - to.x;
    const int localY = y - to.y;
    if (localX < 0 || localY < 0 || localX >= to.width || localY >= to.height)
        return false;
    point->x = from.x + localX * from.width / to.width;
    point->y = from.y + localY * from.height / to.height;
    return true;
}

bool Vitanum_MapScratchTouch(unsigned mode, int x, int y, VitanumTouchPoint *point)
{
    if (mode == VITANUM_SCRATCH_GAME) {
        return MapViewRect(VITANUM_SCRATCH_BOARD_DS, VITANUM_SCRATCH_BOARD_VITA, x, y, point)
            || MapViewRect(VITANUM_SCRATCH_FOOT_DS, VITANUM_SCRATCH_FOOT_VITA, x, y, point);
    }
    const VitanumViewport to = mode == VITANUM_SCRATCH_SELECT
        ? VITANUM_SCRATCH_PICK_VITA : VITANUM_SCRATCH_FULL_VITA;
    return mode && MapViewRect((VitanumViewport){0, 0, 256, 192}, to, x, y, point);
}

const VitanumViewport VITANUM_DRESS_WORKSPACE = {128, 84, 704, 374};
const VitanumDressRegion VITANUM_DRESS_BUTTONS[3] = {
    {{8, 145, 80, 35}, {64, 464, 156, 76}},
    {{96, 145, 84, 47}, {490, 461, 161, 80}},
    {{184, 145, 72, 47}, {746, 461, 132, 80}},
};

bool Vitanum_MapDressTouch(unsigned mode, int x, int y, VitanumTouchPoint *point)
{
    if (x < 0 || y < 0) return false;
    if (mode == VITANUM_DRESS_PREVIEW || mode == VITANUM_DRESS_INTRO)
        return Vitanum_MapCenterTouch(x, y, point);
    if (mode != VITANUM_DRESS_STUDIO && mode != VITANUM_DRESS_CONTEST) return false;

    if (MapViewRect((VitanumViewport){0, 0, 256, 144}, VITANUM_DRESS_WORKSPACE, x, y, point))
        return true;
    for (unsigned i = 0; i < 3; ++i) {
        const VitanumDressRegion *region = &VITANUM_DRESS_BUTTONS[i];
        if (MapViewRect(region->ds, region->vita, x, y, point)) return true;
    }
    // The wing upholstery is visual padding. Maintain one native touch until physical release.
    const int sourceX = x < 128 ? 6 : x >= 832 ? 250 : (x - 128) * 256 / 704;
    const int sourceY = y < 84 ? 0 : y >= 458 ? 191 : (y - 84) * 144 / 374;
    *point = (VitanumTouchPoint){ sourceX, sourceY };
    return true;
}

const VitanumCapsuleRegion VITANUM_CAPSULE_REGIONS[2] = {
    {{0, 1, 119, 141}, {48, 12, 357, 423}},
    {{119, 1, 137, 141}, {498, 12, 411, 423}},
};

const VitanumCapsuleRegion VITANUM_CAPSULE_BUTTONS[3] = {
    {{12, 155, 39, 32}, {179, 464, 78, 64}},
    {{66, 151, 76, 40}, {502, 456, 152, 80}},
    {{154, 151, 76, 40}, {697, 456, 152, 80}},
};

bool Vitanum_MapCapsuleTouch(unsigned mode, bool dragging, int x, int y, VitanumTouchPoint *point)
{
    if (mode == VITANUM_CAPSULE_PROMPT)
        return Vitanum_MapCenterTouch(x, y, point);
    if (mode != VITANUM_CAPSULE_EDITOR || x < 0 || y < 0)
        return false;

    for (unsigned i = 0; i < 2; ++i) {
        const VitanumCapsuleRegion *region = &VITANUM_CAPSULE_REGIONS[i];
        if (MapViewRect(region->ds, region->vita, x, y, point))
            return true;
    }
    if (!dragging) {
        for (unsigned i = 0; i < 3; ++i) {
            const VitanumCapsuleRegion *region = &VITANUM_CAPSULE_BUTTONS[i];
            if (MapViewRect(region->ds, region->vita, x, y, point))
                return true;
        }
    }
    // Keep physical contact through blank space without creating a new DS press.
    // A held seal over this point is outside the native capsule and cannot be placed.
    *point = (VitanumTouchPoint){0, 0};
    return true;
}

/* The native red buttons are quarter-circle controls at (0,184) and
 * (255,184). Preserve the DS positions when remapping the right-side art. */
bool Vitanum_RoutePCContact(VitanumPCContact *contact, int x, int y,
    bool compare, bool dial, VitanumTouchPoint *point)
{
    if (x < 0 || y < 0) {
        contact->held = false;
        contact->region = 0;
        return false;
    }

    unsigned region = 0;
    const int paneX = compare ? VITANUM_PC_COMPARE_X : VITANUM_PC_DIAL_X;
    const int paneY = compare ? VITANUM_PC_COMPARE_Y : VITANUM_PC_DIAL_Y;
    const int paneW = compare ? VITANUM_PC_COMPARE_W : VITANUM_PC_DIAL_W;
    const int paneH = compare ? VITANUM_PC_COMPARE_H : VITANUM_PC_DIAL_H;
    if (x >= VITANUM_PC_BUTTON_X && x < 960) {
        for (unsigned button = 0; button < 2; ++button) {
            const int top = button ? VITANUM_PC_LOWER_Y : VITANUM_PC_UPPER_Y;
            const int localY = y - top;
            if (localY < 0 || localY >= VITANUM_PC_BUTTON_H + VITANUM_PC_BUTTON_LABEL_H)
                continue;
            const int dx = 959 - x;
            const int dy = button ? VITANUM_PC_BUTTON_H - 1 - localY : localY;
            const int radius = VITANUM_PC_BUTTON_W;
            if (localY >= VITANUM_PC_BUTTON_H || dx * dx + dy * dy < radius * radius)
                region = button + 1;
        }
    } else if ((compare || dial) && x >= paneX && x < paneX + paneW
            && y >= paneY && y < paneY + paneH) {
        region = 3;
    }

    if (!contact->held) {
        contact->held = true;
        contact->region = region;
    } else if (region != contact->region) {
        contact->region = 0;
    }
    if (!contact->region)
        return false;
    if (region == 3) {
        point->x = (x - paneX) * 256 / paneW;
        point->y = (y - paneY) * 192 / paneH;
        return true;
    }
    /* Reaching the corner or its caption acts like the original tap.
     * A gesture on an open dial starts inside the live lower-screen pane. */
    point->x = region == 1 ? 4 : 251;
    point->y = 180;
    return true;
}

static bool MapMiningTouch(int x, int y, VitanumTouchPoint *point)
{
    const int local = x - VITANUM_MINING_WALL_X;
    if (local < 0 || local >= VITANUM_MINING_WALL_W + VITANUM_MINING_TOOLS_W
        || y < 0 || y >= VITANUM_MINING_HEIGHT) {
        return false;
    }

    if (local < VITANUM_MINING_WALL_W) {
        point->x = local * VITANUM_MINING_DS_WALL_W / VITANUM_MINING_WALL_W;
    } else {
        point->x = VITANUM_MINING_DS_WALL_W
            + (local - VITANUM_MINING_WALL_W) * (256 - VITANUM_MINING_DS_WALL_W)
                / VITANUM_MINING_TOOLS_W;
    }
    point->y = y * 192 / VITANUM_MINING_HEIGHT;
    return true;
}

bool Vitanum_RouteMiningContact(VitanumTouchContact *contact, int x, int y,
    VitanumTouchPoint *point)
{
    if (!contact || !point) return false;
    if (x < 0 || y < 0) {
        contact->held = contact->centerOwned = false;
        return false;
    }

    const bool mapped = MapMiningTouch(x, y, point);
    if (!contact->held) {
        contact->held = true;
        contact->miningAtStart = true;
        contact->centerOwned = mapped;
    }
    return contact->miningAtStart && contact->centerOwned && mapped;
}
