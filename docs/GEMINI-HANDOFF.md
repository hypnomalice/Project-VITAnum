# Project VITAnum — Gemini handoff

Prepared 6 December 2026 for Sophie, after the dark-line investigation. This is
the current local engineering state. Start from this checkout, not GitHub:
substantial runtime work is uncommitted and unpublished. The older
`docs/CLAUDE-HANDOFF.md` contains historical bring-up details; its rendering,
Git and interface status statements are superseded here.

## Read first

- Project: `E:\Documents\ChatGPT\Plugins\Platinum Vita`.
- Repo: https://github.com/hypnomalice/Project-VITAnum.
- Upstream: https://github.com/xgcModding/platinum.
- Objective remains getting the whole game playable on Vita3K without gameplay
  or visual bugs. This has not been achieved. Do not reduce it to booting or
  label it complete because a bounded shader test passes.
- **Do not access the physical Vita**, including queries, FTP/USB, installs or
  extraction. It is occupied by the NieR work. Vita3K testing is authorized.
- Keep work local/offline. **Push only major milestones.** No push or commit
  was made during this final investigation. Never commit ROMs, saves, extracted
  game assets, compiler/firmware modules, caches, profiles, captures or builds.
- Use **two low-priority build jobs**, hidden routine testing, one build at a
  time. Sophie uses the PC. Open a visible game when requested, then leave her
  controls alone. Do not repeatedly ask her to navigate for automatable QA.
- Preserve the original center: **720×540 at x120/y2 on 960×544**, full 256×192
  framing/content. No FOV changes, crop, sprite-only snapping or redrawn scene
  to disguise rendering errors. Original Platinum art, font and touch remain.
- Read `AGENTS.md`. Before any later commit run `tools/check_push.py --index`;
  before any authorized push use the pre-push guard. Do not reset the dirty tree.
- Sophie repeatedly reported sprite stretching/pixel shifting. She explicitly
  wants retail **real DS hardware** behavior as the reference; an emulator or
  offline approximation is not a hardware golden. She has not approved the
  current movement rendering. Do not claim it fixed without suitable evidence.

## Latest completed work and exact limits

### 1. Thin dark strips beside houses and mailboxes

Latest screenshot: `F:\Temp\codex-clipboard-bbd8050f-211b-4071-a112-c9fbf635d4c1.png`.
Two actual shadow draws overlap using translucent polygon ID0 and alpha9/31.
The original GL path blended both. At native upper-screen pixels102/103,80,
grass [46,111,105] became [23,56,53], while a single shadow is [33,79,75].

Implemented **opt-in**, QA-only last-translucent-ID rejection:
`runtime/platform/vita_g3_ids.inc`, `g3-polygon-ids.enabled`.
Low7 stencil bits store ID0..63, sentinel64 after opaque/clear. Z classifies
opaque/partial shader fragments. W requires a no-DEPTH mask, high stencil bit,
two comparisons and reversible low-bit inversion to handle overlaps within a
batch. Alpha-zero/depth-failed fragments do not alter IDs. Full-opacity writes
reset it. Original translucent depth-write setting remains.

Directed native Z/W tests pass **196,608 pixels** including clear/reset. The
old-blending negative control intentionally fails 4,480 pixels per half.
Three exact-input field frames change128/147/179 native pixels; the measured
doubled strip becomes [33,79,75], adjacent single shadow/unshadowed grass stays
unchanged. Geometry, submitted vertices, draw states and decoded textures are
byte-identical to the prior run; field end state matches. No save change.

**Not enabled in Sophie's manual build.** Broader fog, special shadow/toon,
sorting, wireframe, depth rules and performance remain to review. This does not
complete AA or fix the movement report. See
`docs/TRANSLUCENT-POLYGON-IDS.md` for design and evidence.

Latest compiled executable SHA-256:
`48ad1a7a556c2dc5ddb7584b26c71736e012900561fc4242b9b50c17a71a1e04`.
Private VPK: `local-data/reports/polygon-ids-20261206/candidate-v1.vpk`.
Installed only in stopped independent `vita3k-battle`.

Evidence root `local-data/reports/polygon-ids-20261206/`:

