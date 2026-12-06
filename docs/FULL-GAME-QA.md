# Full-game Vita3K compatibility

Active objective: get the game playable entirely on Vita3K with no gameplay or
visual bugs. The objective is not complete. Linking the game and reaching
Twinleaf are not full-game validation.

## Test isolation

The user-confirmed ground-fix build stays in `local-data/vita3k`. The independent
`local-data/vita3k-qa` profile owns its executable, settings, extracted assets,
saves, logs and caches. Immutable firmware/compiler/ROM inputs may be hard links.
No mutable player data is shared. Do not install QA candidates over the manual
baseline during automated testing.

`tools/prepare_qa_profile.py --vpk <code-only-vpk>` prepares or updates this
independent profile and rejects installation while its process is live.
`tools/run_qa_test.ps1` starts a bounded hidden test at low priority. The native
QA harness is opt-in through `qa.enabled`; `qa-start.txt` selects the existing
Dev Menu entry (0 quick/Continue, 1 Outside, 2 New start, 3 normal title).

The runner accepts `-Profile local-data/vita3k-story` for a separate story test
and a 10–1,800 second deadline. Emulator log level 6 suppresses repetitive host
file-poll messages; native `boot.log`, assertions and renderer timings remain
available. This log change did not improve measured frame rate.

`tools/qa_control.py` sends original PAD/stylus input through native SDK polling,
requests actual renderer captures, and reads snapshots from the original idle
field loop. It does not automate host windows or edit game state to fabricate
progress. A separately gated unsaved encounter fixture is described below;
fixture outcomes must not be recorded as story progression. Examples:

```powershell
python tools/qa_control.py input --mask 0x400 --frames 2
python tools/qa_control.py input --mask 0x80 --frames 2
python tools/qa_control.py touch 128 96
python tools/qa_control.py capture --out local-data/reports/qa/menu.png
python tools/qa_control.py state --out local-data/reports/qa/state.json
```

These examples use the original DS masks: X=0x400, A=1, B=2, Up=0x40,
Down=0x80, Left=0x20, Right=0x10. Touch coordinates are original DS coordinates;
this alone does not verify the Vita display-coordinate adapter. Captures require
`capture.enabled`. No input/capture/state request is accepted from a stopped or
unisolated QA profile.

## Required evidence

| Area | Current evidence | Still required |
|---|---|---|
| New game | User confirmed Rowan, ball touch, keyboard and Instant dialogue | Repeat the complete normal route in final integration |
| Opening/title | Title reached; movie-to-title shortcut used during bring-up | Recheck the complete opening and its earlier slowdown |
| Early field | Original bedroom, stairs, mother, town, both rival-house floors and Route 201 story events tested in isolated QA | Broader transitions, collision and progression coverage |
| Rendering | Building flicker and ground squares user-confirmed fixed | NPC shifting/stretching unresolved; motion/occlusion across field and battle |
| Save/reload | Empty-party location/facing roundtrips and exact populated-party roundtrip verified | Populated Bag/PC, later progression, interrupted save and broader recovery |
| First battle | Original starter selection, first trainer win, level-up and house return tested; separate unsaved fixtures tested four populated move cards, single/group/ally targets and learning/replacement/decline | Fainted targets, special/forced states, broader move behavior and visual/audio fidelity |
| Core menus | Battle Bag pocket/back and battle party Summary/moves/back; field Bag pockets and one-member field party/Summary page/details/reorder/return touch flows tested | Populated battle item/target, multi-member switches, field items/restricted callers; Pokédex, trainer card, map, PC and broader nested returns |
| Field Pokétch | Inventory of all 25 original implementations | Held watch presentation, all available apps and gesture/input ownership |
| Long progression | Unverified | Story, gyms, travel/field moves, evolution, gifts, elite battles, ending and postgame |
| Activities | Source inventory only | Underground, contests, cooking, seals, editors, Frontier, recorder and minigames |
| Communication | Disconnected native startup only | Local/wireless/online interfaces and supported service behavior |
| Platform/runtime | Native boot, normal 30 Hz logic observed in field | Repeated load/menu/battle/save cycles, clean exit, memory and performance |
| Audio | Music plays; earlier stuttering was reported | Foreground music/effect timing and transitions across game modes |

The later [clipped-boundary rendering check](CLIPPED-POLYGONS.md) verifies a
specific correction in the experimental DS row path, including an independent
native display control and normal-renderer Continue/battle/return smoke test.
It does not close the reported sprite-motion issue or the full rendering row.

The [auxiliary opaque-layer implementation](OPAQUE-GEOMETRY-LAYERS.md) is the
next unfinished AA component. Native synthetic Z/W and crossing-depth canaries
pass; the strict captured-scene comparison remains unresolved. No visual fix or
new story progression is claimed from that experiment.

