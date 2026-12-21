# Rendering investigation: black/magenta corruption

The later [rendering, movement and input audit](RENDERING-MOVEMENT-INPUT-AUDIT.md) covers the moving outdoor defects. Sophie has confirmed fixes for building flicker and the ground squares. Pixel shifting during movement remains unresolved.

The subsequent [DS scanline prototype](DS-SCANLINE-PROTOTYPE.md) uses published
hardware edge captures, original native fill flags and uninterrupted matched
walks. It has promising coverage/sampling evidence but is not the default or a
verified retail-motion fix. Keep the rejected sprite-only translation disabled.

The [edge-pipeline investigation](DS-EDGE-PIPELINE.md) subsequently found and
corrected independent storage for lookup-register aliases: an actual native
palette capture retained only four of the game's eight requested edge colors.
Native depth sampling and reference edge/AA rules now pass bounded tests;
the native outline/AA pass still needs implementation.

## Exact polygon comparison, 6 December 2026

The opt-in G3 trace now records accepted polygons before batching/coverage:
exact fixed-point clip positions, original polygon boundaries, current viewport,
the portable engine's float UV/color attributes, and projected host vertices.
These complement the actual submitted draw/texture/readback records. They do not
claim that the portable engine's already-float attributes have DS precision.
No geometry or attributes are changed by this diagnostic hook.

This exposed a concrete bug in the **disabled** DS projection experiment's
viewport command path. Original `ConvertMsgParams` left viewport conversion as
a TODO. Register/FIFO/list decoding places the packed parameter in `numsU64[1]`,
but dispatch read slot zero, which still contained an address/stale command
value. A native outdoor trace recorded `0x001f8080` instead of `0xbfff0000`.
The native generator now converts that parameter before dispatch. The actual
generated conversion/dispatch bodies pass 10,000 converted and already-packed
payload cases in `tools/check_g3_viewport_command.py`. This is not a fix for
motion in the normal fractional renderer, which does not use this projection.

Native comparison executable:
`bcbd05ca75bd4c2b8e25e01487d2181a0c0ac71045acf03eecd758d5495adf98`.
Two isolated deterministic Outside walks, with shared fixed-matrix experiments
disabled, captured 55 geometry frames / 27,744 accepted polygons per run. Their
original clip positions and UV/color attributes are identical. The corrected
viewport is `0xbfff0000`; both walks finish at map 411, x114/z886 facing left.
The copied persistent save is unchanged. `tools/inspect_g3_polygons.py` validates
polygon/draw vertex counts, source attributes, W conversion and triangulation;
it skips empty 60 Hz refreshes rather than reuse an older 3D readback.

**Do not enable the pixel-grid experiment:** the corrected native test still
produces vertical ground gaps. Across those 55 frames, 1,793 accumulated missing
pixels lie inside areas whose matched baseline has an opaque 5×5 neighborhood.
That is a diagnostic mask, not a claim that every counted pixel is one unique
ground defect. The actual screenshots visibly show the gaps. In frame 435,
source pixel (99,69) is covered by baseline draw 10 / triangle 8; no submitted
pixel-grid triangle covers its center, even before culling or texture sampling.
Software GL reproduces all four selected frames' native baseline gap counts
(53,49,47,47). Whole-scene half-pixel sample offsets still leave 29–50 gaps in
these frames, so an origin offset alone is also insufficient.

An identical-pose NPC quad crosses 33/34-pixel integer widths in the pixel-grid
run. This is measured projection behavior, not evidence of retail fidelity.
The next correction needs polygon/scanline coverage and attribute sampling
validated together against hardware behavior; independent sprite translation
remains rejected. No sprite-motion fix is claimed here.

Private exact traces, readbacks, comparison masks and probe results are under
`local-data/reports/exact-motion-20261206/`. `tools/qa_control.py g3-capture --out
<new-private-directory>` exports one completed opt-in native capture. The test
process was stopped at idle; replay and projection/trace flags were removed
from that independent profile. The manual baseline and physical Vita were not
used. No commit or push was made.

## NPC movement sampling, 6 December 2026

Sophie's `plartinum.mp4` is a 60 FPS side-by-side video (left slow, right full
speed). The additional `20261206-0346-44.0826988.mp4` is encoded at 30 FPS and
focuses on the lower NPC. Both show the same back-facing pose changing pixel
shape while the camera moves. Video resizing can add sampling artifacts, so
the diagnosis also used original-size G3 captures.

Four native frames from the deterministic outdoor walk contain an identical
NPC texture hash and projected dimensions, but different fractional X origins
and different rendered pixel patterns. Thus presentation/video scaling is not
the only source of the effect.