- `native-v1/`, `native-v1-result.json`: actual native commands, both RGBA
  captures, GLerror0, independent model passes.
- `control-v1/`, `control-v1-result.json`: expected negative-control failure.
  Do not turn this into a passing check by weakening its oracle.
- `field-v1-selected/`: ticks348/390/456, original sources, native/display data,
  `field-start.png`, seed/run/end-state; saved hash unchanged.
- `field-v1-comparison.json`: exact inputs and measured pixel changes.
- Private analysis `local-data/analyze-id-field.py` produced that comparison.
- Original cause analysis:
  `opaque-resolve-20261206/dark-line-pixels-first.json` and
  `tools/inspect_g3_pixel.py`. Its ideal triangle sampling can list both
  triangles at a diagonal; that alone is not two native blends.

### 2. Slow manual test / scanline performance

Sophie asked if the slow test was intentional. **No**: target is 30 original
game updates /60 display frames per second. The prior visible test had no
slowdown/replay/tracing flags, but experimental whole-scene scanlines were slow.

Private `outside-performance-20261206/` contains actual timed hidden runs:

| Run | Display / game rate | Finding |
|---|---|---|
| `direct-v1` | ~45–49 /~23 | Experimental rows cost significant CPU time |
| `native-v1` | ~21–23 /~11 | Native-composition route was slower here |
| `native-no-display-wait-v1` | ~22 /~11 | Removing display wait did not help |
| `direct-no-rows-v1` | ~60 /30 | Old triangle path sustains target in this test |
| `direct-common-attributes-v1` | ~60 /30 | Current byte-preserving rows optimization reaches target in this bounded route |

The optimization in `g3_scanline_vertices.h::Vitanum_ScanlineMix` skips redundant
perspective divisions for equal normal/positive-zero attributes under bounded
weights. Unequal attrs, signed zero, subnormals, nonfinite/extrapolated unsafe
cases use the prior expression. 200,000 byte-exact comparisons pass, as do the
scanline UV/depth/W/winding/batch checks. Three captured native field frames
also retain exact submitted vertices. Current settled direct logic ~10–11ms,
composition ~7.8ms/display. This is a hidden isolated measurement, not foreground
audio or all-game performance approval; IDs/auxiliary passes were disabled.

Do not promote native composition or disable pacing to hide the slowdown.
One older direct run ended one tile apart, so do not describe all five runs as
pixel-identical matched scene inputs. Current optimized run ends411,110,886.
No updated visible performance test was opened for Sophie.

### 3. Auxiliary opaque edge/AA resolve

Completed a separate integer resolve component. **It is not displayed.**
Original G2/game composition still uses original G3 color. See
`docs/DS-OPAQUE-RESOLVE.md` and `docs/OPAQUE-GEOMETRY-LAYERS.md`.

- Integer reference `g3_opaque_resolve.h`, native `g3_resolve.cg`, driver
  `vita_g3_resolve.inc`. Handles RGB6/alpha5 edge AA, edge-fog-before-AA, optional
  coverage, transparent lower behavior, unchanged bytes outside coverage.
- Native synthetic294,912 pixels pass; actual55 field frames /5,406,720 pixels
  pass resolve and independent edge rules; no changes outside edges.
- Original55 composed/G3 frames remained byte-identical with exact inputs.
- Actual live geometric coverage is not supplied. Fogged histories decline
  rather than emit incorrect unfogged results. Full visibility and translucent
  resolve remain unfinished. Do not enable in original compositor yet.
- Initial native capture failed29,412 pixels because edge CPU readback was
  stale after the new GPU pass. `CaptureG3EdgeResult` now GPU-copies completed
  edge texture before readback. Failure evidence retained, corrected v2 passes.
- Private `opaque-resolve-20261206/native-v2-selected` has3 detailed frames;
  `native-v2-resolve-only` has all55 smaller input/results plus SHA manifest;
  `reference-v2/results.json`, `game-color-control-v2.json` hold results.
- Previous executable30d06361e9822fcb3e3a8c9b15fb7bbed33c9ea9a4c941b4b3a9260befe189e5.

