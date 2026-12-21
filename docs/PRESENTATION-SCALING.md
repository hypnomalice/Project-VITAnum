# Final display scaling investigation

The reported sprite stretching/pixel shifting is **not confirmed fixed**. This
investigation distinguishes the source rasterizer from final display scaling.
It introduces an opt-in QA comparison, not a new default or a claim that all
remaining motion defects are expected scaling behavior.

## Measured phase effect

The center remains exactly 720×540 at x120/y2. A 256×192 DS image therefore
scales by 45/16. Nearest presentation gives each source pixel either two or
three output pixels along each axis. As a source sprite moves, that allocation
can change even when its DS pixel pattern is stable.

`tools/inspect_presentation_phase.py` reads existing isolated software replays
of actual captured native draw inputs. After integer translation alignment,
the 26-frame 34×33 quad group has one source sprite pattern, but **14 different
nearest-scaled patterns**, including visible bounding widths of 61 and 62
pixels. An integer 3× control has one pattern. The three-frame 33×33 group has
one source pattern and three nearest-scaled patterns. The control is diagnostic;
it does not propose resizing or moving the center.

These measurements establish a separate scaling effect. They do not establish
that every reported stretch, pose change, lag, or scene distortion has this
cause. The input is an isolated replay, not a retail-hardware golden or a
complete native final-image motion comparison.

Private evidence: `local-data/reports/display-phase-20261206/results.json` and
the adjacent contact sheets.

## Optional area comparison

`native-area-scaling.enabled`, honored only with the native QA harness enabled,
selects this startup mode:

1. Compose the original selected DS screen at 256×192, including its original
   layer priorities, windows, scroll, blending and brightness.
2. Scale that completed color image into the unchanged fixed center.
3. For each output pixel, average the colors of the at-most-four source cells
   overlapped by its rectangular footprint.
4. Draw battle side columns afterward through their existing path.

Only source-cell boundaries blend. This introduces intermediate colors there;
it is a visual tradeoff that needs review, not a DS rasterizer correction.
It does not move or snap sprites, change the camera, alter game data, or change
touch coordinates. It cannot repair incorrect source geometry or textures.
The existing `native-composition.enabled` comparison continues to use nearest
presentation when the new flag is absent. With both flags absent, the normal
direct compositor remains selected.

The actual canonical shader is `runtime/shaders/presentation_vita.glsl`.
`generate_vita_shaders.py` embeds its Cg adaptation in the Vita executable.
`presentation_sampling.h` supplies an independently expressed integer-area
reference used by the native canary and software check.

## Validation

- Software GL: **24 draws / 4,983,558 pixels**, gradients, single-pixel checkers,
  random RGBA, two source sizes, native/integer/fractional scales, and a viewport
  offset. The shader agrees with the exact-area reference within one channel
  unit. Its disabled branch is byte-identical to the previous nearest shader
  in those software tests.
- ARM build: 1,019 game sources, original enum/char ABI, 18 ARM archives and
  code-only VPK inspection pass. Existing mixed-enum linker warnings remain;
  the build check verifies the game-facing enum ABI separately.
- Native Vita3K executable:
  `ab0808ab9656f0f8b88ffc9de74ec577c7d8a7c8dca96ee0b1e25ea403f93874`.
  The area canary checks **388,800/388,800 pixels**, with zero mismatches beyond
  one channel unit and zero GL errors. Its nearest canary checks 371,712
  non-boundary pixels, also with zero mismatches/GL errors. The native nearest
  canary deliberately excludes exact sampler ties; it is not an all-pixel
  native byte-equivalence claim.
