#ifndef VITANUM_DEV_TOOLS_STATE_H
#define VITANUM_DEV_TOOLS_STATE_H
#include <stdint.h>
enum { DEV_RESET_DEX=1, DEV_FILL_DEX, DEV_ITEMS, DEV_HP, DEV_PP, DEV_CATCH, DEV_MONEY, DEV_POKETCH, DEV_ROOM, DEV_CLOSE, DEV_ACTION_COUNT=DEV_CLOSE };
typedef struct {
    uint32_t previous, revision;
    unsigned cursor, active, releaseGate, hp, pp, catchRate;
} VitanumDevState;
/* DS pad bits; independent of renderer, filesystem and game state. */
static inline int VitanumDev_Step(VitanumDevState *s, uint32_t buttons, int context) {
    uint32_t pressed=buttons & ~s->previous;
    const int chord=(buttons&0x208u)==0x208u && (pressed&0x208u);
    s->previous=buttons;
    if (s->releaseGate) { if (!buttons) s->releaseGate=0; return 0; }
    if (!s->active) {
        if (context && chord) { s->active=1; ++s->revision; }
        return 0;
    }
    if (!context || (chord || (pressed & 2u))) {
        s->active=0; s->releaseGate=1; ++s->revision; return 0;
    }
    if (pressed & 64u) { s->cursor=(s->cursor+DEV_ACTION_COUNT-1)%DEV_ACTION_COUNT; ++s->revision; }
    if (pressed & 128u) { s->cursor=(s->cursor+1)%DEV_ACTION_COUNT; ++s->revision; }
    if (!(pressed & 1u)) return 0;
    int action=(int)s->cursor+1;
    if (action==DEV_CLOSE) { s->active=0; s->releaseGate=1; ++s->revision; return 0; }
    if (context==2 && (action==DEV_RESET_DEX || action==DEV_FILL_DEX || action==DEV_ITEMS || action==DEV_MONEY || action==DEV_POKETCH || action==DEV_ROOM)) return 0;
    if (action==DEV_HP) s->hp^=1;
    if (action==DEV_PP) s->pp^=1;
    if (action==DEV_CATCH) s->catchRate^=1;
    ++s->revision;
    return action;
}
#endif
