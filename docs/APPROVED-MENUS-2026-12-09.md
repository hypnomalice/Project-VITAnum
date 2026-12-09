# Pokétch acquisition and approved bottom menus — v84

## Changes

L in the idle overworld now grants the Pokétch if it is locked, requests the original native acquisition task, and opens the overlay when the original device is running. The grant waits until the developer menu is closed and the field is idle. The developer command registers all 25 apps and also grants the device. The later original story award skips restarting an already acquired device. Existing 240 ms eased slide, both original right buttons, native app graphics and L + Start developer shortcut remain.

Summary and Pokédex browsing now use the selected bottom control placement. Their 408×232 presentation canvas maps to 960×544 and reserves all 192 original body rows above the 40-row controls. This retains the original glyph and sprite pixels while avoiding clipped longer pages. Summary Info and Skills recompose the actual native windows in extended Platinum panels. Other Summary pages retain their coherent original body above the bottom tab strip, including move and ribbon content. Original page masks, eggs, state transitions and animations remain controlled by the original application.

Pokédex browsing extends the original name plates and uses live original card poses, priorities, palette entries, ball sprites and copied original number/name glyphs. Text is refreshed on initial list population and both entering-row recycling paths before the temporary native windows are freed. The bottom controls map Switch, Check and Search back to the original touch targets. Original native input owns the actions. The existing accepted Pokédex registration/entry renderer is retained.

The presentation adds no independent sprite animation clock, GPU readback or per-frame file access. Separate triple-buffered Main/Sub captures retain original animated content. New target storage is prepared at startup. Menu touch contacts cannot retarget by dragging or cross owner changes while held. This is not a physical performance result.

## Verification

- Actual native Pokétch grant task and wrapper pass host checks for idle-field scheduling, one-time initialization, ownership ordering, later story-award idempotency and pending-open/close behavior under AddressSanitizer/UndefinedBehaviorSanitizer.
- Actual menu contact and rectangle functions pass sanitizer checks covering fresh/held contacts, disabled tabs, native 5/8 Summary tab counts, Pokédex action order, 192-row page retention, physical bounds and source UVs.
- Existing watch easing/touch, native all-app registration, developer, menu and Bag control checks pass.
- All changed native hooks reproduce exactly from pristine engine blobs through their owning patches. All three Pokédex name refresh paths are present.
- Native build checks verify 1019 game sources, original enum/char ABI and 18 ARM archives. All 43 relevant source/patch files match the built mirror. Largest PT_LOAD is 49,860,368 bytes, below the 48 MiB loader budget.

Package contains only eboot.bin and sce_sys/param.sfo, title VITANUM01. Candidate, tests, source delta, symbols and install receipt: local-data/reports/approved-menus-20261209.

## Installation and rollback

v84 installed on the idle physical Vita. Executable readback matches the candidate; before/after save hashes match. Only the staged update VPK was trashed. VITANUM01 was not launched. No Vita3K result is used as hardware evidence.

Verified v83 code-only VPK, executable, symbols and 118 baseline source files remain under local-data/rollback-v83-before-performance-20261208. Newly touched previously clean native files were added to the verified source archive. Its manifest also records source paths absent in v83. Roll back code only; never overwrite save.bin.

## Physical checks still required

From the current pre-Pokétch save, press L in the idle overworld; verify original startup, eased opening and both app buttons. Check returning to walking and normal field/menu transitions. Check Summary Info/Skills and longer move/ribbon pages, an egg if available, Pokémon switching, all legal bottom tabs and return to Party. In Pokédex browsing scroll through recycled list rows, check numbers/names against the selected species, then Check, Switch, Search and return. Confirm fades, native animation, readability, alignment and frame pacing on the physical Vita.