Opaque-layer strict CPU geometry comparison still disagrees: first-frame
233 front +177 lower pixels. Native postprocess success with native inputs does
not fix that. Native varying-W/crossing-depth layer canaries pass589,824 checks;
the Outside55-frame fixture contains no W draws. Broader W scenes are needed.

## Architecture and rendering pitfalls

This is a native ARMv7 port of the portable game/SDK, not an NDS emulator.
The game uses **VitaGL**. Vita3K's Vulkan backend emulates the Vita GPU; do not
confuse that backend with the game's API. Existing private profiles already
contain the shader compiler dependency and boot successfully. Keep proprietary
modules private; do not package or fetch another unnecessarily.

Owning files:

- `tools/generate_frontend_build.py`, `generate_vita_shaders.py`,
  `generate_g3_handler_build.py`, `generate_g3_trace_build.py`: native generation.
  Edit owning source/generators, not only build-cache generated copies.
- `runtime/platform/vita_frontend.inc`: presentation, pacing, touch, G3 target.
- `g3_scanlines.h`, `g3_scanline_vertices.h`, `g3_projection.h`: whole-scene DS
  coverage/projection experiment. Projection integer; attributes still floating.
- `g3_attribute_interpolation.h`: offline-only DS arithmetic investigation;
  not promoted into the game shader. Captured ascending-UV rectangles had no
  texel-address disagreements; directed reversed UV can differ. Actual faulty
  flipped NPC pose has not been established as a hardware-matched golden.
- `vita_g3_metadata.inc`, `vita_g3_edges.inc`, `vita_g3_layers.inc`,
  `vita_g3_resolve.inc`: auxiliary pipeline; separate targets, not displayed.
- Include order: metadata → edges → IDs → layers → resolve → sampling → trace.
- `g3_matrix.h`, `tools/adapt_g3_matrices.py`: opt-in matrix experiment, not an
  approved motion fix. No sprite-only alignment in current generation.
- `presentation_sampling.h`, `vita_native_composition.inc`: optional native
  scale path. Final45/16 nearest scale changes pixel width with phase; area
  scaling is a QA option, not a user-approved cure for the motion artifacts.
- `g3_trace_api.h`, `vita_g3_trace.inc`: source/draw/texture/native/display capture.

Preserve established corrections:

1. Normal Z shader **must not output gl_FragDepth**. W keeps explicit depth.
   Removing fixed-Z correction brought Barry's clipping back previously.
2. Orphan each actual VBO batch with glBufferData. Prior reused streaming buffer
   caused building flicker; the user confirmed flicker stopped after correction.
3. Default opaque raster tolerance1/256px with maxmiter1/16 fixed ground gaps;
   user confirmed ground squares gone. It is disabled when rows own coverage.
4. G3 framebuffer store/load TRUE. Keep correct retention/texture lifetimes.
5. SDK register aliases are real shared contiguous storage; edge/fog/toon table
   copies broke with independent portable globals. Generated register banks fix it.
6. Overlay unload is idempotent; this corrected the stairs crash.
7. Whole-scene rows, metadata, edges, layers, resolve, matrix and area options are
   experiments. Do not silently turn them all on for a normal user test.

No suitable pixel-exact retail hardware capture is available. Cached reference
footage under `local-data/retail-reference` includes a low-resolution13fps DS
camera sample and a scaled/edited capture-board claim, different scene. Useful
context, not a hardware golden. `local-data/hardware-reference/GPU3D.cpp` is
cached primary research source; no GPL renderer was copied into this port.

## Actual gameplay and interface state

User confirmed title → New Game/Rowan; Poké Ball tap; original touch keyboard;
Instant text progression after a freeze fix; bedroom shortcut; clipping fixed;
building flicker fixed; ground squares fixed. Motion/stretching remains open.

Isolated story QA reached starter selection, won the original first Barry
battle, returned to mother, saved and Continued populated party. No lab,
Pokédex, gyms, full story, ending or postgame is validated. QA encounter
fixtures are unsaved tests, not story progression.

Accepted UX:

