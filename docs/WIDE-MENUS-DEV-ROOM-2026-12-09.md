# VITAnum v85: menu fixes and isolated developer room

The candidate contains code only for VITANUM01. The Pokétch casing and LCD-transparency proposal are preview-only and are not installed with this candidate.

## Summary and Pokédex

Removed the extra complete hidden Sub-engine raster. Native label windows are copied before release, including both lines, and the remaining footer actions center when a native action is unavailable. Summary Memo and Exit use coherent native panels without a second portrait or duplicated tab row. Dynamic card painting clips once and writes rows directly. Original application tasks and animation clocks still run.

## Pokétch

The slide lasts 160 ms and samples its transform after rendering. Only L is consumed: walking, running and normal controller history continue while the watch is open. Touch stays isolated from the world. The developer menu remains L+Start and modal. Temporary testing acquisition from L remains as previously requested.

Unchanged native watch pixels reuse their own framebuffer after an exact comparison of full Sub VRAM, OAM, palettes, 193 Sub register snapshots, brightness and display/debug controls. Native app tasks are not throttled. Main and watch share one prepared HBlank pass. Allocation failure falls back to ordinary rendering. The simulator helpers are applied through the existing verified SDK source-override mechanism and the renderer explicitly compiles that override.

## Developer room

An installer-owned one-shot flag requests the room on next Continue. A separate return-location file records the existing position; no code in the room loader writes save.bin. The reserved Vita-only map uses the native Sandgem Pokémon Center interior and its PC, with ordinary indoor classification and no new blackout destination. The scientist returns to the recorded location, with a real Sandgem PC fallback.

Poffin, Scratch Cards and Ball Capsule/Seal editing enter the original game applications and return through native field tasks/fades. Supplies are added through native RAM inventory APIs. A permanent original mining crack on the wall opens a standalone native mining context with private text and inventory routing, without requiring Underground multiplayer globals. The grass patch selects Rattata or Starly equally, at level 5. Dialga plays its field cry and enters the original level-70 legendary encounter, repeatably.

## Validation and limits

The ARM build passes inspection of 1,019 game sources, the original enum/char ABI, 18 archives and the real-Vita PT_LOAD budget. Host ASan/UBSan checks cover footer pixels, labels and contact identity; watch easing/input/cache invalidation; dev-room entry/return, actor routing and grass; and repeat mining-context setup/cleanup and inventory bridging. Changed engine patches reproduce exactly. All 59 candidate source/patch files match the build mirror; the compiled G2 override also matches its verified effective bytes.

These checks do not establish physical FPS, visual quality or full minigame gameplay. No Vita3K result is used as hardware evidence. On-device test: repeated Summary/Pokédex browsing, walking and changing apps with Pokétch open, every room activity and return, plus Dialga encounter/exit.

The broad bundled-libntr hash check still rejects six preserved local source versions. The pre-v85 G2 source and bundled patch were restored byte-for-byte; the other five sources were not edited in this pass. All six and their local diff are now included in the verified v84 rollback. Details are recorded in preserved-dependency-check.json. Do not run a dependency reset over these local changes.

## Rollback and installation

Rollback: local-data/rollback-v84-before-performance-20261208 (v84 VPK, executable, symbols, verified source archive and root/engine/libntr diffs). Remove only the v85-added paths listed by its manifest when restoring sources. No save restore is required.

The installer refuses to replace a running VITANUM01, never launches it, verifies executable readback and equal save hashes, and trashes only its own staged VPK. The dev-room flag is uploaded and verified after successful code installation. See local-data/reports/wide-menu-fixes-20261209/install-v85.json for the actual device outcome; packaging alone does not imply installation.
