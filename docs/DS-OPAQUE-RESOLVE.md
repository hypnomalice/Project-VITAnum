# Auxiliary opaque edge/AA resolve

This is a tested intermediate component, not a displayed visual fix. The game
compositor still consumes the original G3 color. Full DS visibility, geometric
coverage, translucent behavior, fog integration and motion fidelity remain open.

`g3-opaque-resolve.enabled` requires QA, whole-scene rows, metadata, edges and
opaque layers. It creates a separate RGBA8 result after the layer pass and
records matching pass generations. It refuses fogged draw histories because
live edge-fog inputs are not yet available. It does not silently substitute an
unfogged result in the game.

The integer reference is `runtime/platform/g3_opaque_resolve.h`; the native
kernel is `runtime/shaders/g3_resolve.cg`, driven by
`runtime/platform/vita_g3_resolve.inc`. Inputs are already-fogged top/lower RGBA8,
logical RGB6 edge color/coverage, optional edge-fog factors and optional geometric
coverage. Edge RGB is fogged before AA. AA uses `(coverage+1)/32`; transparent
lower pixels retain top RGB while alpha is combined. Unmarked full-coverage
pixels preserve original bytes exactly. Live geometric coverage is not supplied.

## Evidence, 6 December 2026

Private reports: `local-data/reports/opaque-resolve-20261206/`.

- Software fixture: 294,912 pixels across three coverage/fog modes pass.
- Native procedural probe: 294,912 pixels pass the independent integer fixture;
  all five input images match exactly. Tolerance is one RGBA8 step.
- First captured field run was correctly rejected: 29,412 resolve mismatches
  and 15,380 changes outside the captured edges. The CPU edge readback was stale
  after the new GPU pass, rather than representing the resolve's actual input.
- `CaptureG3EdgeResult` now GPU-copies the completed edge texture before CPU
  readback, as already done for layer colors. Preserve the failed run.
- Candidate v2 executable SHA-256:
  `30d06361e9822fcb3e3a8c9b15fb7bbed33c9ea9a4c941b4b3a9260befe189e5`.
- `reference-v2/results.json`: 55 field frames, 5,406,720 pixels, zero resolve
  mismatches, zero changes outside edges and zero independent edge-rule mismatches.
- `game-color-control-v2.json`: all 55 original composed/G3 frames unchanged,
  with exact original polygon, submitted vertex, draw-state and texture inputs.
  This verifies the auxiliary pass did not alter that route, not retail fidelity.
- `native-v2-selected/` preserves detailed ticks 348, 390 and 456.
  `native-v2-resolve-only/` preserves all 55 small input/result sets with SHA
  manifest, avoiding another full geometry copy. Saves remain unchanged.

The opaque-layer strict software geometry comparison still has unresolved
front/lower disagreements; passing this postprocess with native inputs does not
make that geometry comparison pass. See [opaque layers](OPAQUE-GEOMETRY-LAYERS.md).

## Checks

```sh
python3 tools/check_g3_resolve.py --help
python3 tools/check_g3_resolve_guards.py
python3 tools/check_g3_resolve_probe.py <native-probe> --fixture <software-fixture> --out <new-report.json>
python3 tools/check_g3_resolve_capture.py <native-resolve-captures> --help
```

The procedural canary is separately gated by `g3-resolve-probe.enabled`.
Keep this feature opt-in until the missing pipeline pieces are implemented and
the original composition is validated with broader scenes and performance.