- Fixed original center as above; original art/fonts/touch.
- Battle commands in side columns. Fight replaces them with four move cards,
  leaving original battle visible. Bag/Pokémon replace center while open.
- Overworld: hold an undecided button for original interactive Pokétch overlay;
  release dismisses. Binding and configurable column content remain undecided.
- Earlier diagonal mockups were exploration. Sophie later discarded her draft,
  liked variants2/3 and deferred design iteration. Do not claim artwork final.
- First run after Start offers Text Speed Normal/Slow/Fast/Instant plus three
  Placeholder settings. Instant now advances through pages. Preserve options.
- Dev Menu: quick/Continue; **Outside is second direct item**; New start opens
  Bedroom/Outside/Back; Start normally. Fresh shortcut sets LUCAS/BARRY and
  original initialization in RAM; does not overwrite a save. qa-start1=Outside.

Implemented controls:

- `battle_controls.*`, `battle_view.c`/`vita_battle_view.inc`: original-resource
  command/move/target/yes-no routing, centered Bag/party, several native fixtures.
- `bag_controls.*`, `vita_bag_adapter.inc`: eight pockets and return ownership.
- `menu_controls.*`, `vita_menu_art.inc`, `vita_party_adapter.inc`,
  `vita_summary_adapter.inc`: field party/Summary center+side controls.
  Shared2..14 card model, touch/PAD, drag-cancel/held-input/return guards.
- Field party evidence is **one Turtwig**, Info/Memo/Skills/Moves/details,
  Tackle/Withdraw reorder then restore, held touch90 opens once, held A90
  context once, cancel/back exact field state and Bag still works afterward.
- Multi-member/fainted/Egg, switching/items/targets, ribbons/contests, restricted
  callers, field moves and mic remain incomplete or untested.
- All25 Pokétch apps inventoried; held implementation/broad touch ownership,
  Pokédex, PC, map/trainer card, Underground, cooking, seals, Frontier, recorder,
  activities and communication remain open. Do not substitute empty stubs.

Primary docs: `FULL-GAME-QA.md`, `BOTTOM-SCREEN-IMPLEMENTATION-PLAN.md`,
`BOTTOM-SCREEN-CHECKLIST.md`, `BATTLE-CONTROLS.md`, `FIELD-BAG-CONTROLS.md`,
`FIELD-PARTY-CONTROLS.md`, `RENDERING-MOVEMENT-INPUT-AUDIT.md`,
`RENDERING-INVESTIGATION.md`, `GAMEPLAY-2026-12-06.md`, `DEV-MENU.md`.

## Git, data and save safety

Current main HEAD4947670b85f7a80c7bea990a2e73e48e288eaa9a.
Engine HEAD4c16eec561f28e61df264cf1a78f15e2c25cb945.
libntr HEAD6bee622411de6d998474f8193bbdcbcc0d14d768.
These are local refs, not a fresh remote audit. Working tree is substantially
dirty with modified tracked files and many untracked source/docs/checkers.
Do not assume untracked files are disposable. No cleanup/reset/rebase was done.
Engine changes are also represented in canonical patches; new field menus
belong in `patches/engine-vita-field-menus.patch` targeting the three appfiles.

Private dump: `G:\Games\Platinum\Pokemon - Platinum Version (Europe).nds`.
Europe English revision10, CPUE,134217728bytes; SHA-256:
`7f703c7911864a6a99e63339c6bb7f7a32aabd5fb7d56a902a949a2d8bfccba4`.
Hash is a compatibility gate, not proof of legal ownership. Player supplies it.

