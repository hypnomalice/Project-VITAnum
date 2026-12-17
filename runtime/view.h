#ifndef VITANUM_VIEW_H
#define VITANUM_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { int x, y, width, height; } VitanumViewport;
typedef struct { uint16_t x, y; } VitanumTouchPoint;
typedef struct { bool held, centerOwned, lowerAtStart, rowanAtStart, miningAtStart; } VitanumTouchContact;

/* Shared by the renderer and menu/touch routing; there is no resize setter. */
extern const VitanumViewport VITANUM_CENTER_VIEW;

/* The playable 208-pixel DS wall occupies the center of the Vita display.
 * The remaining 48 DS pixels contain the live tools on its right. */
enum {
    VITANUM_MINING_HEIGHT = 544,
    VITANUM_MINING_WALL_X = 186,
    VITANUM_MINING_WALL_W = 588,
    VITANUM_MINING_TOOLS_W = 136,
    VITANUM_MINING_DS_WALL_W = 208,
    VITANUM_MINING_DS_TOOLS_W = 48,
    VITANUM_MINING_DS_TEXT_H = 48
};

/* Poffin result buttons retain their original 48x32 source rectangles. */
enum {
    VITANUM_POFFIN_YES_X = 380,
    VITANUM_POFFIN_NO_X = 580,
    VITANUM_POFFIN_BUTTON_Y = 224,
    VITANUM_POFFIN_BUTTON_W = 168,
    VITANUM_POFFIN_BUTTON_H = 112,
    VITANUM_POFFIN_BUTTON_DS_X = 192,
    VITANUM_POFFIN_YES_DS_Y = 64,
    VITANUM_POFFIN_NO_DS_Y = 104
};

enum {
    VITANUM_SCRATCH_SELECT = 1, VITANUM_SCRATCH_GAME = 2, VITANUM_SCRATCH_DIALOG = 3,
    VITANUM_SCRATCH_PICK_PROMPT = 1u << 6, VITANUM_SCRATCH_CARD_MOVING = 1u << 7
};
extern const VitanumViewport VITANUM_SCRATCH_BOARD_DS, VITANUM_SCRATCH_BOARD_VITA;
extern const VitanumViewport VITANUM_SCRATCH_FOOT_DS, VITANUM_SCRATCH_FOOT_VITA;
extern const VitanumViewport VITANUM_SCRATCH_FULL_VITA, VITANUM_SCRATCH_PICK_VITA;
bool Vitanum_MapScratchTouch(unsigned mode, int x, int y, VitanumTouchPoint *point);

enum {
    VITANUM_DRESS_STUDIO = 1, VITANUM_DRESS_CONTEST, VITANUM_DRESS_PREVIEW, VITANUM_DRESS_INTRO
};
extern const VitanumViewport VITANUM_DRESS_WORKSPACE;
typedef struct { VitanumViewport ds, vita; } VitanumDressRegion;
extern const VitanumDressRegion VITANUM_DRESS_BUTTONS[3];
bool Vitanum_MapDressTouch(unsigned mode, int x, int y, VitanumTouchPoint *point);

enum {
    VITANUM_CAPSULE_EDITOR = 1, VITANUM_CAPSULE_TEST, VITANUM_CAPSULE_PROMPT
};
typedef struct { VitanumViewport ds, vita; } VitanumCapsuleRegion;
extern const VitanumCapsuleRegion VITANUM_CAPSULE_REGIONS[2], VITANUM_CAPSULE_BUTTONS[3];
bool Vitanum_MapCapsuleTouch(unsigned mode, bool dragging, int x, int y, VitanumTouchPoint *point);

bool Vitanum_MapPoffinPrompt(int x, int y, VitanumTouchPoint *point);
void Vitanum_PoffinPromptBounds(unsigned button, uint8_t bounds[4]);
bool Vitanum_MapPoffinStick(int x, int y, VitanumTouchPoint *point);

/* Touch and presentation share their actual Vita display rectangles. */
enum {
    VITANUM_PC_BUTTON_X = 854,
    VITANUM_PC_BUTTON_W = 106,
    VITANUM_PC_UPPER_Y = 0,
    VITANUM_PC_LOWER_Y = 410,
    VITANUM_PC_BUTTON_H = 106,
    VITANUM_PC_BUTTON_LABEL_H = 27,
    VITANUM_PC_DIAL_X = 334,
    VITANUM_PC_DIAL_Y = 133,
    VITANUM_PC_DIAL_W = 480,
    VITANUM_PC_DIAL_H = 318,
    VITANUM_PC_COMPARE_X = 424,
    VITANUM_PC_COMPARE_Y = 112,
    VITANUM_PC_COMPARE_W = 420,
    VITANUM_PC_COMPARE_H = 315
};

typedef struct { bool held; unsigned region; } VitanumPCContact;
bool Vitanum_RoutePCContact(VitanumPCContact *contact, int x, int y,
    bool compare, bool dial, VitanumTouchPoint *point);

bool Vitanum_RouteMiningContact(VitanumTouchContact *contact, int x, int y,
    VitanumTouchPoint *point);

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
