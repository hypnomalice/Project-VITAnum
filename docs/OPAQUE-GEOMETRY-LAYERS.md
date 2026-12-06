# Auxiliary opaque geometry layers

This is unfinished, opt-in renderer work. It retains two opaque geometry colors
for the future DS edge/AA resolve. It does **not** change the displayed game,
complete anti-aliasing, or fix the reported sprite stretching/pixel shifting.
The synthetic native Z/W canary now passes. The strict captured-scene
comparison remains unresolved.

The subsequent [auxiliary edge/AA resolve](DS-OPAQUE-RESOLVE.md) is separately
tested using these native layer inputs. Its passing postprocess comparison does
not establish that this geometry layer matches DS visibility.

## Implementation

`g3-opaque-layers.enabled` requires the existing scanline and metadata flags.
The default game shaders remain unchanged. Separate auxiliary Z/W programs use
the original texture sampling, modulation/decal handling and vertex colors.
Geometry opacity is classified before fog. One target retains the nearest
opaque geometry; another rejects that depth and selects the next deeper one.
The current comparison uses the native 24-bit sampling grid over float depth.
It is not an implementation of exact DS integer depth/interpolation.

Color vertices and per-draw viewport, culling, Z/W, texture and fog settings
are retained until the game's original geometry clear. Cached texture IDs are
pinned for that generation. Cache eviction skips pins and terminates if every
remaining entry is pinned; clear releases them. This preserves draws across
refreshes without borrowing already-deleted textures. Unchanged refreshes do
not replay the history.

The W path has a separate no-DEPTH visibility classification pass using stencil
before the depth-replacement color draw. This corrects opacity rejection in the
canary. A dedicated auxiliary vertex varying carries clip W in perspective,
avoiding a second approximate fragment reciprocal. Its exact power-of-two
conversion (`W / 4096`) maps fixed-point W onto the same sampled `depth * 2^24`
grid used by auxiliary Z comparisons. This is not a claim of exact DS integer
depth normalization or interpolation. The temporary
stencil state is restored through the available front-state queries and the
mirrored state used by this renderer; asymmetric external stencil state has
not been verified. These data are deliberately not connected to composition.

After both targets execute, tracing copies their colors through the GPU before
CPU readback. Direct readback of the non-executing front target returned an old
empty image in the first native experiment. Depth is copied to packed RGB24
through the existing validated post-pass mechanism. These copies occur after
the front-to-lower dependency, not before it.

## Verified contracts

`check_g3_opaque_layers.py` executes the actual auxiliary shader in software GL
with independent procedural expectations. All 786,432 pixels pass for ordinary
and adapted interfaces, Z/W modes, depth ordering/ties, texture alpha, decal,
pre-fog opacity, and clear colors. This is a shader contract check, not native
hardware or full DS AA validation.

`check_g3_layer_lifetime.py` executes the actual queue/clear functions and
generated cache trimmer. It verifies copied vertices/fog, retained draw history,
texture pins, all-pinned budget termination, clear, and the disabled control.

Earlier candidate executable, used by the original 55-frame regression:
`b6a25343fc9fdca31fca215b70d60c1aec54c6be2a61d77da2c7c5464dcdb875`.
The cross-build verifies 1,019 game sources, original enum/char ABI, 18 ARM
archives and a code-only VPK.

Its actual 55-frame Outside run has the same original polygons, submitted
vertices, draw states and textures as the preceding clipped-boundary candidate.
All 55 G3 game colors and composed screens are byte-identical. An independent
display-only run, with auxiliary passes and pre-composition tracing disabled,
also matches all 55 screens, aligns 109 explicit clocks and retains 54 intermediate
scenes. Both runs end at map 411/x110/z886, facing left. These checks establish
bounded regression safety, not a visual improvement or full-game compatibility.

The corrected W build (`native-v7`) repeats that route with exactly the same
21,432 source polygons, 2,050,569 submitted vertices, draw states and decoded
textures. All 55 original game colors and composed screens match v4 exactly.
The route contains no W draws; its auxiliary Z front/lower colors and packed
depth also match v4 in every pixel. Consequently the earlier strict Z replay
discrepancy below is still applicable, not silently resolved by this W change.

The independent `display-control-v7` disables auxiliary passes and all
pre-composition tracing. It matches the traced run's 55 scenes at 109 explicit
clocks, retaining 54 intermediate presentations, and all 109 screens match the
previous native display-only baseline. Neither this route nor the synthetic
W canary establishes subjective motion fidelity, performance or retail parity.

