# Retaining clipped polygon boundaries

The experimental DS scanline path now retains the complete convex polygon
produced by homogeneous clipping. This is a rendering compatibility correction,
not confirmation that the reported sprite stretching/pixel shifting is fixed.
The normal renderer and the fixed 720×540 center at x120/y2 are unchanged.

## Correction

The portable renderer previously split every clipped polygon into a triangle
fan before projection and scanline interpolation. This discarded its original
boundary even when clipping produced a quad, pentagon or larger polygon. Each
fan triangle then had its own interpolation edges and W normalization.

`tools/generate_g3_handler_build.py` preserves that normal path exactly. With
`g3-ds-scanlines.enabled`, it instead projects the complete clipped boundary,
normalizes W over that polygon, and supplies all its vertices to the existing
convex row builder. Its bounded 16-vertex input uses at most 42 fallback triangle
vertices. The ordinary triangle/quad submission order is retained. Unsupported
row polygons still use a triangle fan; no camera, artwork, world positions,
movement timing or sprite-specific snapping is introduced.

Polygon trace inspection and metadata reconstruction now understand larger
boundaries through `tools/g3_polygon_trace.py`. The flat-character interpolation
inspector still deliberately restricts itself to rectangles.

## Checks

`check_g3_clipped_polygons.py` compiles the actual generated submission and
original source functions. In 6,000 directed/random normal-path cases, including
clipping and both Z/W depth modes, the submitted vertex bytes are identical.
The input vertices are not modified. Another 66 clipped, reversed-winding and
translated cases retain larger convex boundaries with the exact same canonical
clip triangles, without the artificial fan edges. A clipped quad is also kept
as one row polygon. Existing row sampling/arena, coverage and projection checks
pass.

Native executable:
`1d37cba16cdd23b9b175ae387c7d8a890e3606a420921403c70773c7df244fe6`.
The ARM build inspection passes 1,019 game sources, original enum/char ABI,
18 archives and the code-only VPK.

The seeded Outside comparison has 55 geometry frames and 42,405 canonical clip
triangles. Before/after clip coordinates, UV/colors, polygon state, ordered draw
state and decoded textures match. Retaining boundaries reduces accepted trace
groups from 27,263 to 21,432; 500 groups retain more than four boundary vertices.
Fall-throughs to the ordinary triangle path fall from 1,716 to 1,150. Native G3
color changes at 109,419 accumulated pixels. There are zero missing pixels in
the prior opaque 5×5 interior neighborhoods and zero changes outside the fixed
center. These masks are bounded regression checks, not retail image parity.

An independent run with no pre-composition readbacks reproduces all 55 displayed
geometry screens byte-for-byte. Its 109 explicit clocks align, and 54 intermediate
refreshes retain the preceding scene. Both runs finish at map 411/x110/z886,
facing left.

A third run exercises the native metadata/edge passes. All 2,050,569 parallel
vertices preserve position/UV/alpha and match the source polygon edge descriptors.
The edge evaluator matches its CPU rule at 5,406,720 captured pixels, with
73,058 marked pixels and zero mismatches. Enabling those offscreen passes changes
neither G3 game color nor the composed screen in any of the 55 frames. Outline
colors and final AA/fog/lower-layer resolve are still not displayed.

With experimental renderer flags disabled, a fresh Continue restores the original
level-6 Turtwig checkpoint. The separate unsaved Bidoof fixture reaches commands,
display touch opens Fight with Tackle 35/35 and Withdraw 40/40, Cancel restores
commands, and Run returns to the identical field/party state. This is a regression
smoke test, not additional story progression. A readiness observation initially
timed out during the intro; the same pending response completed afterward without
restarting the process.

All owned automated runs are stopped and their flags/audio are restored. The
copied save retains SHA-256
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
The separate user-owned motion window was neither controlled nor installed over.
No physical Vita, commit, push or ROM distribution was used.

## Remaining boundary

The remaining fallback inputs in this route consist of 1,103 polygons collapsing
to zero area on the DS grid and 47 with non-convex rounded boundaries. These are
descriptive classifications, not proof of their correct DS treatment. Degenerate
and rounded polygons, exact integer attributes/depth, complete AA/fog/visibility,
other scenes and foreground performance still require work. The earlier optional
area-scaling comparison remains separate and disabled by default. User-reported
sprite motion is unresolved.

Private evidence is under `local-data/reports/clipped-polygons-20261206/`.

```sh
python3 tools/check_g3_clipped_polygons.py
python3 tools/inspect_g3_polygons.py <private-native-walk> --out <private-inspection.json>
python3 tools/check_g3_clipping_capture.py <private-old-walk> <private-new-walk> --out <private-comparison.json>
python3 tools/check_presentation_refreshes.py <private-new-walk> <private-display-control> --out <private-clock-check.json>
python3 tools/check_g3_metadata_capture.py <private-metadata-walk> --out <private-metadata-check.json>
python3 tools/check_g3_pass_comparison.py <private-new-walk> <private-metadata-walk> --out <private-color-control.json>
```
