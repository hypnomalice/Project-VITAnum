# Field Party and Bag animations — candidate v79

This implements the approved Platinum field layouts as a native 340x192 widescreen canvas, presented at 960x544. It uses the original assets, pixel glyphs, callbacks and animation state rather than a second simulation. Battle presentation and the approved post-catch Pokedex extension are preserved.

## Party swapping

Read the original sixteen-step orderSwitch progress and live panel buffers. Widen each 128-pixel card to 170 pixels through its middle backing. The icon, Pokeball, held-item, seal and status sprites follow exactly the same rounded displacement. Original animation poses, selected bounce and status shake come from the existing Sprite objects. Never advance the animation clocks in the renderer. Level and status use separate positions.

## Item use

Keep the original callbacks and native HP/window pixels so healing counts, bars, confirmations, held-item changes and move-selection messages follow the actual engine. Original live sprites supply cell changes, translations, scale, rotation, palettes and supported translucency. The Bag retains one item column and right-anchored quantities; descriptions reflow inside the original purple footer. Existing input legality and PAD navigation are preserved. Front touch maps to the original state machine.

## Fades and transitions

Apply original master-brightness/full-target brightness fade registers to the entire widescreen canvas, including borders and popups. No extra fade clock or delay. Original applications still own entry, exit and menu-return logic. Triple-buffer texture uploads and cached original backgrounds avoid adding file reads to animation frames.

## Validation

Native build and ABI checks passed for 1019 game sources and 18 ARM archives. Field-menu patches reproduce exactly from pristine engine blobs. Existing menu and Bag control checks pass under WSL. ASan/UBSan tests cover actual live-cell SRT raster functions, palette mapping, clipping, translucency, rotation, immutable animation state, native windows and all sixteen swap positions. Source hashes match the final build cache; VPK contains only eboot.bin and sce_sys/param.sfo, with title VITANUM01. Largest PT_LOAD is 49,819,152 bytes, within the 48 MiB limit. Candidate metadata and debug symbols are in local-data/reports/field-animation-20261208.

Vita3K mechanics testing is inconclusive: both v78 and v79 hit the same host access violation at 0x43F41830A before the menus were exercised. This is not hardware gameplay or performance validation. The independent QA save and executable were restored; no physical save was written.

## Hardware checks still required

Check a Party swap across columns and within a column; a damaged Pokemon healed with an item; status cure and PP-item move selection; give/take/replace held item; Bag pocket changes and long descriptions; entry/exit fades; and Party-to-Summary-to-Party returns. Confirm touch and PAD together, status plus level, menu text clipping, selection layering and frame pacing on the physical Vita.

Special 3D form-change sequences retain the original renderer while their pipeline is active. OBJ-window sprites are not rasterized by the new canvas; unusual effect sequences need hardware verification. The Summary screen retains its existing presentation. These checks have not established complete visual parity for every special item or form.

Installation must not auto-launch VITANUM01 or close a running user session. Verify executable readback and unchanged save hash, and trash only the installer staging VPK. Keep candidate-v78-vita.vpk as rollback.

## Installation result

v79 was installed on the physical Vita. Installed executable readback matches the candidate SHA-256; the save hash is unchanged. The staging VPK was trashed and VITANUM01 was not launched. Hardware gameplay and final visual confirmation remain pending. See local-data/reports/field-animation-20261208/install-v79.json.

## Screenshot correction — v80

The physical Vita screenshots at 22:14:55 (Party) and 22:15:01 (Bag) show severe diagonal corruption. Inspection of VitaGL source confirmed its linear RGBA allocation rounds row width to eight pixels. The new direct-upload loop incorrectly used the logical 340-pixel width as destination pitch; the actual GPU row occupies 344 pixels. v80 changes only the destination row spacing, preserving the 340-pixel image, existing vertical flip, layout and original animation state.

A regression check extracted the actual upload loop. All 65,280 pixels round-trip through 344-pixel GPU rows; padding and memory guards stay unchanged under ASan/UBSan. The old 340-pixel loop fails the same check. Native build, source hashes, ABI and package checks pass. Final visual confirmation on hardware is still required; no gameplay was auto-launched. See local-data/reports/field-texture-pitch-20261208 and outputs/vitanum-latest-vita-shots for the downloaded screenshot evidence.
