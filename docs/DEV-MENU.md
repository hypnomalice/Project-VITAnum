# Local development launcher

Added 6 December 2026 for repeatable gameplay/rendering tests. This is an opt-in facility in the boot-test build, not a replacement for the planned first-run settings or a release-game menu.

Create `ux0:data/VITAnum/dev-menu.enabled` to show **Dev Menu** at boot. In the isolated PC profile this file is under `local-data/vita3k/pref/ux0/data/VITAnum/`. Remove the flag to restore the previous boot route; `skip-opening.enabled` still controls the existing movie-to-title shortcut.

The launcher offers:

- **Skip to gameplay** when no game save exists. This runs the original new-game clear/start-location/money/Bag setup, sets test names LUCAS and BARRY and the original male avatar, then runs the original trainer-ID/system/time/berry initialization and field application. It skips Rowan and naming, not the bedroom's normal events.
- **Continue saved game** in place of the shortcut when an existing save is detected. This uses the original save loader. The launcher does not automatically overwrite a save or substitute test names into it.
- **Outside**, the second item directly on the Dev Menu, starts a fresh RAM test at the original Twinleaf first-respawn location (map Twinleaf, x116/z886, facing down). It performs both original new-game initialization stages and skips Rowan/naming. It does not write a save.
- **New start** opens Bedroom / Outside / Back. These explicitly create a fresh RAM test even if a save already exists; normal Continue remains separate.
- **Start normally**, which opens the original title and normal Start/New Game/first-run-setup flow.

If the native save-check status reports a problem, the quick option says **Save needs review** and cannot activate; Start normally remains available. No save is automatically written by the shortcut. Normal in-game saving remains the game's responsibility.

Use arrows and A to select, or tap a choice. In the private Vita3K mapping, **X is A** and Enter is Start; either confirms the selected launcher choice. The game view stays at 720×540, x120/y2. The launcher uses the original font/frame resources and releases its graphics/heap before starting the selected application.

## Verification

- Cross-build passed with 1,019 original game sources and 18 ARM archives checked for the expected ABI.
- The package member list was verified as only `eboot.bin` and `sce_sys/param.sfo` before installation into the isolated profile.
- Native logs recorded the Dev Menu, fresh-test selection, existing first-run text-speed reapplication, and both original new-game initialization stages.
- Sophie's screenshot shows LUCAS/BARRY in the bedroom after the shortcut, confirming it bypasses Rowan/naming successfully. She subsequently confirmed the fixed-Z shader corrects Barry's clipping; see [the investigation](RENDERING-INVESTIGATION.md).
- Existing-save and normal-start branches have source/build checks, but have not yet been exercised in a new user playtest of this launcher. No physical Vita, push or network gameplay was used.

## Owning code

For an automated Outside movement replay, `qa.enabled` plus an armed
`movement-replay.txt` now sets both original random generators to `0x56495441`
at the new-save exit, after the game's final `InitRNG` call and before field
objects are created. The receipt is `movement-replay-seed.json`. This controls
random NPC facing/timers for renderer comparisons; the normal launcher,
Continue, desktop build and unarmed/manual new games keep their original RNG.
`tools/check_dev_replay.py` executes the actual exit hook with both platform
guards and verifies that the patch also applies exactly to pristine source.

The G3 display diagnostic now records `renderFrame`, `inputTick` and
`sourceTick` in `movement-*-g3-display.json`. `sourceTick` is the boundary before
the current PreRender input poll, so both full geometry tracing and the
independent display-only capture use the same labels. Older display-only
captures used the subsequent input tick; do not compare their filenames to
full geometry traces as though those clocks were identical.

For a local slow-motion visual inspection, `ux0:data/VITAnum/render-slowdown.txt`
can contain 1, 2, 4, 8 or 16. This multiplies the native frame-pacing interval;
8 gives 7.5 display refreshes and approximately 3.75 original game updates per
real second. It does not change movement-speed settings or geometry. The Dev
Menu remains at normal speed. The file is reread every half second, so 1 (or
removing the file) restores normal pacing without restarting. This is a
diagnostic mode; audio/system timers are not a hardware-accurate slow-motion
simulation.

`g3-hardware-matrices.enabled` is a separate startup-only developer experiment
for shared DS matrix arithmetic. It is currently disabled: arithmetic checks
pass, but Sophie's motion/stretching issue persists. It does not enable sprite
snapping. The rejected sprite-only alignment is no longer in native generation.

`runtime/platform/dev_menu.c` owns the launcher and one-shot skip decision. `runtime/platform/resident_overlays.c` checks the flag. The small `game_start.c` hook in `patches/engine-vita-first-run.patch` chooses the post-setup application before the original game-start heap is destroyed. With no shortcut selected, that hook returns the original Rowan template.
