# DS edge pipeline investigation

The outline/AA pass is not integrated into native rendering yet. This work is
part of the whole-scene [scanline prototype](DS-SCANLINE-PROTOTYPE.md); it does
not establish retail motion fidelity or resolve the active full-game goal.

The subsequent [native metadata pass](DS-METADATA-PASS.md) implements and tests
the parallel opaque-ID/possible-edge/fog map needed by the outline stage. The
native edge-color/AA resolve remains unfinished.

The subsequent [native edge evaluator](DS-EDGE-EVALUATION.md) computes and
verifies logical outline colors/coverage. Native display resolve, geometric AA
and the underlying layer are still required; the new data are not displayed.

The subsequent [auxiliary opaque resolve](DS-OPAQUE-RESOLVE.md) now passes its
native integer fixtures and a 55-frame field-input check. It remains a separate
target; complete geometric coverage, fog/visibility integration and display
selection are unfinished.

## Corrected register storage

A native Outside capture exposed a concrete portable register-layout error.
The original `G3X_SetEdgeColorTable` copies 16 contiguous bytes. The portable
variables define each 32-bit register and its two 16-bit aliases as independent
globals. Retaining their declaration order does not make those aliases share
storage. The observed palette was four entries of 4228 followed by four zeros,
although `overlay005/area_data.c` requests eight identical dark-gray entries.

`tools/generate_register_banks.py` now generates the native register definitions
with 84 linker aliases into aligned lookup banks. It reads and checks the
original ARM9 hardware offsets. Edge colors occupy 16 bytes; fog and toon share
one contiguous 96-byte bank because the original initialization clears them
with a single transfer. Other portable variables retain their definitions/order.
This changes native storage, not the game's palette assets or loading code.

`tools/check_register_banks.py` compiles and executes the actual original SDK
table copy and initialization functions against the generated banks. It checks
all word/halfword values, writes through both views, and covers CPU and DMA
initialization branches. The ARM build checker additionally verifies the
address and size of every alias in the linked game.

Native executable:
`9543673a76e8a20cbb1232edd3739bdf6123759585a45a30af14e7419cc65d7a`.
The corrected Outside capture reads all eight entries as 4228, with display
control `0x3039`, clear color `0x3f000000`, and clear depth `0x7fff`.
Edge colors still are not consumed by the current native shader, so this
palette correction alone is not a visible outline or motion fix.

The same executable passed a separate native regression smoke check with the
row prototype disabled: Continue restored map 414/x6/z10, money 3500 and the
original level-6 Turtwig; an unsaved level-2 Bidoof fixture reached the ready
command menu. Display touch at (900,120) opened Fight, reporting Tackle 35/35
and Withdraw 40/40, with the two empty move slots disabled. Actual command and
move-card captures were inspected. This is a startup/menu regression check,
not a complete battle or story test. The first encounter request from the
empty-party Outside fixture was correctly ignored and is not a battle pass.

The copied 512-KiB save remained SHA-256
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
The manual profile executable remains
`9ed7f82a9585d5505a69367accf81db373948459a253e9cc4f75579b5164b6ea`.
All owned tests were stopped and the trace/scanline/depth-probe flags removed.

## Depth access

The VitaGL implementation exposes only one framebuffer color attachment.
`vglTexImageDepthBuffer` can alias a framebuffer depth surface as a texture.
The opt-in `depth-texture.enabled` probe samples that alias while rendering to
a different framebuffer. It owns a separate tiny texture allocation so alias
deletion does not own/free the source depth surface.

In Vita3K, expected depths 0.25, 0.5, 0.75 and 1.0 read as RGB 64, 128, 191 and
255 respectively, with alpha 255 and no GL errors. The existing preservation
probe also passed its discarded-depth canary, preserved-occlusion and explicit
clear cases. Afterward the original Continue path restored the populated save.
This proves bounded synthetic depth access, not full-frame precision, a native
edge pass, performance, or physical hardware compatibility.

## Reference rules and metadata

`g3_edge_rules.h` provides independently written reference stages for possible
edge pixels: cardinal neighbors with different opaque IDs and strictly greater
depth select the eight-entry RGB555 palette using ID/8. Rear-plane metadata
comes from the actual clear registers. Equal depth does not mark an edge.

The AA resolver explicitly requires the underlying pixel. A marked AA edge uses
coverage 16, with weights 17/32 and 15/32 in the final resolve. Transparent lower
pixels preserve top RGB while alpha resolves separately. These stages follow
the documented register behavior and the public renderer research in
[GBATEK](https://problemkaputt.de/gbatek.htm#ds3dtoonedgefogalphablendingantialiasing)
and the [melonDS renderer](https://github.com/melonDS-emu/melonDS/blob/master/src/GPU3D_Soft.cpp).
The reference tests cover 45,056 cases; they are contract tests, not independent
DS hardware image captures. No upstream GPL renderer implementation is vendored.

`VitanumDSSpan` now exposes unclipped side-edge intervals and original top/bottom
row markers. Screen clipping must not manufacture a horizontal polygon edge.
The metadata does not change the existing emitted color geometry.

Still required: complete DS visibility/depth behavior, true lower-layer retention,
AA geometric coverage, edge-before-fog ordering, translucent depth/ID handling,
unsupported polygon cases, performance checks, and shared-scene motion review.
An outline overlay after 2D composition would violate menu/dialogue priorities
and must not be used as a shortcut.

The subsequent [opaque geometry layer work](OPAQUE-GEOMETRY-LAYERS.md) adds
generation-owned color history and native front/lower targets. It is not
displayed: synthetic Z/W and varying-depth canaries pass, while the strict
captured-scene comparison remains unresolved. The
normal game image remains unchanged in its bounded native regression controls.

## Reproduction

```sh
python3 tools/check_register_banks.py
python3 tools/check_g3_edge_rules.py
python3 tools/check_ds_scanlines.py
python3 tools/check_g3_scanline_vertices.py
python3 tools/check_depth_texture.py <private-depth-texture.json>
python3 tools/check_depth_contract.py <private-depth-contract.json>
```

`qa_control.py g3-capture` now includes `g3-state.json` when available, containing
the actual frame's clear registers and eight edge colors. Native evidence stays
under ignored `local-data/reports/ds-edges-20261206/`. No physical Vita access,
manual profile installation, commit, push or ROM/asset distribution was used.