## Failures and next boundary

The asset-free native probe paints both DS halves with Z/W examples, cutout
and partial alpha, decal, equal-depth ordering, extra far geometry, and empty
underlying layers. It also checks clear-and-reuse and unchanged-refresh lifetime.

- The first build lacked the auxiliary vertex-shader declaration; compilation
  rejected it. The missing declaration was corrected before native testing.
- Initial direct front readback returned an empty stale image. The GPU-copy
  capture correction made the color results observable correctly.
- Conditional discard and a separate Cg `clip` experiment both failed to reject
  pixels in the auxiliary W-depth program. The clip variant was removed. The
  source of this native behavior is not assigned to compiler or emulator.
- The stencil visibility pass fixes all front-layer color cases. All Z cases
  and the cleared-generation case pass their native color/depth expectations.
- The earlier reciprocal W path failed: 1,024 front depth samples differed beyond the one-unit tolerance;
  the lower layer has 2,816 such depth differences and 1,024 color differences.
  A lone W-plane incorrectly appears as its own lower layer. Quarter-depth W
  values can differ by two units on the sampled native grid. The expectations
  were not loosened to make this pass.

The later direct-W experiment (`probe-v5`) corrected all colors and eliminated
self-selection of the lone plane, but still failed 1,024 front and 1,792 lower
depth samples. Mapping auxiliary W to its existing power-of-two grid then
passed all 393,216 original native color/depth checks (`probe-v6`).

The extended `probe-v7` also checks nonconstant perspective W across two
triangles, crossing a fixed blue plane in both DS halves. Independent rational
barycentric expectations validate front/lower colors and depth within the same
one-unit tolerance. All 589,824 pixel-layer checks pass, including original
opacity/decal/tie cases, generation clearing and the crossing surfaces.
Current executable: `a7bfa737e2b58e458c809f029120d36b9013abc19cb09f3f293cf3702fe6e764`.
These are bounded auxiliary contracts, not retail DS depth or displayed AA.

The first captured-town comparison improperly combined native front-depth data
with software-rasterized candidate depths and used an EGL depth24 target. That
cross-GPU diagnostic reported 24,018 color differences; it is not evidence of
24,018 native rendering errors. The corrected reference uses float32 storage
and each renderer's own front depth. Its first scene still has 233 front and
177 lower color differences beyond tolerance two, out of 196,608 compared
pixels. It remains a failing strict comparison. More frames were not replayed
after that failure. Raster/depth ties and texture sampling need isolation before
claiming the colors are a retail reference or feeding them into AA.

Still required: broader captured W scenes and exact DS depth rules, complete two-layer visibility/IDs,
translucent and shadow behavior, geometric AA coverage, edge-before-fog ordering,
final resolve before the original 2D compositor, broader scenes and performance.
An outline overlay or blending over the finished top color is not a substitute.

## Evidence and storage

Private evidence is under `local-data/reports/opaque-layers-20261206/`, including
failed candidates/probes, `native-v4/`, `replay-v4-f32/`, regression controls and
the completed capture recovery receipt. The final native capture completed,
including its field snapshot, but the destination copy exhausted E: space.
Its 2,518 fresh source files were subsequently copied and SHA-256 verified
without rerunning or replacing the completed native test.

Two completed capture directories were copied to
`G:/Project VITAnum QA/2026-12-06/`, with every file SHA-256 verified before
removing the original copies. Their previous E: paths are junctions:
`display-phase-20261206` (8,291 files) and `clipped-polygons-20261206`
(4,483 files). The manifests are beside those G: directories. This freed about
3 GB while preserving existing links and read-only replay inputs.

All owned tests are stopped; flags/audio are restored. The copied save remains
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
The user-owned motion window was not controlled or installed over. No physical
Vita, commit, push or ROM distribution was used.

```sh
python3 tools/check_g3_opaque_layers.py
python3 tools/check_g3_layer_lifetime.py
python3 tools/check_g3_layer_probe.py <private-probe-v7> --varying --out <private-result.json>
python3 tools/check_g3_layers_capture.py <private-walk> --prefix movement-0348- --out <new-private-replay>
```

The native v7 probe passes. The captured-scene command still reports the
unresolved strict comparison described above; it must not be listed as passing.
