#include <nitro.h>
#include "mods/runtime.h"

/* Upstream already selects its no-desktop-mods implementation on Vita.
 * Complete the missing query in that implementation: it has no loaded mod
 * descriptors, options, or actions. Original game behavior is unaffected. */
int Mods_IsOptionAction(uint32_t modIndex, uint32_t optionIndex)
{
    (void)modIndex;
    (void)optionIndex;
    return 0;
}
