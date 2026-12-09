#ifndef VITANUM_UI_PULSE_CACHE_H
#define VITANUM_UI_PULSE_CACHE_H
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#ifndef VITANUM_UI_ALLOC
#define VITANUM_UI_ALLOC malloc
#define VITANUM_UI_FREE free
#endif
typedef struct {
    unsigned valid;
    size_t keyBytes, frameBytes;
    unsigned char key[1024];
    void *frames[3];
} VitanumUiPulseCache;
static inline void VitanumUiPulse_Release(VitanumUiPulseCache *c) {
    for (int i=0;i<3;++i) { VITANUM_UI_FREE(c->frames[i]);c->frames[i]=NULL; }
    c->valid=0;c->keyBytes=0;c->frameBytes=0;
}
static inline int VitanumUiPulse_Get(VitanumUiPulseCache *c,const void *key,size_t keyBytes,
        unsigned phase,void *out,size_t bytes) {
    if (!keyBytes || keyBytes>sizeof(c->key) || phase>=3 || !bytes) return 0;
    if (c->frameBytes && c->frameBytes!=bytes) VitanumUiPulse_Release(c);
    if (c->keyBytes!=keyBytes || memcmp(c->key,key,keyBytes)) {
        memcpy(c->key,key,keyBytes);c->keyBytes=keyBytes;c->valid=0;
    }
    c->frameBytes=bytes;
    if (!(c->valid & (1u<<phase))) return 0;
    memcpy(out,c->frames[phase],bytes);return 1;
}
static inline void VitanumUiPulse_Store(VitanumUiPulseCache *c,const void *key,size_t keyBytes,
        unsigned phase,const void *frame,size_t bytes) {
    if (!keyBytes || keyBytes>sizeof(c->key) || phase>=3 || c->frameBytes!=bytes
        || c->keyBytes!=keyBytes || memcmp(c->key,key,keyBytes)) return;
    if (!c->frames[phase]) c->frames[phase]=VITANUM_UI_ALLOC(bytes);
    if (!c->frames[phase]) return; /* Original renderer remains the fallback. */
    memcpy(c->frames[phase],frame,bytes);c->valid|=1u<<phase;
}
#endif
