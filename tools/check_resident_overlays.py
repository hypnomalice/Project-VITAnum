#!/usr/bin/env python3
"""Check the native loader against the original idempotent unload contract."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory(prefix="vitanum-overlay-check-") as directory:
        tmp = Path(directory)
        (tmp / "game_opening").mkdir()
        (tmp / "nitro.h").write_text("""#pragma once
typedef unsigned u32;
typedef unsigned FSOverlayID;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
typedef struct { int id; } ApplicationManagerTemplate;
""")
        (tmp / "game_overlay.h").write_text("""#include <nitro.h>
enum OverlayLoadType { OVERLAY_LOAD_NORMAL, OVERLAY_LOAD_NOINIT, OVERLAY_LOAD_ASYNC };
BOOL Overlay_LoadByID(FSOverlayID, enum OverlayLoadType);
void Overlay_UnloadByID(FSOverlayID);
int Overlay_GetLoadDestination(FSOverlayID);
""")
        (tmp / "game_opening/const_ov77_021D742C.h").write_text(
            "extern const ApplicationManagerTemplate gTitleScreenAppTemplate;\n")
        harness = tmp / "check.c"
        harness.write_text("""#include <assert.h>
#include "game_overlay.h"
const ApplicationManagerTemplate gTitleScreenAppTemplate = {1};
const ApplicationManagerTemplate gOpeningCutsceneAppTemplate = {2};
const ApplicationManagerTemplate gVitanumDevMenuTemplate = {3};
static unsigned fatals;
void Vitanum_Fatal(const char *message) { (void)message; ++fatals; }
void Vitanum_Log(const char *message) { (void)message; }
int main(void) {
    /* Original field cleanup may unload an inactive overlay. */
    Overlay_UnloadByID(0);
    for (unsigned i = 0; i < 100; ++i) {
        assert(Overlay_LoadByID(0, OVERLAY_LOAD_NORMAL));
        assert(Overlay_LoadByID(0, OVERLAY_LOAD_ASYNC));
        Overlay_UnloadByID(0);
        Overlay_UnloadByID(0);
        Overlay_UnloadByID(0);
        assert(Overlay_LoadByID(0, OVERLAY_LOAD_NOINIT));
        Overlay_UnloadByID(0);
    }
    assert(fatals == 0);
    assert(!Overlay_LoadByID(1, OVERLAY_LOAD_NORMAL));
    assert(!Overlay_LoadByID(0, (enum OverlayLoadType)99));
    assert(Overlay_GetLoadDestination(0) == 0);
    Overlay_UnloadByID(1);
    assert(fatals == 1);
    return 0;
}
""")
        executable = tmp / "check"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
            "-I", str(tmp), "-I", str(ROOT / "runtime/platform"),
            str(ROOT / "runtime/platform/resident_overlays.c"), str(harness), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], cwd=tmp, check=True)
    print("Resident loader: inactive/repeated unloads, nested use, all load modes and invalid IDs checked.")


if __name__ == "__main__":
    main()
