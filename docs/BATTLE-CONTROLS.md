# Native battle controls

Local integration, 6 December 2026. This is a functional prototype, not final
button artwork or full battle-mode compatibility. The arena remains at
720×540, x120/y2. Bag and battle party replace that same center only while their
original submenu is active.

## Presentation and input

- Commands occupy the two columns: Bag/Fight above Run/Pokémon. Fight replaces
  them with the four native move slots, original type icons, names and current /
  maximum PP. Empty slots are inactive. Both columns provide Cancel for moves.
- Frames come from Platinum's loaded battle tilemaps and palettes. Their borders
  are adapted to tall cards; text and icons skew with the cards. Fonts, move
  names and type graphics are original resources read from the verified dump.
  Long names wrap without changing glyph proportions. No extracted assets ship.
- Touch hitboxes use the same shear and card dimensions as the drawn artwork.
  D-pad focus follows the visible two-column layout, A confirms, and B cancels
  only where the native menu permits it. Original saved action/move focus is
  restored after returning. The original menu/controller still owns results,
  legality, selection animation and state changes.
- The integration enters `BattleSystem_MenuInput` after its readiness checks.
  It retains tutorial ownership and original result/slot mappings, callbacks
  and cursor saves. It does not execute moves, switch Pokémon or use items
  directly. Activations are discarded across menu setup, readiness expiry and
  teardown. A held contact cannot become a fresh side selection in the next menu.
- `BattleSystem_EnterSubMenu` / `ExitSubMenu` focus and restore the original
  lower-screen battle Bag/party interfaces. These are different from the field
  Bag/party applications. They preserve their existing instance and nested state.
- Physical display contacts also keep their starting input surface until pen-up.
  Dragging a held Bag-button contact into its newly opened center must not select
  an item. Rowan's special ball routing and normal central drag coordinates remain
  covered by the shared fixed-view checks.

The final art, spacing and controls are still open for user iteration. Target
selection now uses four native battler slots and Cancel. Legal and linked slots
come from the original target-layout/presence tables; unavailable slots are
inactive. Original formatted names are captured without changing game strings.
Two-choice prompts use full-height columns with the original choice labels;
B selects the original second option. Pal Park and recording Stop also have
adapters, but have not been exercised in native gameplay. Unsupported input
retains the original path and is **not** claimed accessible yet.

## Verified native integration

An independent `local-data/vita3k-battle` profile used a copy of the populated
story checkpoint. Its explicitly gated, unsaved level-2 Bidoof encounter called
the original scripted-encounter entry point. This fixture is not evidence of
story progression, natural encounters, physical Vita behavior or full gameplay.
Autosaving must be disabled before the fixture accepts a request.

Native integration executable:
`c38d50dadcb0efef52a4d555d975cd2517c5d2ccfeaea219d05110b1f92e97cf`.

Actual display-coordinate touch verified these flows:

- Fight → moves → Cancel → commands; tapping an empty move slot did nothing.
- Bag → pocket → Back → Bag → Back → the same battle commands and Bag focus.
- Pokémon → selected Pokémon → Summary → Check Moves → back through party →
  the same battle commands and Pokémon focus.
- Selecting the already active Pokémon for Shift produced the original
  “already in battle” rejection; it did not bypass native legality.
- Withdraw ran through the original turn, PP 40→39; reopening moves restored
  Withdraw focus. Tackle then ran, PP 35→34; reopening restored Tackle focus.
- Cancel → Run returned through the original encounter to the field, with
  20/22 HP and those PP values in volatile party data. The persistent save stayed
  byte-identical to its source. Reboot restored 22/22 HP and 35/35, 40/40 PP.

Contact-ownership executable:
`fc34730f97f68f93be4cfb1756802673871a776878452b3eb5250776967c3f25`.
Its shared host check covers every display pixel and cross-menu held-contact
cases. Native fresh-contact checks repeated Bag → HP/PP pocket → Back → battle,
Fight → Tackle (35→34 PP) and Run → field. Reboot had restored the original saved
party, and the persistent save remained unchanged after this repeat as well.
Held-contact routing is covered by the actual shared C helper's host checks;
a real physical touch device/continuous-drag native test remains unverified.

Native captures, input/menu snapshots, logs, timing data and assertions are under
`local-data/reports/battle-ui-20261206/`. These files remain ignored. No manual
player save or physical Vita was used. Hidden-runner slowness remains present;
this does not establish normal foreground performance or audio fidelity.

## Reproducible checks

### Targets and move learning, 6 December 2026

Integration executable:
`62301681df7afac9959718177b57eacae6627dd112e7ac83490efe96c13b51b2`.
Final frame-crop/publication-boundary executable:
`6fa9d36a7c1450945445e41ba8f9b05cfb0986adee0d28d09309069b72be6efa`.

Explicitly unsaved QA scenarios generated temporary parties in original battle
DTOs. They do not establish naturally encountered battles, legal party acquisition
or story progression. Native display-coordinate touch verified:

- Four populated move cards in a double battle; single-target selection,
  disabled-caster rejection and Cancel returning to the same move menu.
- Razor Leaf's linked foe targets and Helping Hand's ally-only target, including
  rejection of an illegal foe tap. Original turns completed; Razor Leaf PP
  changed 25→24 and Helping Hand 20→19, then Run returned to the field.
- Original level-up learning choices, both No/B return paths, and the centered
  replacement picker. Selecting Growth and FORGET replaced it with Absorb;
  the original field party snapshot confirmed move 74→71 in slot four.
- On the final executable, Keep old moves → Give up returned to the field with
  Growth retained. Full original choice-frame borders were captured. Long labels
  still wrap awkwardly in narrow columns and need artwork/layout iteration.

The persistent copied save stayed byte-identical. Evidence is ignored under
`local-data/reports/battle-prompts-20261206/`. Pal Park, recording Stop, fainted
target changes, forced replacement and populated battle item use remain native
test gaps. No renderer-motion improvement follows from these tests.

```sh
python3 tools/check_battle_controls.py
python3 tools/check_battle_menu_hook.py
python3 tools/check_vita_build.py --build-dir <native-build> --boot --sdk --game-support --renderer
```

The first check compiles the actual geometry/input C implementation and covers
card interiors, gaps, focus, tutorial masks, empty slots, Cancel, target/choice/
Pal Park/Stop mappings and held/stale input. The second compiles the actual
patched original menu-input function in a
controlled host fixture and checks readiness, tutorial precedence, callback
refusal, original result masks and cursor saves. Its actual original target table
and helper are checked across 12 layouts × 16 battler-presence masks. Neither
host check proves native gameplay.
The native build check verifies all game objects, ABI/archives and linked hooks.

`tools/qa_control.py display-touch` uses Vita display pixels through the same
native routing as front touch. `touch` still uses logical DS coordinates for
older development probes; that command alone does not prove display routing.
`battle-state` snapshots the original ready menu. `fixture-battle` requires both
`qa.enabled` and `qa-battle-fixture.enabled`; keep it in an independent profile.

Sprite pixel shifting/stretching remains unresolved. This interface work is not
a renderer-motion fix, and the full-game objective remains active.