- The native probe ran muted in the independent, bounded battle QA profile.
  It has stopped, and its temporary flags/audio setting were restored. The
  copied save remains SHA-256
  `0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
- The separate interactive motion profile continues to run executable
  `3cf579d037b72c27731fa8be2a79f493b6dbf76cb5fbe784b7325d494f6beaba`.
  It was not installed, controlled or closed during these checks.

Native evidence and the code-only candidate VPK are private under
`local-data/reports/display-phase-20261206/native/`.

At that checkpoint, full-scene comparison and moving shared-scene/NPC review
were still required. The following section records the subsequent full-scene
checks and their remaining limits. No physical Vita, commit, push, or ROM
distribution was used.

## Full-scene comparison and independent presentation control

The initial `ab0808...` executable completed paired Outside walks. All 55
geometry screens / 27,263 original polygons / 2,681,220 submitted vertices have
identical source inputs, decoded textures, draw state and native G3 color.
Seven captured G2 register/layer-input frames also match. Both walks end at map
411, x110/z886, facing left; all final-color differences stay inside the fixed
center.

Replaying those seven area frames through the **original** compositor at DS
resolution, then the exact-area reference, gives zero pixels differing by more
than two RGB channel units in each final display. The nearest controls initially
have 2,318–2,551 raw pixel differences from the exact rational center convention.
Every such pixel is an exact source-cell boundary and matches a legal adjacent
source color. No unexplained differences remain; this is not native byte
equivalence at sampler ties.

The review clip `native-scaling-comparison.mp4` uses those actual paired native
images at 30 geometry frames/s, repeated three times. It is not a wall-clock
performance/audio recording. Both 720×540 views are copied without resizing;
the clip adds labels and a gap. H.264 uses lossless YUV444 encoding, although
RGB/YUV conversion can round colors. The adjacent PNG avoids that conversion.

An additional run without pre-composition readbacks exposed a test limitation:
matching player inputs did not control the NPC's random facing. It also exposed
that the older display-only filenames used the next input tick while geometry
filenames used the previous boundary. That unseeded control is retained as a
diagnostic and is not counted as a pass.

Executable
`623135bc3112958c8787e8d7cb7c95cfe3190c8110d588b71a853da5e1bbfe48`
adds QA-only RNG seeding after the original final new-save `InitRNG` and records
explicit render/input/source clocks. `check_dev_replay.py` executes the actual
new-save exit hook under Vita and desktop guards: normal/unarmed/desktop RNG
remains unchanged; only armed Vita QA seeds both original generators. The
pristine-source patch application and replay input timing also pass.

Four native seeded runs then completed: full traced nearest/area walks plus a
separate display-only control for each. All record seed `0x56495441` at replay
tick 6, at the new-save exit. The full pair again has exact source/G3 agreement
across 55 frames / 27,263 polygons and seven G2 input snapshots. For **each mode**,
all 55 geometry screens are byte-identical without pre-composition readbacks;
all 109 presentation clocks match, and all 54 intermediate refreshes retain the
preceding scene. The display controls have geometry/layer/metadata/edge tracing
disabled and read the display only after composition.

All owned QA processes have stopped, temporary flags/audio settings are restored,
and the copied save hash remains unchanged. The separate interactive window
continues to run its original `3cf579...` executable.

Private reports include `seeded-full-scene-comparison.json`,
`original-g2-comparisons.json`, `nearest-readback-control.json` and
`area-readback-control.json`. Full-scene calculation and the readback control
are now checked for this route. Shared-scene motion preference, retail fidelity,
broader scenes and performance/audio remain open; the optional mode stays off
by default.

## Reproduction

```sh
python3 tools/check_presentation_sampling.py
python3 tools/check_dev_replay.py
python3 tools/check_presentation_capture.py <private-nearest-walk> <private-area-walk> \
  --out <private-comparison.json>
python3 tools/check_presentation_refreshes.py <private-traced-walk> <private-display-control> \
  --out <private-control.json>
python tools/inspect_presentation_phase.py <private-sprite-replay-results.json> \
  --out <private-report-directory>
```

The image inspection tool requires Pillow. The software shader check requires
a host C++17 compiler plus EGL/OpenGL (llvmpipe); it does not require Pillow.