The [auxiliary opaque edge/AA resolve](DS-OPAQUE-RESOLVE.md) additionally passes
native procedural and 55-frame field-input checks. It is not displayed and does
not close the strict geometry comparison or the user's motion/rendering report.

Use [the bottom-screen plan](BOTTOM-SCREEN-IMPLEMENTATION-PLAN.md) and
[inventory](BOTTOM-SCREEN-CHECKLIST.md) for the full named interface list; do not
reduce the goal to this table or call untested modes complete. Preserve the
720×540 center at x120/y2, original game assets, touch interactions, normal
timing, and the user's major-milestone-only push policy. Physical Vita access
remains prohibited.

## Storage corrections under validation

The original portable backup wrappers ignored open/read/write/close failures,
did not verify the bytes for WriteAndVerify, and returned the zero-valued result
enum from a BOOL function. SDK unlocking also erased the completion error before
the original save state machine checked it.

The native-only override uses checked reads/writes, fills unwritten flash with
0xff, grows legacy short files without truncating existing data, verifies the
requested range, and publishes completion status before callbacks. Errors survive
unlocking. The original SaveData checksums, alternating banks, UI and write
ordering remain responsible for save semantics. It does not claim atomic
replacement or power-loss guarantees beyond the original game protocol.

`tools/check_backup_io.py` compiles the actual native backend, patched inline
wrappers and SDK completion/unlock functions. Nineteen cases cover legacy short
files, erased flash, bank preservation, mismatch, invalid ranges, callbacks and
injected write/flush/close failures. Target save/reload validation is separate.

An SDK override fingerprint now invalidates precompiled headers when shadowed
headers change. The first incremental build had silently retained old backup
inlines; the executable checker now requires the new backup symbols to be linked.

Installed assets are compared byte-for-byte with the already verified ROM before
any extraction staging is created. Matching assets can be reused without another
100 MB extraction. Same-sized corrupt files also invalidate the comparison.
Existing staging/backup directories are preserved. `tools/check_asset_cache.py`
checks the generated comparison with synthetic data; target reuse is a separate
boot check.

## Verified save checkpoint, 6 December 2026

QA executable `9ad7032537522dd24dbe8a53e0ecca4f39b0f616efe0e8f944d3a9413f2956ec`
passed the 1,019-source / 18-archive build check, including actual linked backup
symbols. In the independent profile, the original field menu and save scripts
were operated through the native SDK harness. The existing-save overwrite
confirmation was retained and accepted during the second save.

- First Save/Continue: Twinleaf map 411, x116/z886, facing down.
- Walk two tiles left, Save/Continue again: x114/z886, facing left.
- Each loaded snapshot exactly matched its saved snapshot: map, tile/facing,
  LUCAS name codes, money 3000, party count zero, text option 3, save-present flag
  and clean load status. This is an early empty-party test, not populated-party
  or complete save-data coverage.
- The updated save differs from the first; each file is 524,288 bytes. Rebooting
  did not rewrite either completed save. The original game loader accepted them.
- Both later boots logged byte-for-byte asset verification and skipped extraction.
  The staging count stayed at one, containing zero files, across three boots.
- The hidden QA runner did not terminate through its window-close request. It
  was stopped only after the original game returned to the idle field following
  completed saves. Graceful exit remains unverified.
- Hidden-runner logs were around 11.6–11.8 logic updates/s; these runs do not
  establish normal foreground performance. Short two-refresh button pulses avoid
  monotonic autorepeat skipping several menu rows in this slow test environment.

Private evidence is in `local-data/reports/save-roundtrip-20261206/results.json`,
native screenshots, three boot logs and the two test saves. The manual baseline
remained byte-identical to `9ed7f82a…`. No player save, physical Vita, network
gameplay or push was used. Motion artifacts remain unresolved.

## Original story and populated save, 6 December 2026

A separate `local-data/vita3k-story` profile started from the existing Dev Menu's
bedroom setup, then followed original game events. This was not the Outside
shortcut or a fabricated populated save. The original TV/rival event, stairs,
mother, town, rival's house on both floors, Route 201 Rowan/Dawn sequence and
briefcase selection ran through the SDK PAD/stylus test harness.

Turtwig was selected through the original starter application. The first Barry
battle loaded, original command/move input executed attacks, Chimchar fainted,
Turtwig levelled to 6, and the original result returned to the house. The party
menu displayed the Pokémon and its restored health. This does **not** validate
the still-missing battle side controls: logical DS touch coordinates and blind
original PAD input are development probes, not a finished Vita interface.

The original field menu's Save and overwrite prompts saved the story normally.
Continue accepted that save after restarting the process. A read-only extension
to the existing idle-field QA snapshot then enabled an exact second roundtrip:

- Map 414, x6/z10, facing down; one party member, money 3500, text speed 3.
- Turtwig: species 387, level 6, 22/22 HP, experience 204, no held item and no
  checksum failure; Tackle 35/35 PP and Withdraw 40/40 PP; two empty move slots.
- All reported fields, including personality, trainer-name codes, location and
  move data, matched exactly before Save and after Continue.
- The original loader reported clean status. Reboot left the 524,288-byte save
  byte-identical; verified extracted assets were reused again.

Story executable: `9ad7032537522dd24dbe8a53e0ecca4f39b0f616efe0e8f944d3a9413f2956ec`.
Party snapshot executable: `2a172eeeef6263368e8231feda293d9f4ea710f3d222d7a6a6d51183009d7e9b`.
The latter passed the 1,019-source / 18-archive native build inspection. Private
captures, original test saves, snapshots and machine-readable results are in
`local-data/reports/story-20261206/`. No foreground or full-game performance
claim follows from this hidden test.

An opt-in QA-only `qa-no-display-wait.enabled` diagnostic disables the VitaGL
display callback wait while retaining the CPU 60 Hz limiter. In the same idle
scene, median refresh rates were 23.230 with the wait, 23.220 without it and
23.224 after restoring it. Swap time remained about 28 ms. Thus removing this
wait did not explain or fix the hidden-runner slowdown. The flag was removed
after comparison; normal timing remains configured. This diagnostic is ignored
unless `qa.enabled` is also present. It is not a motion-visual fix.

Sprite shifting/stretching, remaining battle adaptation, later gameplay and the
other unverified rows above remain open. Do not promote the rejected independent
sprite-alignment experiment or treat the first battle as full-game completion.

The later [exact-polygon comparison](RENDERING-INVESTIGATION.md) fixes the disabled
DS projection experiment's viewport parameter conversion, then tests it with
identical original geometry across 55 native motion frames. It still creates
ground gaps and stays disabled. This does not resolve the reported motion bug.

The subsequent [scanline prototype](DS-SCANLINE-PROTOTYPE.md) combines measured
DS slope coverage and fixed-grid texture lookup. It passes an uninterrupted
55-frame native coverage comparison and repeated-pose upper-body stability
checks. It remains opt-in: retail motion, DS integer interpolation, full AA/edge
effects, unsupported polygons and wider scenes are still unverified/incomplete.

## Battle columns integration

The [native battle controls](BATTLE-CONTROLS.md) now implement standard action and
move columns using original assets, plus automatic center focus for the original
battle submenus. The separate unsaved Bidoof fixture verified display-coordinate
Fight/Cancel, empty-slot rejection, Bag/pocket/back, party/Summary/moves/back,
native rejection of an already active switch, actual Tackle/Withdraw PP changes,
remembered move focus and Run returning to the field. Persistent data stayed
unchanged. This fixture is distinct from the original first-battle story test.

The game input continues through original readiness/tutorial gates, native
result/slot maps and callbacks/controllers. Tests of shared input geometry and
the actual patched input function cover stale/held touches and refusal paths.
Targets and original two-choice prompts now have side adapters. Separate unsaved
double-battle and learning fixtures verified legal/disabled/grouped/ally targets,
Cancel, original move PP changes, replacement and decline returning to the field.
The generated parties are not story progression. Pal Park and recording Stop
have source/host coverage only; forced states and other unadapted menus remain
unverified. See the linked battle record for exact builds and limitations.
The final card design remains open for iteration. Motion artifacts and the other
full-game gaps remain unresolved.

## Field Bag integration

The [field Bag adapter](FIELD-BAG-CONTROLS.md) keeps the original primary list
and description in the center and exposes native pocket/navigation actions in
the columns. The native empty-Bag test selects all eight pockets through their
original pixel masks. Held Back and Confirm return only once to the parent menu;
native pocket selection survives battle and reentry. Every central Bag pixel
matches the pre-adapter baseline. An unsaved Fight/Cancel/Run check covers the
shared column renderer's switch back to battle. The copied save is unchanged.

These checks do not cover populated item/quantity/target flows, restricted
one/four/seven-pocket callers, all other menus, motion fidelity or performance.
They do not complete the full-game objective.

## Field party and Summary integration

The [field party/Summary adapter](FIELD-PARTY-CONTROLS.md) retains original
information screens in the center and provides native ball/tab touches and
navigation in the columns. The isolated one-member checkpoint verified
party-to-Summary, Info/Memo/Skills/Moves, move details, reordering and restoration,
held-contact ownership, context cancellation and exact return to the field.
All eight Bag pocket touches still work afterward. The copied save is unchanged.
Multi-member/Egg/fainted, contest/ribbons, items/field moves and restricted
callers still need native coverage. These controls do not fix motion rendering.
