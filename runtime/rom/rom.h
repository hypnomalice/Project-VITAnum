#ifndef VITANUM_ROM_H
#define VITANUM_ROM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    VITANUM_ROM_SUPPORTED,
    VITANUM_ROM_UNSUPPORTED,
    VITANUM_ROM_IO_ERROR,
} VitanumRomStatus;

typedef struct {
    uint64_t size;
    char sha256[65];
    char message[160];
} VitanumRomReport;

/* Uses a bounded streaming buffer, shared by the host tools and Vita runtime. */
VitanumRomStatus Vitanum_VerifyRom(const char *path, VitanumRomReport *report);

#ifdef __cplusplus
}
#endif

#endif