Populated512KiB save hash:
`0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
Story state map414 x6/z10 facing1, LUCAS money3500, Turtwig387 lv6 HP22 EXP204,
Tackle33 PP35, Withdraw110 PP40. Verified story and battle save hashes match at
handoff. QA Outside test has empty party/money3000 in RAM; not the story save.

Profiles below each own mutable data; do not merge their saves/config/caches:

| Folder under local-data | Purpose / installed state |
|---|---|
| `vita3k` | User-confirmed original ground-fix baseline; untouched here |
| `vita3k-story` | Populated early-story checkpoint; preserve |
| `vita3k-battle` | Independent automated fixture/capture profile; latest48ad... |
| `vita3k-motion-playtest` | User manual visible test; a7bfa... below, not replaced |
| `vita3k-qa` | Earlier isolated QA; inspect before choosing it |

Manual executable SHA:
`a7bfa737e2b58e458c809f029120d36b9013abc19cb09f3f293cf3702fe6e764`.
Its flags have QA/dev/Outside/rows; no slowdown/replay/aux/matrix/native-scale.
It was genuinely slower than normal target. Backup before that install is
`local-data/reports/sampling-20261206/visible-test-before/`.
All owned Vita3K tests are stopped at handoff. No visible window was reopened.
If a process later exists, inspect exact executable path and ownership first.
An unelevated Get-Process may fail to show an elevated Vita3K process.

## Build and test commands

Ubuntu WSL cache `/tmp/vitanum-boot-oizzpg7h` is the active build tree. Native
files/tools/patches checksum-rsync there; engine game_start/autosave/battle/Bag
and three party/Summary sources are explicitly copied by the helper.
SDK `/home/sophie/.cache/nier-vita/agent-standard-2026.08/vitasdk`.

From project PowerShell:

```powershell
wsl.exe -d Ubuntu -- bash '/mnt/e/Documents/ChatGPT/Plugins/Platinum Vita/local-data/dev-menu-build.sh'
```

Do not edit a running build helper. It uses nice19/ionice3/cmake parallel2 and
writes `build-runtime/dev-menu-build.log`. Latest build passed; warnings about
32-bit enums in existing third-party archive objects remain, checker validated
the original game ABI. No claim that those warnings prove harmless everywhere.

In WSL cache, set VITASDK then:

```sh
python3 tools/check_vita_build.py --build-dir build-runtime --boot --sdk --game-support --renderer
```

Latest: verified1019 game sources and18 ARM archives, linked native boot.
VPK is exactly `eboot.bin` and `sce_sys/param.sfo`.
Build output Windows path:
`\\wsl.localhost\Ubuntu\tmp\vitanum-boot-oizzpg7h\build-runtime\vitanum-boot.vpk`.
Preserve versioned private candidate before another build overwrites it.
Fresh-build instructions are in README/PORTING/DEPENDENCIES; prefer current
cache now rather than rerunning network setup or mass submodule changes.

Install only a stopped independent profile:

```powershell
py tools/prepare_qa_profile.py --source local-data/vita3k-story --out local-data/vita3k-battle --vpk <private-candidate.vpk>
powershell -NoProfile -ExecutionPolicy Bypass -File tools/run_qa_test.ps1 -Profile local-data/vita3k-battle -TimeoutSeconds 900
```

Prepare rejects live profile, verifies code-only package, preserves independent
mutable data and writes profile.json with hashes. QA runner is bounded, hidden,
BelowNormal, guards exact PID/path. Verify settings before each new test.

Native SDK control, not window automation:

```powershell
py tools/qa_control.py --profile local-data/vita3k-battle state --out local-data/reports/<new>/state.json
py tools/qa_control.py --profile local-data/vita3k-battle input --mask 0x1 --frames 2
py tools/qa_control.py --profile local-data/vita3k-battle display-touch 900 120 --frames 6
py tools/qa_control.py --profile local-data/vita3k-battle capture --out local-data/reports/<new>/screen.png
py tools/qa_control.py --profile local-data/vita3k-battle menu-state
py tools/qa_control.py --profile local-data/vita3k-battle bag-state
py tools/qa_control.py --profile local-data/vita3k-battle battle-state
py tools/qa_control.py --profile local-data/vita3k-battle fixture-battle --scenario wild
```

DS masks A1/B2/X0x400/Up0x40/Down0x80/Left0x20/Right0x10. Private PC mapping
X=DS A, Enter=Start. `wait 30` uses positional frames, not --frames. Input
automatically releases6neutral ticks. State requests are consumed only by idle
field; menus can leave them pending, which is not proof of a freeze. Never send
input or wait during an armed movement replay; that overrides replay. Read-only
state after replay is okay. qa-start0Continue/1Outside/2Newstart/3normal title.

Flags/data live at each profile's `pref/ux0/data/VITAnum`. QA fixtures require
QA plus their explicit flags and autosave off. Startup flags require restart;
render-slowdown.txt is live-read and accepts1/2/4/8/16. Removing it restores x1.
Movement replay seed0x56495441 is applied after InitRNG only for armed QA fresh
starts; receipt movement-replay-seed.json. Do not apply it to normal user game.

Private helpers restore prior flags/config/audio/save hash and stop their own
process in finally. They reject overwriting old report directories:

- `run-sampling-probe.ps1 -Probe sampling|resolve|id -Destination <new>`;
  -Control only for id negative control.
- `run-opaque-layers.ps1 -Mode nearest -Destination <new> -CaptureTicks '348,390,456'`;
  optional -Resolve / -PolygonIDs / -DisplayOnly. Aux tracing is deliberately
  slow; do not use it as a performance test. Full walk still captures55 frames
  in mutable profile; selected mode copies only3 detail sets into evidence.
- `profile-outside.ps1 -Mode direct|native -Destination <new>`;
  optional -NoRows / -NoDisplayWait. Clears trace/capture/aux/probe/slowdown flags.

Focused checker examples, WSL for compiler-dependent ones:

```sh
python3 tools/check_g3_common_attributes.py
python3 tools/check_g3_scanline_vertices.py
python3 tools/check_g3_resolve_guards.py
python3 tools/check_g3_id_probe.py <native-id-probe> --out <new-result.json>
python3 tools/check_menu_controls.py
python3 tools/check_field_menu_patch.py
```

Latest first three checks pass. ID probe and VPK/ABI check pass as above.
Windows `git diff --check --ignore-submodules=all` and scoped engine diff-check
pass. Avoid whole-tree WSL git diff across9p: one such read hung previously.
Avoid unnecessary broad repeat tests after a bounded change; preserve failures.

## Storage and evidence hygiene

At final inspection E: has only~1.2GB free; G:~14.8GB. Avoid another full600MB
geometry copy. Do not delete profiles, saves, unknown untracked source or inputs.
Finished `display-phase-20261206` and `clipped-polygons-20261206` report folders
were SHA-verified moved to `G:\Project VITAnum QA\2026-12-06\` and old E: paths
are junctions. Manifests live beside G: copies. Keep those links usable in WSL.
Any further archive should preserve every hash and verify links before cleanup.
qa_control output must stay project-local; do not move mutable QA profiles.

All native runners restored flags/audio and save hash. Final `vita3k-battle`
restored flags include qa/dev/capture/profile/qa-battle-fixture (pre-existing),
not ID/row/probe/replay/aux flags. Flags are not proof a process is live.

## Recommended next work

1. Reconfirm stopped processes and local dirty tree; preserve the story save
   and private candidate. Read the two newest renderer docs linked above.
2. Review/promote the tested ID overlap correction only after broader scene,
   alpha/fog/depth and performance checks. Show Sophie a direct-composition,
   normal-speed Outside build when requested; do not silently replace her
   manual executable or report complete visual success from the kernel probe.
3. Continue the sprite stretching/pixel-shifting investigation with frame/input
   alignment and actual faulty NPC pose. Obtain a suitable real-hardware match
   if feasible. Track scene/sprite together; rejected sprite-only snapping made
   the NPC appear to lag independently. Do not reintroduce it.
4. Complete strict geometry/lower-layer visibility, geometric AA, proper fog/
   translucency and compositor integration before calling the DS row pipeline
   complete. Auxiliary integer passes alone are insufficient. Keep performance
   measurable; current simple rows direct route hits target, aux native route
   did not. Audio and broad scenes remain unverified.
5. Continue full-game/bottom-screen coverage with populated party/Bag, nested
   returns, held inputs and real story progression; update FULL-GAME-QA with
   evidence and limitations. Preserve all required touch functionality.

Do not push or publish this handoff state as a release. It is a useful native
early-game port with reproducible diagnostics, substantial uncommitted work,
and unresolved visual/gameplay scope. Sophie requested this handoff for Gemini
after the current bounded work; no unattended runner remains active.
