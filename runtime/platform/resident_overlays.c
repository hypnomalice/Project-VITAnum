#include <nitro.h>
#include "game_overlay.h"
#include "vita_platform.h"
#include "game_opening/const_ov77_021D742C.h"
#include <stdio.h>

extern const ApplicationManagerTemplate gOpeningCutsceneAppTemplate;
extern const ApplicationManagerTemplate gVitanumDevMenuTemplate;

/* Development flag only. Both choices use the original application lifecycle. */
const ApplicationManagerTemplate *Vitanum_OpeningTemplate(void)
{
    FILE *dev = fopen("dev-menu.enabled", "rb");
    if (dev) {
        fclose(dev);
        return &gVitanumDevMenuTemplate;
    }
    FILE *flag = fopen("skip-opening.enabled", "rb");
    if (!flag) return &gOpeningCutsceneAppTemplate;
    fclose(flag);
    Vitanum_Log("opening movie skipped; entering original title screen");
    return &gTitleScreenAppTemplate;
}

/* libntr's SDK_PORT intentionally maps all named overlays to image ID zero.
 * Every original game object is linked into this executable; application
 * init/exit callbacks still run through the original ApplicationManager.
 * There is no DS machine-code image to copy, relocate, or clear on Vita.
 * Keep the resident image alive across nested users (WFC and HTTP, for
 * example), while rejecting IDs that this portable image does not represent.
 * The original Overlay_UnloadByID ignores an ID that is not active. Field
 * teardown relies on that idempotence. Named IDs also alias here, so a single
 * reference count cannot represent ownership of individual DS overlays.
 */
static BOOL sResidentActivationLogged;

int Overlay_GetLoadDestination(const FSOverlayID overlayID)
{
    if (overlayID != 0) Vitanum_Fatal("Unknown resident overlay image");
    return 0; // The native image resides in main memory, never DS ITCM/DTCM.
}

BOOL Overlay_LoadByID(const FSOverlayID overlayID, enum OverlayLoadType loadType)
{
    if (overlayID != 0) return FALSE;
    if (loadType != OVERLAY_LOAD_NORMAL && loadType != OVERLAY_LOAD_NOINIT && loadType != OVERLAY_LOAD_ASYNC) return FALSE;
    if (!sResidentActivationLogged) {
        Vitanum_Log("activated statically linked game overlay image");
        sResidentActivationLogged = TRUE;
    }
    return TRUE;
}

void Overlay_UnloadByID(const FSOverlayID overlayID)
{
    if (overlayID != 0) Vitanum_Fatal("Unknown resident overlay image");
    // Code/data remain resident. Original application exit callbacks own
    // teardown of their heaps, tasks, and resources; no DS RAM is overwritten.
}
