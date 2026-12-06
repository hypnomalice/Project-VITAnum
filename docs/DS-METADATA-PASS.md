# Native polygon metadata pass

The opt-in scanline renderer now has an auxiliary opaque polygon-ID, possible
edge and fog-flag map. This supplies data for the unfinished outline/AA work.
It is not composited into the game and is not enabled by default. Sprite motion
and retail fidelity remain unapproved, and full-game compatibility is open.

The subsequent [native edge evaluator](DS-EDGE-EVALUATION.md) now produces the
logical outline colors/coverage from this map and native depth. Its output is
still offscreen; final AA/fog/lower-layer resolve is unfinished.

## Implementation

`g3_metadata_stream.h` retains the original 40-byte SDK vertex ABI. A parallel
stream keeps XYZW, UV and alpha bit-identical to color vertices; RGB carries
the original six-bit polygon ID, horizontal-row edge flag and side-edge bounds.
The row helper emits both streams. Unsupported polygons keep their ID/fog data
without claiming precise edge coverage.

The generated vertex appender adds metadata after its capacity flush, so a
flush cannot move a new vertex's metadata into the preceding batch. Deferred
copies validate the same arena offsets as the original translucent queue.
Queued auxiliary draws own their vertex copies and borrow decoded textures
only until `RenderG3Metadata` runs, before `TrimTextureCache`.

The auxiliary framebuffer has its own color/depth storage. The generated G3
shader has an explicit metadata mode using the original texture sampling and
Z/W paths. Fully opaque fragments write ID/edge/fog; partial-alpha fragments
can update depth without replacing the underlying opaque metadata when the
polygon requests translucent depth writes. Decal keeps polygon alpha. Native
field captures exercise the opaque/alpha-discard path; explicit partial-depth
ownership and decal variants currently have procedural software-GPU evidence.

The source clear event resets auxiliary history using the original clear ID
and depth. Empty 60-Hz refreshes preserve the previous map. Metadata collection
does not flush batches solely because polygon IDs differ. Relevant framebuffer,
viewport, depth, blend/cull, color-mask and clear state are restored. Current
game color and the original 2D compositor remain unchanged.

## Validation

- Generated row/arena checks validate exact parallel XYZW/UV/alpha, ID/fog/row
  codes, side bounds, both windings, and lossless capacity/deferred transport.
- 32,768 procedural GPU pixel cases cover every ID, side/row edges, fog flags,
  decal alpha and preservation of opaque IDs during partial depth writes.
  The disabled branch also matches the preceding shader's normal output.
- Two uninterrupted native walks captured 55 geometry frames and 27,263 original
  polygons each. All original polygon records, submitted color vertices, draw
  states and decoded texture payloads agree. G3 color and all 55 composed
  screens are byte-identical with metadata enabled/disabled.
- Native transport checks cover 2,681,220 parallel vertices: zero alignment or
  source ID/edge-placement mismatches, including deferred reordering.
- A separate display-only pair captures all 109 refreshes in the movement
  interval without any G3 color/metadata readback before composition. All 109
  composed screens are byte-identical and both field end states match.
- With metadata disabled, the current native shader matches the preceding
  `7ef26ae3...` row/sampler candidate's submitted vertices and exact colors
  across the same 55 geometry frames.
- The final corrected snapshot reports 31 draws/52,632 vertices and no GL
  errors. Software replay of its actual native inputs has zero ID/fog/alpha
  differences and two possible-edge flag differences. All cardinal neighbors
  at those two pixels have the same ID, so the outline ID test would suppress
  either result there. Their precise cause remains unverified; this is not
  hardware image parity or complete AA evidence.

The composed-screen comparison executable is
`4ef6a6eed5794ad34e00a5f802639f603d126e9b8bf46f04f2a29036cf26151f`.
The subsequent snapshot-readback correction executable is
`3138ea7c6d2690e21a1f99c4d2e1418cad68d3dde861cb6be12539b9ccb3278b`.
Its actual linked build and corrected snapshot also pass ABI/register/transport
checks. The shader and auxiliary rendering algorithm did not change in that
last correction.

## Capture timing correction

Initial cross-FBO CPU color readbacks were one geometry frame old: all 54 later
nonempty readbacks matched the preceding disabled-control frame exactly. The
first was empty. Those initial files cannot prove current-frame color parity.
Color is now captured before the auxiliary pass while its target still executes;
metadata is captured with its own target active, then the composed display is
captured independently after drawing the side columns.

An attempted direct VitaGL transfer readback was also invalid: that API requires
GPU-mapped destination memory, whereas the diagnostic supplied ordinary CPU
storage. It has been removed. Standard `glReadPixels` is used at the correct
execution boundary; the final auxiliary snapshot agrees with software replay
apart from the two flags described above. Intermediate transfer snapshots are
not valid auxiliary-image evidence. Pixel captures are timing-intrusive and
must not be presented as performance/audio measurements.

## Remaining work

Native edge-color evaluation, original AA coverage, underlying-layer retention,
edge-before-fog ordering, DS depth precision/ties, shadow/polygon-ID effects,
wireframe/clipping special cases, explicit alpha-test behavior and broader
scene tests remain. This pass must not be substituted for those stages or
overlaid after the original 2D composition.

The prototype currently covers the original renderer's G3 state contract;
additional stencil/scissor behavior and other unexercised states need review
before broad adoption. Native W-buffer and partial-depth cases need dedicated
validation. No foreground performance, sound or retail-motion approval is claimed.

## Reproduction

Create `g3-ds-scanlines.enabled` and `g3-metadata.enabled` before launching an
isolated profile. `g3-trace.enabled` enables full input/map capture. The separate
`g3-display-sequence.enabled` captures the deterministic Outside replay's final
screens without requiring G3 traces; use it with G3 tracing off for the
independent composed-screen check. Flags are read at process startup.

```sh
python3 tools/check_g3_scanline_vertices.py
python3 tools/check_g3_metadata.py
python3 tools/check_g3_metadata_capture.py <native-sequence-dir> --out <report.json>
python3 tools/check_g3_pass_comparison.py <disabled-dir> <enabled-dir> --out <report.json>
python3 tools/check_g3_pass_comparison.py <display-disabled-dir> <display-enabled-dir> --display-only
python3 tools/replay_g3_capture.py <native-sequence-dir> --prefix movement-0348- --metadata --fixed-z --adapted --out <private-replay-dir>
```

Private inputs, intermediate failures and final reports are retained under
ignored `local-data/reports/ds-metadata-20261206/`. All owned tests were stopped;
trace, row, metadata, display-only and replay flags were removed. The copied save
remains `0fdb822e...`; the manual executable remains `9ed7f82a...`. No physical
Vita, manual-profile installation, commit/push or ROM/asset distribution was used.
