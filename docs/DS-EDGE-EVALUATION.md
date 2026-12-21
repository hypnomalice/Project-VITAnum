# Native outline evaluation

The scanline prototype now evaluates the original eight-color outline palette
from its native polygon-ID/possible-edge map and native depth surface. The
result remains an offscreen data texture. It is not the final AA/fog resolve,
is not displayed, and is not enabled by default. Sprite-motion approval and
full-game compatibility remain open.

## Pipeline

`g3_edges.cg` compares the four cardinal neighbors of each possible-edge opaque
pixel. A different ID with strictly greater depth marks the pixel. Missing
neighbors use the original rear-plane ID/depth; the two 192-row DS halves do
not read one another at their borders. The ID selects one of eight original
RGB555 palette entries, expanded to logical RGB6.

Output RGBA bytes store logical RGB6 components and coverage 16 or 31 when
marked, zero otherwise. These are data values, not final display opacity or
an approximation blended over the current top color. Actual underlying color,
geometric AA coverage and fog ordering are still required before display.

`vita_g3_edges.inc` aliases the auxiliary native depth attachment through
VitaGL's DF32M texture view and samples it from a separate render target. It
uses an explicit grid `min(0xffffff, floor(clamp(z,0,1)*0x1000000))` for the
current native depth surface. This quantization is not a claim that the source
portable rasterizer already has exact DS depth interpolation/precision.

The post pass preserves its incoming framebuffer, program, viewport, texture
units 0/1, depth-write/color masks and test enables. The original G3 color
texture and 2D compositor are unchanged. Original palette/AA/enable state is
recorded with each result so an area transition cannot be checked against a
previous frame's palette by accident.

## Native verification

Executable:
`3cf579d037b72c27731fa8be2a79f493b6dbf76cb5fbe784b7325d494f6beaba`.

The asset-free startup probe paints all 64 IDs into both DS halves, using exact
quarter depths, possible-edge gates and eight distinct RGB555 palette colors,
including black. Its stronger pattern includes differing IDs at equal depths
and differing depths inside the same ID. This checks the strict depth test and
prevents depth variation alone from manufacturing an edge.

All 98,304 pixels match the actual CPU rule helper in each of three native modes:
coverage 31, coverage 16 and disabled. The first two mark 5,298 pixels; disabled
marks none. Every captured ID, spatial depth sample, color and coverage value
matches the known fixture. This verifies the native depth texture's spatial
layout, not merely four uniform-depth samples.

In the original deterministic Outside walk, 55 native geometry frames contain
27,263 accepted polygons. The evaluator matches the CPU rules at all 5,406,720
pixels using each frame's captured native metadata/depth. It marks 73,058
accumulated pixels, ranging from 1,262 to 1,409 per frame, with zero mismatches.
Native metadata placement/transport still passes for 2,681,220 parallel vertices.

The paired disabled run has identical original polygon inputs, submitted color
vertices, draw states and decoded textures. All 55 G3 color images and composed
screens are byte-identical. A second pair with no G3 input readback before
composition captures all 109 refreshes in the interval: composed screens are
also byte-identical and both final field states match (map 411/x110/z886/left).
These bounded comparisons do not prove other scenes, performance or retail
fidelity.

The probe also resumes Continue with the unchanged level-6 Turtwig save. The
copied save remains `0fdb822e...`; the manual executable remains `9ed7f82a...`.
All automated test runners were stopped and their temporary flags/replay files removed. No
physical Vita, manual-profile installation, commit/push or ROM distribution was
used.

## Failures caught during implementation

The first mathematically equivalent Cg helper/compound-branch version compiled
but incorrectly marked most interior pixels. The native fixture rejected
70,770 pixels. Straight-line cardinal checks corrected the result; this finding
does not establish the precise compiler/backend cause. The failed captures are
retained privately and must not be counted as passes.

Cross-FBO readback timing also matters. For ordinary metadata-only tracing, read
the metadata while that target is current. When evaluating outlines, tracing
instead copies metadata through the GPU **after** edge evaluation, then captures
the depth grid. It does not finish/read metadata before the edge kernel and
therefore cannot hide a metadata-to-edge dependency with an extra CPU wait.
The independent composed-screen check performs no G3 input readback at all.

## Scope and next fidelity work

Exact agreement here proves the outline rule **given the prototype's input
map and native depth grid**. Unsupported polygons still lack precise edge flags;
the source native renderer's DS depth ties, translucent-ID behavior, shadows,
wireframes, AA coverage, fog and underlying-layer retention remain incomplete.
Do not treat this as a completed original DS rasterizer or apply the data after
the original 2D composition.

The captured NPC back-facing quad has equal original W at all four vertices
(2,615,859), normalized W 10,218, and full-range UV endpoints 0/1. Replacing its
W with another common scale cannot change its relative perspective weights.
No W-only or sprite-only correction was made. The public
[interpolator research notes](https://github.com/melonDS-emu/melonDS/blob/master/src/GPU3D_Soft.h)
describe reduced-precision X/Y factors and conditions on the normalized W's low
bits for a linear shortcut. These are an emulator author's hardware-based
model, not independent retail-game image proof. Fixed-coordinate interpolation,
UV direction and projected size changes need targeted comparison before claiming
a sprite-stretching fix. No GPL renderer implementation is vendored here.

## Reproduction

Before starting an isolated profile, enable scanlines, metadata and
`g3-edges.enabled`. `g3-edge-probe.enabled` runs the procedural startup fixture.
The evaluator requires metadata, which requires scanlines. `g3-trace.enabled`
records exact inputs and offscreen results; use the separate display-sequence
flag with G3 traces off for the independent composed-screen comparison.

```sh
python3 tools/check_g3_edges_capture.py <probe-dir> --prefix edge-probe-aa0- --probe
python3 tools/check_g3_edges_capture.py <probe-dir> --prefix edge-probe-aa1- --probe
python3 tools/check_g3_edges_capture.py <probe-dir> --prefix edge-probe-disabled- --probe
python3 tools/check_g3_edges_capture.py <native-dir> --prefix movement-0348- --out <report.json>
python3 tools/check_g3_metadata_capture.py <native-dir> --out <report.json>
python3 tools/check_g3_pass_comparison.py <disabled-dir> <enabled-dir> --out <report.json>
python3 tools/check_g3_pass_comparison.py <display-disabled-dir> <display-enabled-dir> --display-only
```

Evidence, intermediate failures and per-frame checks stay under ignored
`local-data/reports/ds-edge-evaluation-20261206/`.

## Interactive motion check

A separate `local-data/vita3k-motion-playtest` profile was opened visibly after
the automated checks. It runs the same executable with scanlines/fixed sampling
enabled, native metadata/edge passes disabled, no replay/slowdown, and the
original Outside dev entry. Its mutable files are independent of both the
automated QA profile and the manual game. The user has been asked to check NPC
motion; no visual approval has been received yet. Leave this interactive window
under the user's control and avoid additional emulator runs while they record.
