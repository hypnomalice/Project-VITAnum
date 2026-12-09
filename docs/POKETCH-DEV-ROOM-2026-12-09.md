# VITAnum v86: actual watch casing and expanded developer room

## Installed feature scope

This code-only VITANUM01 candidate includes the actual rounded pixel Pokétch casing. Its outer rim, white frame and LCD bezel share rounded curves on the native DS pixel grid. Live original button pixels are copied last, above the right rim, with the old neutral frame background removed. Native button animations and original application tasks continue. The strap is black and grey. The small left rim button switches only LCD transparency, preserving dark foreground readability and keeping the casing/buttons opaque. LCD and raised-button touch coordinates map to their original DS positions; drags starting on casing cannot activate an app.

## Rendering change

The previous open-watch path called DrawEngine(TRUE), rotating/uploading the same BG texture rings that the overworld had just used and running an additional full G2 shader compositor. The replacement renders native mode-0 Pokétch BG scanlines and OBJ with the original raster routines, resolves priorities/window masks/alpha/brightness on the CPU, and uploads one combined watch image to its own triple texture ring. It never calls GL or uploads world BG textures inside the CPU entry. Unchanged native inputs reuse the existing image. Application timers/animations are not throttled. Native Pokétch graphics initialization uses mode 0; unsupported raster modes are rejected rather than interpreted incorrectly.

The existing exact Sub-state/VRAM cache and single prepared HBlank pass remain. The watch has its own timing/max/cache counters and profile scene 10 in render-profile.csv. The v85 log pulled during this task did not identify open-watch intervals separately; it is not a measured before/after FPS comparison. Actual hardware performance remains to be confirmed after the user opens the installed watch.

## Developer room

The reserved Vita-only map now uses the original Battle Tower lobby, including its native PC. Its walkable floor grows from 115 to 290 tiles (2.52x), retaining real models, props, textures and collisions. The six activity/return actors are spread across the floor. The 4x4 grass patch remains 50% Rattata / 50% Starly, level 5. Original Poffin, Scratch Cards, Seals, standalone mining and repeatable level-70 legendary Dialga tasks are preserved.

L+Start opens the developer menu. “Teleport to dev room” is field-only. It closes the developer overlay, waits for the field to be active and idle, records the current return location, then uses the original full map-change task and fade. The room scientist returns there. Existing next-load entry flags are untouched; this installer does not re-arm one. No direct write to save.bin occurs.

## Checks and limits

- Native ARM build: 1,019 game sources, original enum/char ABI, 18 archives and real-Vita PT_LOAD budget verified.
- 4,915,200 CPU-compositor pixels compared with an independent layer/effect reference; maximum tolerance 2 RGB levels for quantization. Tests cover OBJ/bitmap alpha, window masks, equal priorities, all blend/brightness modes, forced blank, mode guards and output bounds, with ASan/UBSan.
- Actual runtime casing pixel functions checked for native LCD preservation, monochrome straps, live raised-button updates, LCD-only opacity and memory bounds.
- New native touch map, single-tap transparency, casing-drag rejection, 160ms easing, continued walking/run toggles and field-only developer action checked with ASan/UBSan.
- Native room functions checked for safe queued teleport and return, one-shot Continue compatibility, original activity routing, encounter slots and allocation cleanup. The real map terrain was flood-filled: all six actor interactions, every grass tile and the original PC approach are reachable.
- Exact raster-cache invalidation and existing walking/run controller routing passed. Changed engine/SDK patches reproduce; all 60 candidate source/patch files match the build mirror and the compiled SDK override matches its verified effective bytes.

These are build, source, geometry and host behavior checks. They are not proof of physical FPS, full minigame gameplay, or Vita visual output. No Vita3K result is used as hardware evidence.

## Rollback / installation

Verified rollback: local-data/rollback-v85-before-watch-20261209, including v85 VPK, executable/symbols and 176 source files plus root/engine/libntr diffs. The added casing path is recorded for removal when reverting source. The save is excluded and no save restore is required.

The installer verifies code-only package contents and VITANUM01, refuses a running game, verifies executable readback and equal save hashes, trashes only its staged VPK, and never launches VITANUM01. See local-data/reports/poketch-room-20261209/install-v86.json for the actual installation state.
