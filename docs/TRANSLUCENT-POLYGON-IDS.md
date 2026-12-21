# Translucent polygon-ID rejection

Sophie's thin dark strips beside houses/mailboxes exposed repeated blending of
overlapping shadow polygons. This opt-in native correction is separate from the
unfinished opaque edge/AA pipeline. It is not yet installed in her manual test.

## Measured cause

In `opaque-resolve-20261206/native-v2-selected`, tick 348 at original upper-screen
pixels (102,80) and (103,80), grass [46,111,105] was darkened to [23,56,53]. Two
distinct source polygons from draws 25 and 27 have translucent polygon ID 0 and
alpha 9/31. The old GL path blends both. Adjacent grass with one shadow is
[33,79,75]. `tools/inspect_g3_pixel.py` and
`opaque-resolve-20261206/dark-line-pixels-first.json` retain the source analysis.
Triangle duplicates on a shared diagonal in that ideal sampler are not, by
themselves, evidence of two native fragments; the two distinct draws are.

## Native implementation

`runtime/platform/vita_g3_ids.inc` is gated by QA and
`g3-polygon-ids.enabled`. Off preserves the original draw path.
Stencil low seven bits store last translucent ID 0..63; 64 is the clear/opaque
sentinel. A translucent fragment with the same last ID is rejected. A passing
opaque fragment resets the sentinel; alpha-zero/depth-failed fragments do not
change IDs. Only the latest translucent ID is remembered, not every prior ID.

Z draws classify fully opaque/partial fragments before fog using the shader's
`dsOpacityClass`. W's native explicit-depth path requires a separate no-DEPTH
opacity classifier. Bit 7 holds temporary visibility. Two ordered stencil
comparisons separated by reversible low-bit inversion implement visibility AND
different-ID, including overlaps inside one submitted batch. The existing
polygon depth-write setting is retained. Clear resets IDs each original G3
frame. Shader class zero preserves the normal program.

This is not a complete DS shadow-mode, fog, sorting, wireframe or AA implementation.
The additional W passes also require broader performance review. Do not enable
it globally on the strength of one field walk.

## Verification, 6 December 2026

Candidate executable:
`48ad1a7a556c2dc5ddb7584b26c71736e012900561fc4242b9b50c17a71a1e04`.
Private evidence: `local-data/reports/polygon-ids-20261206/`.

- `native-v1`: 16 sequence types × 8 ID orderings × Z/W halves; 98,304-pixel
  image and a second 98,304-pixel clear/reset image pass the independent pixel
  model. GL error zero. Coverage includes IDs 0/63, A3-like alpha, binary cutouts,
  decal alpha, opaque reset, failed depth, depth-writing translucency, duplicate
  primitives and mixed Z/W mode sequences.
- `control-v1` bypasses ID rejection. The checker correctly rejects 4,480 pixels
  in each Z/W half. The clear-only control passes. Preserve this negative result.
- `field-v1-selected`: a seeded Outside walk completes at map411 x110/z886.
  Three retained frames (ticks348/390/456) have byte-identical source polygons,
  submitted vertices, draw states and decoded textures to the earlier capture.
  They change 128/147/179 native pixels respectively.
- At the measured doubled strip, pixels102/103 now equal [33,79,75], while
  adjacent single shadows and unshadowed grass retain their original values.
  `field-v1-comparison.json` and `field-v1-selected/field-start.png` record this.
- The save SHA remains
  `0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
  Owned tests stop and restore their previous flags/audio. No manual profile,
  physical Vita, commit or push is involved.

## Reproduce

The private `local-data/run-sampling-probe.ps1 -Probe id` wrapper sets the
necessary flags, copies fresh evidence and restores settings. Add `-Control`
for the negative control. The checker intentionally exits nonzero for it.

```powershell
py tools/check_g3_id_probe.py <native-probe-folder> --out <new-report.json>
```

The field capture wrapper accepts `-PolygonIDs`; selected capture ticks avoid
unnecessary geometry copies. It is deliberately slow with tracing/auxiliary
passes enabled and is not a performance benchmark or user approval.
