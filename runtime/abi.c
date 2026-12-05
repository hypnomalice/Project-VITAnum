#include <nitro/types.h>
#include <limits.h>
#include <stddef.h>
#include <nitro/snd/common/bank.h>

enum VitanumAbiEnum { VITANUM_ABI_ZERO, VITANUM_ABI_ONE };

_Static_assert(sizeof(void *) == 4, "VITAnum requires the Vita's 32-bit ABI");
_Static_assert(sizeof(u8) == 1, "u8 must be 8 bits");
_Static_assert(sizeof(u16) == 2, "u16 must be 16 bits");
_Static_assert(sizeof(u32) == 4, "u32 must be 32 bits");
_Static_assert(sizeof(s32) == 4, "s32 must be 32 bits");
_Static_assert(sizeof(u64) == 8, "u64 must be 64 bits");
_Static_assert(sizeof(enum VitanumAbiEnum) == 4, "Original game enums must remain 32 bits");
_Static_assert(CHAR_MIN < 0, "The original game requires signed char");
_Static_assert(offsetof(SNDWaveArc, waveCount) == 56, "SWAR wave count must match the cartridge layout");
_Static_assert(offsetof(SNDWaveArc, waveOffset) == 60, "SWAR wave table must match the cartridge layout");
_Static_assert(offsetof(SNDBankData, instCount) == 56, "SBNK instrument count must match the cartridge layout");
