#ifndef VITANUM_DEV_TOOLS_STATE_H
#define VITANUM_DEV_TOOLS_STATE_H
#include <stdint.h>
#include "private_mod_detect.h"
enum {
    DEV_RESET_DEX=1, DEV_FILL_DEX, DEV_ITEMS, DEV_HP, DEV_PP, DEV_CATCH, DEV_OHKO, DEV_MONEY, DEV_POKETCH, DEV_ROOM, DEV_TEST_RUN, DEV_CLOSE, DEV_ACTION_COUNT=DEV_CLOSE,
    DEV_TEST_PREVIOUS, DEV_TEST_NEXT, DEV_TEST_CONFIRM, DEV_TEST_FAIL, DEV_TEST_SKIP, DEV_TEST_RETRY,
    /* Expanded multi-tab QA actions (tabs 1..4) */
    DEV_WARP_APPLY,
    DEV_FLAG_BADGES, DEV_FLAG_FLY, DEV_FLAG_NATDEX, DEV_FLAG_CLEARED, DEV_FLAG_CONTEST, DEV_FLAG_CUTSCENES,
    DEV_TOGGLE_NOENC, DEV_TOGGLE_WTW, DEV_FLAG_RAW_TOGGLE, DEV_VAR_RAW_INC, DEV_VAR_RAW_DEC, DEV_VAR_RAW_ZERO,
    DEV_PARTY_HEAL, DEV_PARTY_TEST_TEAM, DEV_PARTY_LV100, DEV_PARTY_LV50, DEV_PARTY_EGG, DEV_PARTY_CONTEST,
    DEV_PARTY_EVOLVE, DEV_PARTY_CYNTHIA, DEV_PARTY_GIRATINA, DEV_PARTY_HOF,
    DEV_TOGGLE_CUSTOM_CONTENT,
};
enum { DEV_TAB_MAIN=0, DEV_TAB_WARP=1, DEV_TAB_FLAGS=2, DEV_TAB_PARTY=3, DEV_TAB_INFO=4, DEV_TAB_COUNT=5 };
#if VITANUM_HAS_PRIVATE_MOD
enum { DEV_WARP_COUNT=82, DEV_CUSTOM_WARP_COUNT=29, DEV_FLAGS_COUNT=10, DEV_PARTY_COUNT=10, DEV_INFO_COUNT=4 };
#else
enum { DEV_WARP_COUNT=53, DEV_CUSTOM_WARP_COUNT=0,  DEV_FLAGS_COUNT=10, DEV_PARTY_COUNT=10, DEV_INFO_COUNT=4 };
#endif
typedef struct {
    uint32_t previous, revision;
    unsigned cursor, active, releaseGate, hp, pp, catchRate, ohko, testPanel;
    unsigned tab, scroll, noEncounters, walkWalls;
    unsigned flagId, varOffset; /* flagId: 0..4095, varOffset: 0..288 (0x4000 + varOffset) */
    unsigned customContent, customWarnModal;
} VitanumDevState;

static inline unsigned VitanumDev_TabRows(unsigned tab, unsigned customEnabled) {
    switch (tab) {
    case DEV_TAB_MAIN:  return DEV_ACTION_COUNT;
    case DEV_TAB_WARP:  return customEnabled ? DEV_WARP_COUNT : (DEV_WARP_COUNT - DEV_CUSTOM_WARP_COUNT);
    case DEV_TAB_FLAGS: return DEV_FLAGS_COUNT;
    case DEV_TAB_PARTY: return DEV_PARTY_COUNT;
    case DEV_TAB_INFO:  return DEV_INFO_COUNT;
    default: return DEV_ACTION_COUNT;
    }
}

/* DS pad bits; independent of renderer, filesystem and game state.
 * Bits: A=1, B=2, Start=8, Right=16, Left=32, Up=64, Down=128, R=256(0x100), L=512(0x200), X=1024(0x400), Y=2048(0x800).
 * Dev Menu chord: R + Start (0x108) — avoids reVita (L + Start) and Poketch (L). */
