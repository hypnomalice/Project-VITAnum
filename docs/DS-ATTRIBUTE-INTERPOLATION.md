# DS texture interpolation investigation

The new integer attribute model is an **offline reference only**. It is not
connected to native rendering, and it is not a fix for the reported sprite
stretching or pixel shifting.

`runtime/platform/g3_attribute_interpolation.h` independently expresses the
reduced perspective factors described in the public
[melonDS hardware research](https://github.com/melonDS-emu/melonDS/blob/master/src/GPU3D_Soft.h).
The research describes hardware tests while acknowledging that its theory may
not describe every hardware case. No upstream renderer implementation is copied
into this project. Our existing hardware span dataset validates edge coverage;
it does not validate textured polygon attributes.

The model uses 8-bit X and 9-bit Y factors, the conditional equal-W linear
shortcut, common nibble-based W normalization, signed floor interpolation, and
signed 16-bit/four-fractional-bit texel addressing. It does not yet model the
complete edge-attribute offset, clipping, depth, colors, visibility, or AA.

## Actual captured character inputs

The 55-frame Outside sequence in the private
`local-data/reports/ds-edge-evaluation-20261206/native-enabled` directory has
27,263 original polygons. The new inspection tool identifies 88 fully visible,
axis-aligned, equal-W PLTT16 rectangles with separable, exactly representable
UV endpoints. It rejects fractional host projection rather than silently
rounding a different renderer onto the DS grid.

For those rectangles, 5,836 X/Y sample comparisons produce **zero texel-address
differences** between ideal rational interpolation and the integer model. This
is a comparison of isolated interpolation rules, not of final native pixels.
It is enough to reject the claim that merely replacing the factors would fix
this recorded walk. Other poses and nonrectangular geometry remain untested.

The recorded NPC at texture offset 146480 has equal clip W 2,615,859, normalized
to 10,218. Its width alternates between 33 and 34 DS pixels and its height is 33.
Its captured S range is ascending 0..512 and its T range is ascending 0..512
when ordered from screen top to bottom. Replacing all four W values with a
different common scale cannot change their relative floating perspective
weights. For these full power-of-two UV ranges, nested integer floors also
cancel at the nearest-texel step.

A directed reversed-UV example does distinguish the rules: at position 16 of a
34-pixel span, with normalized W 10,218 and S 512..0, the integer model selects
texel 17 while ideal interpolation selects 16. This warrants a separate flipped
pose capture; it does not establish that this case explains Sophie's report.

## Checks and next boundary

```sh
python3 tools/check_g3_attribute_interpolation.py
python3 tools/inspect_g3_attribute_sampling.py <private-native-capture-dir> \
  --out <private-report.json>
```

The host checker passes 73,950 rational cases, 131,073 signed-address cases,
2,000 W-normalization vectors, and directed ascending/reversed UV comparisons.
These are arithmetic/model checks, not independent hardware image validation.
The private capture report is
`local-data/reports/ds-attributes-20261206/captured-rectangles.json`.

The separate interactive Outside test continues to use executable
`3cf579d037b72c27731fa8be2a79f493b6dbf76cb5fbe784b7325d494f6beaba`
with the whole-scene row prototype. Its visible motion is still awaiting user
review. No live executable, save, camera, central viewport or presentation
filter was changed during this offline investigation.

## Opposite-direction capture

A further isolated native run used the final field-Bag executable
`b9ab6cad73b6b011f89d9916667b2363857c88fb105cac8c224bb359c1c5d614`,
the same QA seed, and right input instead of left. Its completed capture has
55 geometry frames / 26,608 original polygons. All 55 eligible character
rectangles have a 33×33 projected size, ascending S/T 0..512 and normalized
W 10,613. The 3,630 axis samples again have zero texel-address differences
between the two isolated arithmetic models.

Changing walking direction did **not** produce a reversed-UV rectangle in this
sample. It therefore does not validate the directed reversed-UV case or rule
that case out for other game content. Neither the model comparison nor the
completed capture establishes that the reported stretching is fixed.

The final display capture completed, but the Windows Python launcher failed
when the wrapper requested the final read-only field snapshot. The wrapper's
`finally` stopped only its owned QA process and restored its flags/audio. The
completed trace files were preserved afterward; no final field position is
claimed for this run. The copied save retains its prior SHA-256
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
Evidence is private under `local-data/reports/ds-attributes-20261206/walk-right/`
and `flipped-rectangles.json`; the latter filename identifies the attempted
experiment, not a claim that mirrored geometry was captured.
