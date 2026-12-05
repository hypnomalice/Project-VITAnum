# Rendering investigation: black/magenta corruption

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
- Broader overworld scenes, battles and more 3D content. The starting room and Barry's dialogue now render in the live test.
- Whether the old compositor fault came from the Sony compiler or from Vita3K's translation of it.
