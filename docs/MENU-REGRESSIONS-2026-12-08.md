# Field menu regressions — candidate v82

## Physical Vita evidence

The v81 render-profile.csv pulled on 2026-12-08 contains six Party windows averaging 11.76 FPS and 55 Bag windows averaging 25.19 FPS. Party field painting averages 20.32 ms per painted frame; Bag field painting averages 7.64 ms. These are arithmetic averages of the recorded windows, not a controlled benchmark. Timings are wall clock and outside_ms includes pacing. Scene 0 mixes other menus and the field, so it cannot identify Summary or Pokédex independently. No Vita3K performance measurement is used.

## Changes

- The original 4-bit BG pixel-mask check allocated/freed a DS heap tile for every candidate pixel. Menu target discovery calls it repeatedly while scanning button rectangles. On Vita it now reads the exact packed nibble with the original tile addressing, flips and mask, with zero allocations. Other platforms and 8-bit behavior are unchanged. The owning engine patch is engine-vita-bg-hit-test.patch.
- Cache a successfully discovered touch target by BG owner and exact rectangle. Each reuse revalidates the actual live native pixel and original mask. Bag uses the same live validation for its existing per-pocket targets. Held-contact and legal action routing remain with the original controls.
- Avoid painting the covered legacy side controls when native fullscreen Party or Bag is active. Still discover required native touch targets, and rebuild the old artwork when falling back to its renderer.
- Match BagUI_ClearPocketNameBox's real 96-by-16 viewport. The previous 96-by-24 copy included eight pixels beneath it, over the POCKET trim. Preserve the original horizontal pocket-name marquee.
- Reuse unchanged 170-by-48 Party cards with exact keys containing native palette, map entries, referenced tile bytes, nickname and all visible window bytes/metadata. Also include the gender-window pixels that the original painter samples even when its legacy window is hidden. Six slots are bounded to about 288 KiB including keys and pixels. Allocation failure paints normally. Native swap buffers bypass the card cache for all original 16 ticks; live Pokémon/status/item/cursor sprites still render every frame.
- Integer-only sprite translation uses direct coordinates instead of inverse-matrix division per pixel. Affine, flipped, rotated and fractional cases retain the original general raster path.

No new Summary or Pokédex layouts are implemented. The user requested two native-asset layout alternatives before selecting those changes. Summary benefits from the common touch-target optimization.

## Verification

- Actual old and new BG mask functions agree in 16,384 cases covering tiles, pixels, flips and masks; the new branch makes no heap calls. AddressSanitizer and UndefinedBehaviorSanitizer pass.
- Actual card cache and painter produce identical pixels with changing tile/map/palette/name/window contents, invisible gender glyphs, empty slots, absent live maps, original 16-tick swaps, allocation failure and teardown. Warm reuse skips repainting. Sanitizers pass.
- Existing glyph cache pixel equality, live sprite SRT/rotation/translucency/clipping, native window clipping and padded GPU upload-row regression checks pass.
- Existing Party/Bag contact and legal input-routing checks pass. Native build verifies 1019 game sources, enum/char ABI and 18 ARM archives. Both existing field-menu hooks and the new BG patch reproduce exactly from pristine engine blobs. An initial patch check used the Git-less WSL mirror; the successful checks use the actual owning engine checkout.
- All 24 relevant source/patch files match the final native build cache. Code-only VPK contains eboot.bin and sce_sys/param.sfo, title VITANUM01. Largest PT_LOAD is 49,825,040 bytes, below 48 MiB. Matching symbols, source delta and candidate/install metadata are in local-data/reports/menu-regressions-20261208.

VPK SHA-256: d54154b76ce91801725101cf2bd9784ce18bf63b3c5d818f3df06a0fcc6d3ddb.

Executable SHA-256: cc965acc024db83711efef96c1de27c60ae765707bedf5f15e9f5ac0be96b21e.

## Rollback and hardware check

Verified v81 code-only rollback, executable, symbols, source ZIP and manifest remain at local-data/rollback-v81-before-performance-20261208. The original clean bg_window.c was added to the verified source archive before exporting v82. Rollback restores code only; never overwrite save.bin. Earlier v80 backup remains available too.

Correctness/build checks do not establish the FPS improvement on physical hardware. Test repeated pocket changes, Party navigation, HP/item updates, swaps, Summary navigation and returning to the field, then compare fresh physical scene 6/7 profile windows. Preserve original transition and fade pacing. Never auto-launch VITANUM01 or overwrite its save.

## Installation result

v82 installed on the physical Vita. Executable readback matches the candidate, before/after save hashes are equal, and only the staged update VPK was trashed. The game was not launched. v81 code-only rollback remains verified. Hardware FPS improvement is pending user playtesting.

## Layout comparison

Two Summary/Pokédex approaches are previews only: original panel arrangement with native controls, and rearranged native panels. Eight states cover Summary Info/Skills and Pokédex List/Entry. Artwork and glyphs are decoded from existing Platinum assets. Browser checks passed all eight states with no script errors or horizontal overflow at 320 px. No runtime layout choice was made for the user.
