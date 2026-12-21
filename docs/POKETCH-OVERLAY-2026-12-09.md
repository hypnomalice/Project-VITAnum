# Pokétch overlay and developer controls — v83

## Behavior

- L toggles the original live Platinum Pokétch over the overworld. The complete original 256×192 screen, including both right-side buttons, is presented at an integer 2× scale in a 512×384 overlay at x432, y144 on the 960×544 display. The world remains visible around it and continues its normal tasks. No alternate watch artwork or fabricated app screens are introduced.
- It enters from below the display and exits downward using a 240 ms smoothstep ease-in/ease-out. Reversing direction preserves position. Clipped geometry and UVs retain the same pixel scale throughout the slide without negative Vita viewport coordinates.
- L + Start opens/closes the developer menu; B also closes it. L alone no longer opens the dev menu. Chords must occur in an actual controller sample, rather than being manufactured by combining separate old/new button states. The developer menu takes priority over the watch.
- The dev menu now has nine actions, including “Unlock all Poketch apps”. This registers all 25 original apps through Poketch_RegisterApp. Repeating it is safe. Current app, device ownership, screen color, steps, alarm, dot art, map markers and history are preserved. This unlocks apps, rather than granting the device before its original acquisition.
- Pokétch touches map exactly to original DS coordinates, including both 32×64 native page-button regions. Contact must begin inside the fully open overlay. Outside drags, opening/closing contacts and held controls cannot carry through to gameplay. World movement/interaction input is captured while the overlay is open; original app clocks and native UI animations continue.
- The overlay is available when the native Pokétch system is running in an idle field context. Battle, Bag, Summary, Pokédex, shops, naming, startup, field tasks and teardown dismiss or block it. Original app changes remain native and do not dismiss the overlay.

## Rendering and performance

The watch uses the original Sub-engine raster/compositor in three separate 256×192 framebuffer targets. World framebuffer/cache storage is not repurposed. Sub rendering occurs only while the watch is visible. Targets and the existing fast-blit shader are prepared during startup; framebuffer/viewport state is restored. No GPU readback or per-frame allocation is added. Physical performance while open remains to be measured.

## Verification

Sanitizer checks cover L + Start in both press orders, all nine actions, battle restrictions, wrap navigation, easing endpoints/midpoint/monotonicity, continuous reversals, 32-bit timer wrap, exact full-screen and both page-button coordinate maps, outside-drag suppression, context teardown, close/release isolation and clipped 2× geometry. The actual native Pokétch save-record declaration and Poketch_RegisterApp function are compiled for checks of all 25 apps, idempotency and preservation of unrelated data. Updated existing developer checks and existing Party/Bag contact regressions pass.

The native build verifies 1019 game sources, original enum/char ABI and 18 ARM archives. All 30 relevant source/patch files match the native build cache. Largest PT_LOAD is 49,825,104 bytes, below 48 MiB. The VPK contains only eboot.bin and sce_sys/param.sfo, title VITANUM01. Matching symbols, source delta, test results and candidate/install metadata are under local-data/reports/poketch-overlay-20261209.

Executable SHA-256: 67f3b76aa1c563c96fde01aec208d4b3bd5c0878cd2d41954b6c8962fa29c8ff.

VPK SHA-256: 660bbb7ed0986b5b5f30be4b9fd00e2b44f31931c34e8e1523280155c7a52b59.

Verified v82 code-only rollback, executable, symbols and 109 source files remain under local-data/rollback-v82-before-performance-20261208. Roll back code only; never overwrite save.bin.

## Pending physical checks and separate work

No Vita3K result is used to claim hardware correctness. Test opening/closing and reversing the watch, both right buttons, drawing/dragging apps, returning to walking, opening the dev menu while the watch is up, and map/menu transitions. Confirm graphics, orientation and performance on physical Vita.

The user's selected bottom-control Summary and Pokédex browsing layouts remain separate pending work. The approved Pokédex entry design is retained. None of those new layouts is implemented by v83.

## Installation result

v83 was installed on the idle physical Vita. Executable readback matches the candidate, before/after save hashes match, and only the staged update VPK was trashed. The game was not launched. Visual correctness and performance remain pending physical playtesting.

## v84 follow-up

v84 fixes device acquisition/startup and ships the approved bottom-control Summary and Pokédex browsing layouts. See [APPROVED-MENUS-2026-12-09.md](APPROVED-MENUS-2026-12-09.md). v83 behavior and installation above are the historical baseline.
