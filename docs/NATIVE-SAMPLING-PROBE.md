# Native texture-sampling isolation

The reported stretching/pixel shifting remains unresolved. This probe changes
no game rendering or presentation settings. It distinguishes a software replay
discrepancy from a defect reproduced in Vita3K.

`g3_sampling_probe.h` creates 24 procedural rectangles, 32..34 pixels in each
dimension, with ascending/reversed UVs and W values 1, 638.637451171875 and
663.328857421875. The latter two come from captured field billboards. The upper
half uses the actual row emitter; the lower half draws constant-texel pixel
controls. A generated texture encodes texel coordinates and a check channel.
No original game art is used.

`vita_g3_sampling.inc` uses the original adapted vertex/fixed-Z programs. It
runs only with QA and `g3-sampling-probe.enabled`, restores GL state and publishes
a completed capture/receipt. No ROM, save or gameplay data are edited.

## Results and scope

The independent rational oracle checks 26,037 covered pixels in each half plus
background, 98,304 pixels total. This tests a GL sampling contract, not DS integer
interpolation; reversed UVs can differ from the separate DS attribute model.

- Software GL, original and adapted interfaces: 128 row pixels differ by one
  texel; all constant-pixel controls pass. Failed geometry/images/reports are
  preserved. The discrepancy occurs in a translated 32-pixel rectangle.
- Native Vita3K: all 98,304 pixels match exactly, GL error zero; 4,734 row and
  156,222 control vertices. The software mismatch is not reproduced natively.
  It is insufficient evidence for a sampler change or widening its bias.
- Native executable:
  `a90b28248047484a660b75a8e939034eb5f1794d8f8c95a4b0caa77702fc39d5`.
  Private evidence: `local-data/reports/sampling-20261206/software-baseline/`,
  `native-v1/` and `native-v1-results.json`.

The owned native probe stopped and restored flags/audio. The copied save stayed
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
The probe did not control or install over the user's visible Outside test.
Static sampling checks do not approve subjective motion.

## Cached hardware reference limits

Cached footage was inspected offline. The DS Lite preview is camera footage at
13 fps and 352×288, insufficient for a source-pixel or 60 Hz motion golden.
The dongle-location video describes a DS capture board and further Vegas
processing. Its cached 60–80 second excerpt includes map selection, Fly and a
short Jubilife field view; its DS picture is fractionally scaled in the video.
These inform appearance but cannot establish a pixel-exact Twinleaf reference.

Displayed edge marking/geometric AA and complete DS visibility/attributes are
still missing. The separate 45/16 presentation scaling effect is unresolved by
this probe.

```sh
CXX=clang++-18 python3 tools/check_g3_sampling_probe_gpu.py --out <new-private-dir>
python tools/check_g3_sampling_probe.py <private-native-dir> --out <private-result.json>
```

The first command currently reports the preserved software failure. The second
passes native v1. Neither is a complete game or retail-motion test.
