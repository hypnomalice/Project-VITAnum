# DS scanline renderer prototype

Local investigation, 6 December 2026. The full-game objective and reported
sprite-motion defect remain open. This path is opt-in through
`g3-ds-scanlines.enabled`; do not replace the user-confirmed ground-fix baseline.
The fixed 720×540 center, original camera, object positions and textures stay
under the original game. No physical Vita was used.

## Hardware evidence and original state

[StrikerX3's MIT-licensed nds-interp](https://github.com/StrikerX3/nds-interp)
publishes hardware-captured wireframe slope spans and its generator source.
Revision `e3acde4c35ac53e628a2548238870a287409733e` is pinned in the vendored
`runtime/platform/third_party/nds_interp/` header/license/provenance. Its four
fingerprinted capture files remain private. The actual vendored header passes
198,404 slopes / 19,010,241 spans with zero mismatches. These tests measure
edges, not filled polygons, UV/depth interpolation or complete game fidelity.

The native field trace records `DISP3DCNT=0x3039`: AA and edge marking are both
enabled. Original area loading enables edge marking and selects its color table
in `engine/src/overlay005/area_data.c`. Actual raw polygon IDs include 0, 2, 8,
32 and 40. The portable G3 shader/batch path does not implement those AA/edge
effects; the earlier fractional coverage tolerance did not supply them.
The [DS renderer research](https://melonds.kuribo64.net/comments.php?id=85) and
[GBATEK](https://problemkaputt.de/gbatek.htm#ds3dtoonedgefogalphablendingantialiasing)
explain why conventional triangle interpolation/coverage is insufficient.

## Prototype implementation

- `g3_scanlines.h` builds convex polygon row intervals from DS integer points
  using the hardware-tested slope helper. It exposes unclipped interpolation
  bounds separately from visible coverage and respects the real flat bottom.
- `g3_scanline_vertices.h` emits those rows through the existing G3 pipeline,
  preserving winding, clip W and source attributes. Whole-scene DS projection
  is used. Unsupported/degenerate projected polygons retain the existing path.
- Edge attributes currently use float perspective math. DS integer interpolation
  factors, full quad/clipped-polygon behavior, AA coverage/color, edge colors,
  polygon-ID effects and other special cases still need implementation/tests.
- The generated vertex appender now flushes at a triangle boundary before its
  fixed arena can fill. Stress tests verify ordering and lossless submission.
- The optional sampler quantizes the lookup to signed 16-bit texture coordinates
  with four fractional bits and samples texel centers. A bounded float-error
  allowance resolves exact-coordinate ties; this does not replace the missing
  DS perspective-factor calculation. The disabled branch is tested against
  the unchanged original shader, including GL mirrored-repeat boundaries.

## Native row-renderer comparison

Executable `eefce57973877732e821d0e80d020dfed768b8d1947bf4f721c6bed1b90c9863`
tested the row renderer before fixed-grid sampling was added. Two uninterrupted
Outside replays captured 55 geometry frames / 27,263 original polygons each.
All original clip positions and attributes match exactly across modes. Both
walks finish at map 411, x110/z886, facing left; the copied save is unchanged.

Across all 55 native readbacks, no missing pixels were found inside the matched
fractional baseline's opaque 5×5 neighborhoods. This is a bounded coverage mask,
not proof of every edge or visual effect. One frame emits 51,450 vertices from
513 original polygons, with 478 using rows and 35 falling back. The earlier
integer-projection-only candidate visibly produced ground gaps.

A repeated NPC pose in 29 recorded draw inputs had 19 software-rendered patterns
with fractional geometry. Rows reduced this to three; three visible pixels at
the middle texture boundary still changed within the same 34×33 size. Fixed-grid
sampling reduces it to one pattern per 33×33 or 34×33 size in the software replay.
That is an isolated sampling diagnostic, not retail hardware or native full-scene
motion approval. The 33/34 width change comes from integer vertex projection.

The fixed-grid sampler also passes 1,512 procedural GPU cases covering four
texture sizes, signed wrap, clamp/repeat/mirror, boundary errors and fractional
truncation.

Combined executable:
`7ef26ae3ad5e20b323ff543e53132cc938a2babd866d1c1a0e4af751f1e28e75`.
The sampler-disabled native output is byte-identical to the preceding shader
across all 55 matched frames. With rows and sampling enabled, original positions
and attributes still match, submitted vertices match the earlier row prototype,
all draws report sampling enabled, and the interior coverage mask still finds
zero missing pixels in 55 native frames.

Actual native upper-body samples of the repeated pose are stable within each
33×33 or 34×33 size (three and 26 frames respectively, channel tolerance two).
The fractional baseline changes up to six and 74 masked pixels in those groups.
Both native row variants were already stable in this subset; the additional
sampler benefit was measured in software replay and signed-addressing tests.
These bounded checks do not prove retail motion, every pose or scene occlusion.

## Reproduction and limits

The [native sampling probe](NATIVE-SAMPLING-PROBE.md) separately tests procedural
sprite-sized rows and constant-texel controls at captured W magnitudes. Its
native fixture passes while software replay differs. Do not infer a native
sampler defect from the software discrepancy or treat this as a motion fix.

The [clipped-boundary correction](CLIPPED-POLYGONS.md) now retains complete
homogeneously clipped polygons instead of feeding their fan triangles to the
row builder. It passes native source/coverage/display-control checks and leaves
the normal renderer unchanged; it does not establish retail motion fidelity.

The [presentation scaling investigation](PRESENTATION-SCALING.md) separately
measures output-pattern changes introduced by the fixed fractional upscale,
even with a stable isolated DS sprite. An optional area-sampling QA mode passes
software and native canaries; its visible motion tradeoff is not yet approved.

The subsequent [attribute investigation](DS-ATTRIBUTE-INTERPOLATION.md) adds an
offline integer-factor model. In the recorded walk it selects the same texels
as ideal interpolation for all 88 eligible character rectangles. It is not
integrated or presented as a movement fix; reversed poses need separate inputs.

The subsequent [edge-pipeline investigation](DS-EDGE-PIPELINE.md) fixes the native
edge/fog/toon register banks, adds exact edge-palette capture, verifies bounded
native depth-texture access, and supplies reference edge/AA rules. The native
outline/AA pass remains unfinished; these additions do not promote the row
prototype to the default renderer.

The subsequent [native metadata pass](DS-METADATA-PASS.md) adds the auxiliary
polygon-ID/edge/fog map. Matched native traces and independent composed-screen
captures show that collecting this map leaves the bounded Outside walk's game
image unchanged. Native outline colors and AA resolve are still missing.

```sh
python3 tools/check_ds_slopes.py --data <private-extracted-hardware-data>
python3 tools/check_ds_scanlines.py
python3 tools/check_g3_scanline_vertices.py
python3 tools/check_g3_sampling.py
python3 tools/inspect_g3_polygons.py <private-capture-dir> --out <private-report.json>
```

Private evidence is under `local-data/reports/ds-scanlines-20261206/`. Native
`g3-polygons.jsonl` now records original control/attribute bits and submitted
vertex counts; draw metadata records sampling mode, dimensions and texture offset.
Tracing is opt-in and changes timing. Hidden-runner timings are not foreground
performance or audio validation.

Do not send `qa_control.py wait` during a deterministic movement replay: that
command holds neutral SDK input and overrides replay buttons. Earlier paired
two-tile captures still had identical original geometry, but were not the full
90-refresh walk. The uninterrupted comparisons here avoid that input override.

No commit/push, manual player-save change, physical Vita access or ROM/asset
distribution was used. A stable isolated sprite is insufficient by itself:
shared-scene motion, occlusion and retail fidelity remain required.
