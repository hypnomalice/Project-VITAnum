# Field Bag side controls

The original Bag item list, description, pocket indicator, action menus and
dialogs stay in the fixed 720×540 center at x120/y2. The native Bag application
owns selection, item validation, callbacks, quantities and pocket animation.
The port adds access to the controls that were on its hidden screen.

Each available pocket has a side button copied from the original loaded Bag
button tiles, tilemap and palette. Up, Down, Confirm and Back use the original
dial-button art and initialized system font. Their held PAD input goes through
the normal SDK input snapshot. Pocket taps instead deliver a DS stylus point
inside the original button: candidate points are checked with the application's
actual `Bg_DoesPixelAtXYMatchVal` mask before being published.

The layout fills both 120×544 columns. It derives its rows from the accessible
pocket count rather than assuming all callers expose eight pockets. The Bag's
original primary screen takes precedence over a retained battle-submenu focus;
its exit clears that focus and the side model before freeing game resources.
Naming/setup/Dev Menu retain their existing higher priority.

## Input and resource ownership

`bag_controls.c` owns contact/action state separately from game data. A physical
contact keeps its initiating action until release and cannot become a new press
on another card or in a child menu. Pocket animation can retain its initiating
stylus contact; modal/owner/lifetime changes cancel inappropriate input. All
contacts still pass through the shared center ownership tracker, including side
contacts, so a held side tap cannot reappear as a new central tap after exit.

`vita_bag_adapter.inc`, included inside the original Bag source, publishes its
current context and copies the actual original assets. Only changed UI states
repaint the cards. The shared column renderer tags its Bag/battle pixel source
so equal revision numbers cannot leave the previous application's texture on
screen. The Bag uses `FONT_SYSTEM`, which is initialized in the field; the
battle-only `FONT_SUBSCREEN` manager is not available on a fresh Continue.

The adapter is guarded by `SDK_BUILD_VITA`. Its additions are combined with the
existing pointer-width fixes in `patches/engine-vita-callbacks.patch`; no second
patch targets the same engine file. The combined patch was applied to pristine
upstream source and its result verified byte-for-byte before the cross-build.

## Verified native scope

Final QA executable:
`b9ab6cad73b6b011f89d9916667b2363857c88fb105cac8c224bb359c1c5d614`.

- A fresh Continue loaded the original level-6 Turtwig checkpoint without first
  entering a battle. Bag opened and all eight native button masks were valid.
- Display-coordinate taps selected pocket indices/types 0 through 7 through
  original input handling, each returning to the native ready state.
- The initial Bag center is **byte-identical across all 388,800 pixels** to the
  native pre-adapter baseline. Only the side columns changed.
- Holding Back for 60 virtual refreshes returned once to the original parent
  field menu, retaining its Bag cursor; it did not close that menu as well.
  Closing the parent with B then yielded the exact prior field/party snapshot.
- A separate unsaved Bidoof fixture opened after Bag. Display touch opened
  Fight, reporting Tackle 35/35 and Withdraw 40/40 with the two empty slots
  disabled. Cancel restored commands; Run returned to the original field.
  This is a shared-control regression check, not new story progression.
- Bag reopened after battle font cleanup, preserving native pocket index/type 7.
  Its original screen and side art were captured and inspected. Holding Confirm
  on Close Bag returned once to the parent menu without reopening Bag; B then
  returned to the same field/party state.
- The 524,288-byte copied save stayed SHA-256
  `0fdb822ee09712367a03156c96e3f1802c0a7ea801638f0d419409e08410d04c`.
  The user-owned interactive motion window remained on its previous executable.

`tools/check_bag_controls.py` executes the actual portable contact model with
complete column coverage for counts 1..8, action maps, native stylus targets,
PAD held bits, modal/owner/lifetime changes and refusal to retarget a held
contact. Native cross-build inspection passes 1,019 game sources, the original
enum/char ABI and 18 ARM archives. The VPK contains only code and metadata.

Private screenshots, pocket states, central-image comparison, original/final
field snapshots, fixture states and packages are under
`local-data/reports/field-menus-20261206/`. All owned QA processes are stopped
and their temporary audio setting is restored. No physical Vita, commit, push,
ROM distribution or player-save modification was used.

## Remaining coverage

This checkpoint's field Bag is empty. Populated scrolling, item action menus,
actual use/give/register/toss, quantity and sale dialogs, nested targets and the
original one/four/seven-pocket callers still need native tests. Their native
validation and callbacks remain in place; source preservation is not proof that
every route works. The new controls also need foreground performance and user
layout review. Field party/Summary, other named interfaces and the active sprite
motion issue remain separate unfinished work.

```sh
python3 tools/check_bag_controls.py
```

With a live isolated QA profile, `qa_control.py bag-state --out <private.json>`
requests a read-only snapshot from the original Bag update. It requires that
application to be running; a pending request must not be mistaken for a freeze
while another application owns the game.