A sprite-only experiment translated flat indexed quads onto the source pixel
grid without changing their dimensions. Its 32-phase software sweep reduced
17 pixel patterns to one; the native comparison changed only two of 34 draw
batches, but still had residual pixel differences. Sophie reported an
improvement, followed by independent-looking NPC drift and stretching in some
poses. **Rejected:** a stable isolated sprite is insufficient if it separates
from the scene. This adapter was removed from native generation; its helper,
test and captures remain ignored private diagnostics.

A separate opt-in shared-matrix correction now preserves product fractions
until the final shift and independently updates position/directional matrices.
The legacy implementation rounded every product, multiplied only part of some
matrices, and reused the directional result for position matrices. Scale in
position/vector mode also incorrectly changed the directional matrix.
The arithmetic follows [GBATEK's fixed-point matrix description](https://problemkaputt.de/gbatek.htm#ds3dmatrixexamplesmathsbasics).
`tools/check_g3_matrices.py` compiles the actual generated commands: 2,000
command/vertex cases pass, with 1,965 differing legacy negative controls.
This establishes the tested arithmetic/ownership correction, **not** a visual
fix or complete DS renderer accuracy.

The matrix comparison cross-built, passed executable/package checks and reached
the original outdoor game at 30 logic updates/s after tracing. Sophie still
reported sprite stretching/pixel shifting. She explicitly clarified that the
returning bug was **not** the ground squares. The matrix experiment remains
disabled unless `g3-hardware-matrices.enabled` exists before launch. Do not
promote it as the solution to motion artifacts.

The isolated visible installation was restored to the exact user-confirmed
ground-fix executable (`9ed7f82a…`), with normal pacing and automatic input replay
disabled. Further candidates need shared-scene motion/occlusion checks, not
only isolated sprite hashes. No physical Vita, push, or ROM distribution was
used. The videos and all captures remain ignored under `local-data/`.

## Ground coverage candidate, 6 December 2026

The latest recording contains a one-source-pixel black square on the path at
3.267 seconds (frame 98, recording pixel 419/293). It disappears in frame 99,
returns in frame 100 and disappears again in frame 101. Earlier roof-focused
analysis missed this distinct defect. Enlarged crops remain ignored under
`local-data/reports/remaining-video-20261206/`.

A software replay of actual outdoor vertices reproduces isolated transparent
pixels when translating the camera by fractions of a source pixel. At one
reproduced hole, two floor edges with different endpoints pass within roughly
0.0008 source pixels of one another. Host triangle coverage leaves a pixel
uncovered at particular camera phases. The decoded road texture is opaque;
this reproduction does not depend on Vita3K presentation or texture uploads.
It provides a matching mechanism, not proof that every artifact in the video
has this cause.

The candidate native adaptation gives opaque triangle edges a 1/256-source-pixel
coverage tolerance. It extrapolates the original depth and perspective UV/color
planes to the new edge instead of stretching those attributes. Fractional-alpha
and A3I5/A5I3 batches retain their original geometry to avoid double blending.
Degenerate triangles, invalid W and excessive sharp-corner offsets are left
unchanged. The center viewport, camera matrices, movement and source textures
are unchanged. This is a narrowly bounded host-raster adaptation; it is not a
complete implementation of the DS scanline rasterizer's edge rules.

`runtime/platform/g3_coverage.h` is used by the generated native draw wrapper.
The capture hook records the corrected vertices actually submitted. For an A/B
run, create `g3-coverage.disabled` in local player data before launching; remove
it to enable the candidate. Its state is logged once on the first G3 batch.

`tools/check_g3_coverage.py` compiles that actual header and replays private,
pre-correction captures with software GL. Across 32 camera phases in each of
two outdoor captures, baseline isolated holes were 3 and 4; with the correction
both counts were zero. Unequal-W, tilted-depth and nonuniform-attribute checks
verify the interior interpolation planes for both windings. The native build
and executable inspection passed. Sophie then confirmed **the ground squares
are gone** in the visible native test (eboot SHA-256
`9ed7f82a9585d5505a69367accf81db373948459a253e9cc4f75579b5164b6ea`).
Native logs confirm Outside initialization and opaque coverage ON. She still
reports pixel shifting while moving and says it differs from the retail game.
That remaining motion/fidelity issue is not fixed. Physical hardware remains
untested.

### Separate pixel-grid experiment

The current portable renderer retains fractional projected positions. The DS
geometry pipeline produces integer native-resolution screen coordinates and
has distinct edge-fill rules. This was checked against the primary
[melonDS geometry implementation](https://github.com/melonDS-emu/melonDS/blob/master/src/GPU3D.cpp)
and [scanline rasterizer](https://github.com/melonDS-emu/melonDS/blob/master/src/GPU3D_Soft.cpp).

The opt-in `g3-ds-projection.enabled` experiment implements the DS viewport
division, Y inversion, masks and large-W precision rule. Its compiled helper
passes corner, sub-viewport, fixed pixel-step and invalid-W checks. However,
the captured-geometry projection/coverage interaction check found 23 remaining
isolated gaps in one scene over 16 camera phases (another scene passed).
Reconstruction of clip coordinates from captures is approximate, but this is
enough evidence to reject enabling the experiment by default. It has **not**
been enabled in a user playtest. Matching screen-coordinate precision
alone does not establish matching DS rasterization or fix the reported motion.

Separate native depth-store/load probing found that G3 depth was discarded on
framebuffer transitions. The G3 FBO now preserves depth until the game's
explicit clear. The native canary and `tools/check_depth_contract.py` confirm
preserved occlusion and working explicit clears. Sophie still saw the ground
defect after that correction. An opt-in pre-present `glFinish` also failed to
remove it; `sync-present.enabled` is disabled for the coverage candidate test.

### Native-resolution composition comparison

The independent, opt-in `native-composition.enabled` comparison combines the
original layers in a 256x192 color target and then nearest-upscales that target
into the same 720x540 center. It does not add filtering or move the viewport.
Its asset-free native GPU copy probe checked 371,712 output samples against
the expected nearest source texel: zero mismatches and GL error 0. Exact
source-boundary ties are omitted from that canary. The software reference of
the captured outdoor frame also matches that frame's existing native display
exactly. This stationary frame supplies no evidence of a motion improvement.

The same executable was tested hidden with the flag on and off. With it on,
presentation fell to about 20–23 VBlanks/s, dominated by 31–36 ms in swap; with
it off, the baseline returned to about 60 VBlanks/s (30 logic updates/s).
The flag is therefore disabled and the experiment is not promoted to a normal
playtest. Its private canary, replay and timing CSVs are under
`local-data/reports/native-composition-20261206/`. The exact user-confirmed
ground-fix VPK is preserved privately, separately from later test builds.

## Follow-up: clipped rival, 6 December 2026

The starting bedroom had a separate defect: Barry lost part of his sprite. Sophie confirmed that the fixed-Z-depth build below displays him correctly. This is distinct from the older compositor/readback issues described below.

An opt-in G3 capture from the live bedroom test recorded 28 draws, their vertices/state and 20 decoded textures. The player and rival textures are complete. Replaying the captured draws on Mesa llvmpipe, using either the original or adapted shader, draws Barry correctly; the native G3 framebuffer has the clipping. There are 318 pixels differing by more than two channel values across the 256×384 captured framebuffer. That total includes other differences, not just Barry.

Both character quads have the same native Z and overlap in their transparent margins. The clipped rival region lines up with the player quad's edge. This suggests incorrect depth writes for discarded transparent texels on the native path; it is not evidence that the ROM sprite is incomplete. Disabling culling in the software replay does not change its result. Disabling depth changes room occlusion and is not an acceptable game fix.

Moving the explicit fragment-depth assignment after transparent-coverage rejection did **not** fix the native defect and was removed.

The working adaptation uses two G3 programs. Ordinary Z-buffer batches use fixed raster depth and do not declare a fragment-depth output: their original `gl_FragDepth = gl_FragCoord.z` is redundant. W-buffer batches retain the original explicit depth calculation. The program is selected before setting uniforms for each immediate/deferred batch. Depth testing, depth-write masks, transparent discard and original ordering remain enabled.

Removing the redundant Z output is byte-identical to the original explicit-Z shader in the captured software replay. A later native bedroom capture matches its original-shader replay within two channel values except for six pixels, but that capture preceded Barry's arrival. The direct evidence for the rival fix is Sophie's subsequent confirmation that he renders correctly. Wider scenes, W-buffer transitions and physical hardware still need validation. Whether the discrepancy originates in the Sony compiler or Vita3K remains unresolved.

Local captures and replay output are ignored under `local-data/reports/barry-g3-20261206/`. The opt-in [Dev Menu](DEV-MENU.md) now reaches the bedroom without repeating Rowan/naming.

---

Status as of 5 December 2026. Local Vita3K evidence only. This hasn't been tested on a physical Vita.

## The defect

The intro, Game Freak scene, trainer animation and title showed a stepped black region with a magenta/white edge, usually toward the lower right of the central view. Its size changed between runs of the same frame. Sprites (for example, the Game Freak sparkles) were missing, and alpha blending wasn't applied.

## Matched same-frame capture

`runtime/platform/vita_diagnostics.inc` now records one frame (default 300, selected with `raster-trace.frame`) when both `capture.enabled` and `raster-trace.enabled` exist in `ux0:data/VITAnum`:

- `trace-<frame>-<engine>-cpu-*.rgba`: CPU-rasterized BG0..3, OBJ priority 0..3 and the window/raster texture.
- `trace-<frame>-<engine>-gpu-*.rgba`: the GPU storage of every texture that can be sampled.
- `trace-<frame>-<engine>.json`: run ID, sampler-unit bindings, and every compositor uniform, reconstructed from registers.
- `trace-<frame>-display.rgba`: the final framebuffer of the same frame.
- Optional `raster-probes.enabled` runs the older offscreen probes. Optional `raster-debug.enabled` renders offscreen copies of the compositor that differ only in their returned value. These change GPU state, so the display capture of that frame isn't valid while they're enabled.

`tools/replay_g2_capture.py` renders the captured inputs through the compositor on Mesa llvmpipe and diffs the result against the native framebuffer.

## Findings (frame 300, Game Freak scene)

1. Inputs were correct. The CPU layers were clean (BG3 backdrop, BG2 gem, OBJ0 sparkles), and the GPU storage of every sampled texture was byte-identical to its CPU buffer. The window mask was a uniform 60 (BG2, BG3, OBJ and effects enabled).
2. The reference was correct. Replaying those exact inputs through the adapted original compositor gave a clean image: sparkles present, gem alpha-blended (BLDCNT 0x844, EVA 8, EVB 16), no artifact.
3. Native composition was wrong. The native framebuffer was missing the sparkles and the blend and showed the artifact. An offscreen re-render of the unmodified native program showed a much larger artifact, made of tile-shaped blocks of undefined values. Two debug variants of the same program made the Sony shader compiler fail with "fatal internal error".

The fault was therefore in how the original compositor's structure compiled and executed on the Vita path (Sony compiler output as run by Vita3K). It wasn't in game data, CPU rasterization, texture upload or sampler binding. Whether the undefined values come from the Sony compiler's output or from Vita3K's translation of it isn't established. A physical Vita test would be needed to tell them apart.

## Fix

`runtime/shaders/g2_compositor_vita.glsl` is the same function in straight-line form:

- every layer is sampled once through a constant sampler;
- the four priority steps are unrolled by the generator;
- layer pushes are selects, with no loops, `continue` or inout helpers;
- register fields are extracted with exact power-of-two float arithmetic.

`tools/generate_vita_shaders.py` emits it as native Cg. It refuses to build if the original `g2_fragment.glsl` changes (pinned SHA-256).

## Validation

- `tools/check_vita_compositor.py` compares the original and Vita programs on Mesa across randomized registers and per-texel layer content. Last run: 1,000 draws (1,024,000 pixel cases), 0 mismatches, worst difference 0. Deliberate mutations of the Vita program are detected.
- Native offscreen render of the new program at frame 300 (run `1796509325302225`): matches the reference except for 510 pixels on exact texel boundaries. There the 720/256 scale places a fragment centre exactly between two source texels, and the two rasterizers pick neighbouring texels. No content is missing or invented.
- The full intro/title verification run is recorded below.

## The smaller remaining glitch was in the screenshots

After the fix, untraced runs still showed a smaller stepped region at the lower right in some screenshots (frames 900, 1800, 3600). Frames captured by the matched trace never showed it, even with every GPU wait removed (`raster-trace.light`). All four traced frames (900, 902, 1800, 1802) matched the reference except for texel-boundary pixels.

The difference was the screenshot itself. Untraced screenshots used a single `glReadPixels`, which under Vita3K can return the framebuffer while the composition quad is still being drawn: its second triangle covers the lower right, so it appears partly drawn, as a stepped diagonal. `CaptureBootFrame` now waits for the GPU and reads again.

With that change, an untraced 250-second run (package `ce14fa7e…`) produced clean screenshots at frames 300 (Game Freak), 900 (Pokémon logo with 3D glows), 1800 (trainer/city) and 3600 (title with PRESS START).

Some of the earlier evidence was probably affected by this capture problem too. The original compositor fault is separate and was established independently, by the matched-input comparison and the offscreen re-render.

## Not yet established

- Sophie has now watched the fixed build in a visible Vita3K window. The title, Rowan, naming and first room have been reached; see `PC-TEST-2026-12-05.md` for the later fixes and limits.
- Physical Vita behaviour: Sony compiler output on real hardware, performance and memory.
- Broader overworld scenes, battles and more 3D content. Barry's clipping is fixed in Sophie's PC test; her later video also shows movement around Twinleaf Town. This does not establish complete renderer correctness.
- Whether the old compositor fault came from the Sony compiler or from Vita3K's translation of it.