static inline int VitanumDev_Step(VitanumDevState *s, uint32_t buttons, int context) {
    uint32_t pressed=buttons & ~s->previous;
    const int chord=(buttons&0x108u)==0x108u && (pressed&0x108u);
    s->previous=buttons;
    if (s->releaseGate) { if (!buttons) s->releaseGate=0; return 0; }
    if (!s->active) {
        if (context && chord) { s->active=1; ++s->revision; }
        return 0;
    }
    if (s->customWarnModal) {
        if (!context || chord || (pressed & 2u)) {
            s->customWarnModal = 0; ++s->revision; return 0;
        }
        if (pressed & 1u) {
            s->customWarnModal = 0; s->customContent = 1; ++s->revision;
            return DEV_TOGGLE_CUSTOM_CONTENT;
        }
        return 0;
    }
    if (s->testPanel && context && !chord && (pressed & 2u)) {
        s->testPanel=0; ++s->revision; return 0;
    }
    if (!context || (chord || (pressed & 2u))) {
        s->active=0; s->releaseGate=1; ++s->revision; return 0;
    }
    if (s->testPanel) {
        if (pressed & 64u) return DEV_TEST_PREVIOUS;
        if (pressed & 128u) return DEV_TEST_NEXT;
        if (pressed & 1u) return DEV_TEST_CONFIRM;
        if (pressed & 0x800u) return DEV_TEST_FAIL;
        if (pressed & 0x400u) return DEV_TEST_SKIP;
        if (pressed & 0x100u) return DEV_TEST_RETRY;
        return 0;
    }
    /* L / R switch tabs (unless chord was pressed) */
    if (!chord && (pressed & 0x200u)) {
        s->tab=(s->tab+DEV_TAB_COUNT-1)%DEV_TAB_COUNT; s->cursor=0; s->scroll=0; ++s->revision; return 0;
    }
    if (!chord && (pressed & 0x100u)) {
        s->tab=(s->tab+1)%DEV_TAB_COUNT; s->cursor=0; s->scroll=0; ++s->revision; return 0;
    }
    const unsigned rows=VitanumDev_TabRows(s->tab, s->customContent);
    if (pressed & 64u) { s->cursor=(s->cursor+rows-1)%rows; ++s->revision; }
    if (pressed & 128u) { s->cursor=(s->cursor+1)%rows; ++s->revision; }
    if (s->tab == DEV_TAB_WARP && (pressed & 16u)) { s->cursor=(s->cursor+8)%rows; ++s->revision; }
    if (s->tab == DEV_TAB_WARP && (pressed & 32u)) { s->cursor=(s->cursor+rows-8)%rows; ++s->revision; }
    /* Raw Flag / Var stepping on Tab 2 (rows 8 and 9) */
    if (s->tab == DEV_TAB_FLAGS && s->cursor == 8) {
        if (pressed & 16u) { s->flagId=(s->flagId+1)&4095u; ++s->revision; return 0; }
        if (pressed & 32u) { s->flagId=(s->flagId+4095u)&4095u; ++s->revision; return 0; }
        if (pressed & 0x400u) { s->flagId=(s->flagId+50u)&4095u; ++s->revision; return 0; }
        if (pressed & 0x800u) { s->flagId=(s->flagId+4096u-50u)&4095u; ++s->revision; return 0; }
    }
    if (s->tab == DEV_TAB_FLAGS && s->cursor == 9) {
        if (pressed & 16u) { s->varOffset=(s->varOffset+1)%288u; ++s->revision; return 0; }
        if (pressed & 32u) { s->varOffset=(s->varOffset+287u)%288u; ++s->revision; return 0; }
        if (pressed & 0x400u) { ++s->revision; return context==2 ? 0 : DEV_VAR_RAW_DEC; }
        if (pressed & 0x800u) { ++s->revision; return context==2 ? 0 : DEV_VAR_RAW_ZERO; }
    }
    if (!(pressed & 1u)) return 0;
    if (s->tab == DEV_TAB_MAIN) {
        int action=(int)s->cursor+1;
        if (action==DEV_CLOSE) { s->active=0; s->releaseGate=1; ++s->revision; return 0; }
        if (context==2 && (action==DEV_RESET_DEX || action==DEV_FILL_DEX || action==DEV_ITEMS || action==DEV_MONEY || action==DEV_POKETCH || action==DEV_ROOM)) return 0;
        if (action==DEV_HP) s->hp^=1;
        if (action==DEV_PP) s->pp^=1;
        if (action==DEV_CATCH) s->catchRate^=1;
        if (action==DEV_OHKO) s->ohko^=1;
        ++s->revision;
        return action;
    }
    if (s->tab == DEV_TAB_WARP) {
        if (context==2) return 0;
        ++s->revision;
        return DEV_WARP_APPLY;
    }
    if (s->tab == DEV_TAB_FLAGS) {
        if (context==2 && s->cursor != 6 && s->cursor != 7) return 0;
        if (s->cursor == 6) { s->noEncounters^=1; ++s->revision; return DEV_TOGGLE_NOENC; }
        if (s->cursor == 7) { s->walkWalls^=1; ++s->revision; return DEV_TOGGLE_WTW; }
        static const int map[10]={
            DEV_FLAG_BADGES, DEV_FLAG_FLY, DEV_FLAG_NATDEX, DEV_FLAG_CLEARED, DEV_FLAG_CONTEST, DEV_FLAG_CUTSCENES,
            DEV_TOGGLE_NOENC, DEV_TOGGLE_WTW, DEV_FLAG_RAW_TOGGLE, DEV_VAR_RAW_INC
        };
        ++s->revision;
        return map[s->cursor];
    }
    if (s->tab == DEV_TAB_PARTY) {
        if (context==2 && s->cursor != 0) return 0;
        static const int map[10]={
            DEV_PARTY_HEAL, DEV_PARTY_TEST_TEAM, DEV_PARTY_LV100, DEV_PARTY_LV50, DEV_PARTY_EGG,
            DEV_PARTY_CONTEST, DEV_PARTY_EVOLVE, DEV_PARTY_CYNTHIA, DEV_PARTY_GIRATINA, DEV_PARTY_HOF
        };
        ++s->revision;
        return map[s->cursor];
    }
    if (s->tab == DEV_TAB_INFO) {
        if (s->cursor == 0) { ++s->revision; return DEV_TEST_RUN; }
        if (s->cursor == 1) { if (context==2) return 0; ++s->revision; return DEV_ROOM; }
        if (s->cursor == 2) {
            if (!s->customContent) {
                s->customWarnModal = 1; ++s->revision; return 0;
            }
            s->customContent = 0; ++s->revision;
            return DEV_TOGGLE_CUSTOM_CONTENT;
        }
        s->active=0; s->releaseGate=1; ++s->revision; return 0;
    }
    return 0;
}
#endif
