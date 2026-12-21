# Field party and Summary controls

The original party overview, context menus and Summary pages occupy the unchanged
720×540 center at x120/y2. Their original lower-screen ball/page buttons appear
in the two full-height side columns, using loaded game tilemaps, tiles, palettes
and the native system font. The card frames and navigation labels are port UI.
No assets are packaged in source or the code-only VPK.

Party ball cards send a stylus point accepted by the native BG pixel mask.
The original field behavior is preserved: a ball tap opens Summary; Confirm
opens the selected Pokémon's action menu. Empty slots are disabled. Up, Down,
Left, Right, Confirm and Back also have touch cards, which send original PAD
bits through SDK input. Original callbacks own validation and data changes.

Summary page cards follow its native normal, no-contest or unused two-page
table. Page flags and Egg restrictions disable unavailable cards. Native move
details, reordering, ribbons and restricted modes retain their original input
handlers; the adapter only publishes navigation when those states accept it.
The separate embedded battle-party Summary is not changed by these hooks.

## Contact and screen ownership

`menu_controls.c` gives each physical contact one owner and action until release.
Dragging out of its initiating card cancels it. Native button animation can
retain its stylus contact while new presses are disabled. PAD actions stop on
state changes. Owner/layout changes, expiry and exit cancel the action without
turning a held contact into a fresh tap in a child or returning parent menu.

The shared side renderer selects menu, Bag or battle pixels explicitly. Bag
actions are suppressed while this menu owns input, while every model continues
observing contact release. Naming/setup/Dev Menu retain presentation priority;
party and Summary select their original upper information screen. Exits clear
their own focus/model before freeing original resources.

The three `SDK_BUILD_VITA` hooks are reproduced by
`patches/engine-vita-field-menus.patch`. `tools/check_field_menu_patch.py`
verifies their pristine base blobs, patch results and working sources exactly.
`tools/check_menu_controls.py` executes the real contact model with complete
column coverage for 2..14 cards, PAD bits, stylus targets, disabled/retained
actions, drag cancellation, transitions, lifetime and held returns. The Bag
model test also checks the new suppression/cancellation API.

## Native evidence and limits

Candidate executable:
`61ab65d7bfddc071dc969d8a0966805d4e3405215951c494735b76d56ebfabbd`.
Private evidence: `local-data/reports/field-party-20261206/`.

- Fresh Continue loaded the original level-6 Turtwig checkpoint. Its only
  populated party ball had a valid native target; all five empty cards were
  disabled. Side touch opened Summary with the correct Pokémon.
- Its five available tabs passed their native masks. Info, Memo, Skills and
  Moves were selected using display-coordinate touches. Moves details,
  selecting the second move, entering reorder mode and committing a swap all
  used the side controls. Tackle/Withdraw were swapped and then restored.
- Native Summary Back returned to party; party Back returned to the original
  field menu. Closing that parent recovered an exact field/party snapshot,
  including HP, EXP, moves, PP, money, location and facing.
- A 90-refresh held ball tap opened Summary once and stayed on Info. A held
  Confirm opened the party action menu once without selecting Summary.
  Side Back canceled that context menu and then returned to its field caller.
- After party/Summary, all eight Bag pocket touches still selected the correct
  native pocket. Held Back returned once to its parent; closing the parent
  again recovered the exact original field/party state.
- Captures were inspected for party, Summary Info/Moves/details and context
  menus. The renderer still addresses only the side viewports; a pixel-exact
  before/after center comparison was not completed for these menus. The old
  Summary baseline capture caught its transition fade and is not a reference.
- Build inspection passed 1,019 sources, enum/char ABI and 18 ARM archives;
  the VPK contains only `eboot.bin` and `sce_sys/param.sfo`.
- The owned QA runner stopped, flags/audio were restored, and the copied save
  stayed `0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
  No manual profile was controlled or installed over. No commit/push occurred.

Still required: multiple-member selection/switching and mon changes, Eggs,
fainted members, all eight contest-era pages and ribbons, locked/move-learning
and Poffin callers, held items/field moves, forced selection, microphone paths,
repeated resource cycles and performance. The single-member checkpoint does
not prove those modes. Sprite-motion/rendering artifacts remain unresolved.
