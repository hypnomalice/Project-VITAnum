# Bottom-screen implementation plan

Offline source review, 6 December 2026. This is an implementation proposal, not a claim that the interfaces below work in the current build. No emulator, physical Vita, network service or new build was used for this review. See [the inventory](BOTTOM-SCREEN-CHECKLIST.md) for the existing source coverage and user-confirmed behavior.

Subsequent implementation: [battle columns, legal targets, learning choices and
centered battle submenus](BATTLE-CONTROLS.md) now have isolated native test evidence. This plan
still describes the broader required scope; unimplemented rows remain open.

## Recommended approach

Route each application according to what the player needs to see and touch. The useful screen is not always the original lower screen: the Bag's item list, for example, is on the main graphics engine, while the pockets and scroll dial are on the sub engine. A global automatic lower-screen switch would hide the list.

Use four presentation patterns:

| Pattern | Center | Columns | Best uses |
|---|---|---|---|
| Scene with contextual controls | Original battle, world or information page | Original actions adapted to the available width | Battles, Bag, party, Summary, most Pokédex/PC navigation |
| Focused native surface | Original input canvas or detailed menu, automatically presented at the normal central size | Relevant tabs, tools, confirmation and back where needed | Naming, signatures, seals, maps, scratch cards, detailed comparisons |
| Held watch | Original interactive Pokétch shown over the center while the chosen button is held | Watch navigation/context where needed | All unlocked Pokétch apps |
| Live scene with gesture adapter | Original live action stays visible | Instructions, native indicators and gesture controls where appropriate | Dance, stirring, pumping and the Plaza minigames |

The last pattern needs individual prototypes. Some gestures can map naturally onto the center without changing its picture. Others depend on precise lower-screen coordinates or simultaneous feedback and cannot be treated as solved by a generic touch zone.

The player chooses game actions such as Bag, Summary or Preview. They do not need to choose which DS screen to display. Opening and closing a real game interface changes focus automatically and restores its caller.

## Fixed requirements

- Preserve the **720×540 viewport at x120, y2**, with uniform scaling from an original 256×192 surface. Keep the battle/world image, camera and contents unchanged when adapting the columns. Do not crop or stretch it to hide rendering defects or make room for controls.
- When a menu or editor replaces the center, show its original useful surface at that same size. This follows the agreed Bag/Pokémon replacement behavior; it does not resize the viewport.
- Both columns are 120 pixels wide. Do not compress a full 256-pixel interface into one. Use large controls, original icons/font/palettes and modestly adapted original frames. Wrap full move/item names where necessary; PP, type and unavailable states must remain readable.
- Preserve front-touch functionality. Physical controls supplement it. No mandatory rear touch, nonexistent L3/R3 buttons, or reserved PS-button binding.
- Retain native legality, selection, confirmation and cancellation rules. Timers and game speed stay native: 30 game updates/s, 60 VBlank/presentation, x1 movement and battles.
- Keep the final button artwork, diagonals and watch binding open for later iteration. Do not replace the three first-run Placeholder settings without a separate decision.
- Load original visual resources from the supported user-supplied ROM through the existing data path. Do not commit the ROM, extracted graphics, saves or proprietary modules. A hash identifies a supported dump; it does not establish ownership by itself.

## Core flows

### Battle commands and moves

Keep the original battle picture continuously visible. The columns initially offer Fight, Bag, Pokémon and Run, using original assets adapted to their dimensions. Fight replaces those controls with four move choices and a clear way back. A move shows its full name, type, current/max PP and native disabled/empty state. An unavailable move must not look selectable.

The existing `BattleSystem_MenuInput` is the integration boundary. It chooses the active menu configuration, handles tutorial input, maps button indices through `buttonResults`/`buttonSlots`, and invokes the menu's `processInput` callback. Adapted controls should feed this path after the original readiness checks. They must not directly execute a move or independently decide whether switching/running is legal.

The original command layout has a large Fight button above three smaller controls. Its D-pad navigation does not necessarily match two side columns. Give the visible controls a matching focus graph, consume that navigation once, and activate the corresponding native index. Keep touch and button focus synchronized.

Special states need explicit presentations: first-battle/tutorial restrictions, double-battle targets, forced replacements, no usable moves/Struggle, yes/no prompts, special catching commands and any unavailable Cancel. For targets, show the native legal target identities/slots in the columns. Do not invent target selection by the nearest visible sprite or add a new targeting HUD over the battle image.

When a panel is sliding or the game is not accepting input, discard a new activation. Do not queue it to execute against the next menu. Preserve native press timing; a universal release-to-activate rule would make timed controls worse.

### Bag, party and nested menus

**Bag:** keep the original item list/detail surface in the center. Put pocket selection, scrolling and back in the columns. Retain D-pad/A list interaction. Optional direct tapping of visible item rows must resolve through the native list cursor and item action menu; it cannot immediately use or discard an item. Pocket masks in the original hit-testing code mean synthetic touch needs a verified valid interior coordinate, not merely a rectangle center.

**Party:** show the original party overview and keep all context-sensitive native actions, including switching positions, held items, field moves, eggs, fainted Pokémon and selection order. Some modes prohibit cancellation. Derive available controls from the active mode rather than always displaying an enabled Back button.

**Summary:** keep the information page in the center and use the columns for the native page icons, Pokémon changes and exit. The source defines Info, Memo, Skills, Battle Moves, Condition, Contest Moves, Ribbons and Exit, with mode-specific subsets. Eight tabs can fit as four per column without squeezing a whole secondary screen into either one. Preserve egg/page restrictions and move-reordering behavior.

**PC:** keep the useful box grid in the center, with box changes, party access and context actions alongside. Do not assume the grid is the lower screen: its graphics use main-engine layers. Comparison/preview and detailed operations may need a focused original page. Preserve selected box, cursor, carried Pokémon, markings and item state. Never turn an interrupted drag into an unconfirmed release/delete action. The exact grid/preview screen roles still need a visual check before implementation.

The essential regression flow is:

```text
Battle -> Bag -> choose item -> Party target -> Summary -> back
        <- same pocket/item/scroll <- same party slot <-
Battle -> Pokémon -> Summary -> back -> choose switch -> Battle
```

Returning must restore the same application instance and selection, not reopen a fresh menu or restart the battle. The native child-application result determines what happens next.

### Held Pokétch

Honor the agreed hold-to-show behavior. A candidate is Select only during ordinary field control, with a remappable binding later; this is a proposal, not a settled control assignment. Show the original watch clearly over the fixed center while held, including its app-switch controls. On release, return to the field. Do not squeeze the interactive watch into a column.

Opening the overlay must not recreate the watch app. Preserve its selected app, drawings, markers and timers. For example, a real app change may erase Memo Pad contents; merely hiding and showing the overlay must not imitate an app change. Respect the native app registry, changing-app state and task readiness checks.

Capture touch and mask ordinary field movement/actions while the overlay owns input. Let an already-started tile movement finish through the normal game logic; do not freeze the simulation or alter the game clock. Native field-task/cutscene gates should prevent opening it at inappropriate times. A release must end the watch's stylus contact and prevent that same finger from becoming a world/menu tap.

Customizable overworld columns can show read-only watch/status information later. Required contextual controls take priority over those widgets. The default remains the user's hold behavior; a latched accessibility option can be considered separately.

## Feature-by-feature routing

These proposals cover every interface row in the current inventory. “Native” means the original application owns the outcome; adapting its presentation does not replace its game rules.

| Interface | Proposed implementation | Playability requirement / return behavior |
|---|---|---|
| Rowan's introductory control help | Route touch choices only while the corresponding tutorial prompt is active; retain button dialogue. | Do not globally translate every center tap to A. |
| Rowan's Poké Ball | Keep the existing context-specific center tap to the native ball button. | Already user-confirmed; preserve the revised tap instruction and Buneary transition. |
| Shared naming keyboard | Keep the original keyboard automatically centered for every caller, not just player/rival naming. | Preserve pages/delete/OK and restore the correct parent for nicknames, boxes, groups, Pal Pad and gratitude text. |
| Battle commands | Contextual side actions through the native battle menu input path. | Same-frame legal action, tutorial gates, special commands and unavailable actions respected. |
| Battle move/target selection | Four side move cards, then native legal target choices when needed. | Full names/PP/type, consistent D-pad focus, no new battle-center overlays; cancel only when permitted. |
| Battle Bag | Center original item list with pockets/scroll/actions in the columns. | Battle-specific valid items and targets; nested party selection restores the battle caller. |
| Battle party | Center original party selection with native mode-specific actions. | Forced replacement cannot be escaped through a port Back control. |
| Field Bag | Same primary-list pattern, including registered-item and quantity flows. | Preserve pocket/index/scroll and original use/give/toss confirmations. |
| Field party menu | Center party overview; contextual side actions where useful. | Native field-move eligibility and rearrangement rules; preserve the selected slot. |
| Pokémon summary | Center original page; original page tabs and Pokémon changes in the columns. | Keep locked pages/eggs/move details/reordering correct. Chatot microphone functionality is a separate dependency. |
| Pokédex | Center original list or selected information page; contextual tabs/search/sort/form/cry controls in columns. | Do not hide the selected Pokémon's information while exposing controls. Detailed search/size/cry submodes may need original focused surfaces; verify their screen roles individually. |
| PC Pokémon storage | Center original grid; columns for boxes, party, preview/compare and contextual operations. | Preserve carry/cursor state; show detailed native comparison when requested and return to the same box. |
| Town Map / map selection | Center the original interactive map; destination details, Fly confirmation and back alongside. | Selection and confirmation remain separate native actions; avoid accidental travel from a stray tap. |
| Trainer Card / badges | Focus the interactive native card face; flip/navigation in columns. | Continuous badge polishing survives; opening signature is a child editor, not a reset of the card. |
| Trainer signature | Center original drawing canvas with native erase/done controls accessible. | Sampled strokes, pen-up boundaries and existing confirmation; return to the card with the accepted result. |
| Easy Chat | Center the original phrase/category/word selection surface for each step. | Preserve existing phrase restrictions and cancellation back to the caller. |
| Numeric/code entry | Center the original keypad; keep native delete/confirm/cancel. | Full code and edit position visible; preserve each caller's validation. |
| Ball Capsules / Seals | Center the original editing canvas; tools/seal choices in columns or a native picker when necessary. | Keep precise dragging and seal limits. Preview temporarily shows the native animation, then restores the editor and selection. |
| Dress-up / accessories | Center the original placement canvas; accessible native accessory/background choices. | No timer freeze or hidden timer during a custom picker; preserve placement limits and photo flow. |
| Super Contest Visual round | Same canvas-focused dress-up adapter, with contest-specific limits/status visible. | Native deadline and scoring inputs unchanged; sufficient space for drag placement. |
| Super Contest Dance round | Center original performance; four large side dance controls and original button alternatives. | Activate at the native input edge, without a new confirmation or debounce delay. |
| Super Contest Acting round | Center original performance; moves and judge choices in columns in their native sequence. | Preserve legal choices, audience information and native cancel restrictions. |
| Poffin cooking | Focus the original stirring surface; use columns for native direction/speed/warning feedback as needed. | Preserve angular direction, radius and elapsed time. No automatic stirring or gameplay speed change. |
| Poffin Case / berry-related screens | Center original list/tag/detail surface; tabs and actions alongside. | Feeding invokes native party selection and returns to the same list/berry. |
| Underground radar | Keep the original field scene for exploration; expose scan/map information and controls contextually. | Route a pulse only in the radar context. A larger interactive map can be an explicit native detail view. |
| Underground mining | Center the native wall canvas; tools and any otherwise-hidden essential collapse/status cues in columns. | Each hit uses original coordinates/tool rules; never reset the wall or meter on focus changes. |
| Underground trap recovery | Show the native recovery surface, with direct scrub/tap gestures where required. | Preserve continuous clearing and native completion rules; non-touch mechanics need a separate platform adapter. |
| Secret Base decoration | Center the original placement surface with native furniture selection and confirm/back. | Interrupted contact cannot silently place/move furniture; preserve the editing state. |
| Battle Arcade roulette | Keep roulette visible and provide a large Stop action, with an optional physical confirm mapping. | Native stop on press, not release/hold; preserve timeout and resulting selection. |
| Other Battle Frontier selection screens | Center the native rental/swap/type/cost/record decision surface; context actions in columns. | Factory/Hall/Castle choices need their full information and readiness state, even when buttons already work. |
| Scratch-Off tickets | Center original ticket/scratch canvas; ticket choice and completion controls alongside. | Preserve partial scratching and sampled strokes; no automatic reveal-all substitute. |
| VS. Recorder / Global Terminal interfaces | Center original video/record/content view; categories and playback/navigation alongside. | Local playback and remote services are separate deliverables. Nested input editors restore the browsing position. |
| GTS / trade interfaces | Center original search/offer/Pokémon details, with contextual choices alongside. | Always show the identity of the offered Pokémon before native confirmation; networking remains unverified. |
| Geonet / globe | Center original globe/map; direct rotation plus location/country choices alongside or in native focused lists. | Preserve motion direction and selection accuracy; avoid stretching a circular drag into a narrow strip. |
| Spin Trade | Center original wheel and direct circular input; exchange/status information alongside if needed. | Preserve angular motion/timing and native multiplayer progression. Do not pause peers or automate the outcome. |
| Union Room / Wi-Fi Club | Center the current trainer card, list or activity view; contextual actions alongside. | Shared naming/Easy Chat editors return correctly; touch routing alone does not provide connectivity. |
| Wi-Fi Plaza | Keep the original active scene or toy canvas centered, according to the current activity. | Each toy needs its own gesture/state route; avoid a single global Plaza mapping. Networking is separate. |
| Footprint board | Focus the original board/stamp canvas. | Keep stamp choice, positioning and native confirmation; return to the Plaza context. |
| Swalot Plop | Prototype direct central flicks while the original action stays visible; side berry/status controls. | Native input validates the starting region and derives velocity from sampled motion. Preserve angle, time and native limits; verify before accepting this layout. |
| Mime Jr. Top | Prototype central balancing gestures over the unchanged live scene; native status alongside. | Map into the original circular input region with correct deltas; no tiny precision pad squeezed into a column. |
| Wobbuffet Pop | Keep original live action visible; prototype a large side pump zone or direct central strokes. | Preserve stroke direction/endpoints and time; no auto-pump button. Keep essential native feedback visible. |
| Generic yes/no and touch prompts | Expose the native choices only for their owning prompt; retain native dialogue advancement. | No tap-through to the next prompt, stale choices, or automatic global A presses. |
| First-run settings (VITAnum addition) | Preserve the working centered settings/choice flow. | Keep Normal/Slow/Fast/Instant and three Placeholder settings; Instant must retain asynchronous dialogue waits/callbacks. |

### Additional inventory cases

- Wireless drawing (`overlay058`, `ScrCmd_0AC`): support the original sampled canvas if reachable. Its ordinary retail accessibility is unverified; do not add an unlock as part of input adaptation.
- Unused Pokétch implementations: keep out of normal app selection. Supporting an input API is not permission to expose unused content.
- Starter selection and credits: touch initialization alone does not require a new touch interface. Preserve their actual native controls and tap-to-dismiss conveniences where applicable.
- Diplomas/results and similar pages: show the original page and keep tap dismissal where supported; release-gate the next view.
- Nintendo WFC setup/communication dialogs: separate platform/network review. An accessible menu does not imply functioning WFC.
- Ordinary save/options menus: retain the native primary surface and navigation; adapt a verified secondary control only when needed. Do not rebuild every button-driven menu merely because it uses two graphics engines.

## Pokétch coverage

All apps use the same held watch presentation and native unlock rules. This table specifies what the input bridge must preserve inside it.

| # | App | Required interaction and implementation check |
|---|---|---|
| 1 | Digital Watch | Touch backlight; hiding the overlay is not an app change. |
| 2 | Calculator | Original keys and operation sequence; no obscured result or ambiguous key edges. |
| 3 | Memo Pad | Continuous drawing/erasing with pen-up boundaries; preserve contents across overlay hide/show. |
| 4 | Pedometer | Original counter/reset input; no reset from an overlay-opening press. |
| 5 | Pokémon List / party status | Original Pokémon taps/reactions and current party information. |
| 6 | Friendship Checker | Preserve held contact and position, not just the initial tap. |
| 7 | Dowsing Machine | Preserve the actual tap location and scan pulse; do not redirect all taps to the center. |
| 8 | Berry Searcher | Original map touch/refresh behavior and current map information. |
| 9 | Day-Care Checker | Native refresh/check action, with no extra refresh caused by showing the overlay. |
| 10 | Pokémon History | Individual icon targets and native reactions. |
| 11 | Counter | One native increment per intended activation; no button/touch double counting. |
| 12 | Analog Watch | Original backlight/touch behavior and time progression. |
| 13 | Marking Map | Select and drag individual markers accurately; retain location/roamer display and marker positions. |
| 14 | Link Searcher | Native start/search control; actual link support remains separate. |
| 15 | Coin Toss | One native toss per activation; no extra toss when the hold button is released. |
| 16 | Move Tester | Native type choices and result display; make every choice reachable. |
| 17 | Calendar | Accurate day targeting and markings. |
| 18 | Dot Artist | Preserve the original editable grid and precise cell mapping. |
| 19 | Roulette | Native drawing/editing and spin/stop behavior; retain timing and state. |
| 20 | Trainer Counter | Individual Pokémon/record display taps. |
| 21 | Kitchen Timer | Set/start/stop controls and timer progression; hide/show does not restart it. |
| 22 | Color Changer | Native color selection and persisted watch appearance. |
| 23 | Matchup Checker | Pair selection and checking, preserving the selected pair. |
| 24 | Stopwatch | Support native start/stop/reset if invoked; do not make this normally unobtainable app a new unlock. |
| 25 | Alarm Clock | Support native time/enabled settings if invoked; same unlock restriction. |

## Input and presentation architecture

### Context ownership instead of overlay-number detection

`runtime/platform/resident_overlays.c` documents that the native build maps all named DS overlays to image ID zero. Overlay IDs therefore cannot identify the current UI. Use the actual application template/instance and its active substate, with task-owned contexts for interfaces that do not create a child application.

Introduce a small context stack behind the existing confirmed naming/settings behavior. Each entry needs:

- Owner instance plus a generation token, and the native readiness/submode predicate.
- The primary surface role and engine-to-display resolution. Main/sub engines are not permanently equivalent to top/bottom: the original `GXLayers_SwapDisplay`/power-control state matters.
- The live legal actions, native action indices/callback route, side layout and matching physical-navigation graph.
- Input mapping type: discrete choice, held control, direct canvas, sampled gesture, or Pokétch overlay.
- Cancellation policy and the parent's saved presentation/input focus. The native application keeps its own gameplay selection state.

Push when an interface actually acquires input; pop on its actual completion/exit. A nested Summary or naming child must restore its immediate caller. Update a context for a submode change rather than guessing from screen pixels or a timer. Check owner/generation/readiness again when consuming an action, so a stale touch cannot select something on a newly opened menu.

Existing `sNamingScreenActive` and `sFirstRunScreenActive` flags are proven narrow hooks. Migrate them behind this mechanism gradually, preserving their behavior. Do not replace them with an unverified global heuristic.

### One stylus, explicit ownership

The native bridge currently takes `sceTouchPeek(..., 1)` and `report[0]`. Vita reports can contain multiple simultaneous contacts. Capture one contact ID at touch-down and follow it until release; do not switch to a different finger when report order changes. Ignore other contacts during that gesture.

Use panel display bounds rather than permanently assuming raw coordinates are exactly twice screen coordinates. For a direct focused canvas, the intended mapping inside the fixed center is:

```text
ds_x = floor((display_x - 120) * 256 / 720)
ds_y = floor((display_y -   2) * 192 / 540)
```

Apply it only inside that rectangle, then constrain numerical roundoff to 0..255/0..191. A finger leaving the displayed surface must produce an appropriate release/cancel, not a clamped line drawn around the nearest edge. Within an original canvas, preserve the game's own hit-region validation.

On context acquisition/loss, publish pen-up and block an existing held finger/button from becoming a fresh activation until it is released. Do not pass an overlay-closing tap through into the world. Keep the following input types distinct:

| Input type | Required behavior |
|---|---|
| Discrete press | Native down edge activates only a ready action; timed Stop must not wait for release. |
| Held/repeating control | Preserve native hold duration and repeat policy; do not duplicate events through both button and touch routes. |
| Drag/edit | Preserve coordinate path, capture and release; crossing another control does not activate it. |
| Sampled gesture | Deliver chronological samples and valid touch transitions to the original sampling API. |

Use existing native cursors wherever available. An optional stick cursor for a freehand-only canvas would need a visible cursor and separate usability validation; it is not yet a proven controller-only replacement for drawing. Front touch remains the complete default path.

### Sampled touch is a prerequisite, not a later polish task

Naming and the Rowan ball step prove simple touch routing. They do not validate signature drawing, scratching, flick velocity or other auto-sampled consumers.

`touch_pad.c` reads the original auto-sampling ring. In `libntr/libraries/spi/src/tp.c`, the SDK_PORT latest-point path can read `s_tpData`, while the sampling callback copies the system-work touch-panel data into the ring. The frequency-one path reads that ring directly. Audit these paths together before promising continuous gestures: latest-point success can conceal a stale or differently populated sample buffer. This is a source-level risk, not a confirmed in-game failure from this review.

Feed both latest-point and ring consumers from one timestamped platform input history. Honor sampling start/stop, requested cadence, ring index/wrap, validity flags and pen-up. Vita's report array contains simultaneous contacts; it is not motion history. Preserve timestamps from actual panel samples. If the host cadence differs from DS requests, resample onto the expected timeline explicitly; interpolated/held values are not additional real motion measurements. Do not inflate speed, stroke counts or scoring with duplicated points.

Swalot Plop demonstrates why this matters: it requests an eight-entry external buffer at frequency four, validates the initial region, and derives throw motion from the sampled path. A single endpoint or an anisotropically squashed side-column swipe will change play. First prototype a uniform central gesture transform into the native valid region, retaining its path duration and native clamps. Keep the original upper action visible and add no automatic trajectory assistance. It must pass a repeatable trajectory comparison before being accepted.

Poffin stirring uses angular motion around the original center; Mime Jr. validates a circular region and movement deltas. Wobbuffet needs repeated directional strokes while its action stays visible. These deserve separate adapters, not a shared gesture-to-button macro.

## Rendering cost and responsiveness

- Keep the current single selected-engine composition for ordinary play. Do not permanently rasterize both DS screens just to populate the columns.
- Render column controls from cached original tiles/icons/glyphs and authoritative menu data; update on state changes. Do not read back the full framebuffer each frame to discover buttons.
- A held Pokétch may require composing the second engine while visible. Measure that cost; do not destroy/reinitialize its application on every hold. A 256×192 RGBA8 surface is 192 KiB of texel data, versus about 1.99 MiB for 960×544; actual driver allocation overhead still needs measurement.
- Live gesture adapters should extract essential native status/controls into the columns rather than always rendering an otherwise hidden full screen. Verify that no required warning, timer or opposing-player cue is lost before choosing this optimization.
- Poll input in the normal update path, retaining native press/hold semantics. Never change game timers, movement speed, battle speed or gesture thresholds to disguise latency or low rendering throughput.
- Avoid transient heap/resource churn on repeated opens. Keep production input diagnostics conditional and do not enable frame captures in normal play.

## Implementation order

| Stage | Deliverable | Exit criteria |
|---|---|---|
| 1: foundations | Context ownership/stack, engine-role selection, captured single contact, release gating, coherent latest/sampled touch bridge. | Existing Rowan, naming and first-run setup remain working; nested owners restore correctly; ring cadence/wrap and contact loss verified offline. |
| 2: ordinary play | Battle commands/moves/targets, Bag, party, Summary, core Pokédex and PC flows, Town Map/Fly. | No mandatory swap; every required fact/action visible; selections and return paths preserved, including forced/non-cancellable states. |
| 3: field watch | Held Pokétch and all normally unlocked app interactions. | State persists across hide/show; app registry and field readiness respected; no walking/tap-through while captured. |
| 4: editors and local activities | Signature, seals, dress-up, Underground, Poffins, Contest, Arcade and scratch cards. | Continuous input and timers behave normally; full native controls/feedback preserved; long-session resource use stable. |
| 5: linked features and difficult live gestures | Plaza minigame prototypes, Spin Trade, GTS, Global Terminal and link/club interfaces as their underlying services become available. | Gesture adapters validated separately from networking; no claim that accessible menus establish working services. |

At the time of this offline review, Barry's clipped sprite was the immediate rendering blocker. The subsequent live G3 investigation corrected it using fixed raster depth for Z-buffer batches; Sophie confirmed the result. See [the later gameplay checkpoint](GAMEPLAY-2026-12-06.md). This was a rendering fix, not a reason to change the viewport or camera.

## Validation before calling a feature playable

Offline checks can establish routing, sample transforms and unchanged frame geometry. Actual visual comfort, gesture feel and hardware performance remain later playtests.

1. **Geometry/content:** verify viewport bounds and image identity for battle/field frames when only column UI changes. No new crop, stretch, camera offset or overlaid battle controls. In focused menus verify the correct original surface, not merely a non-black frame.
2. **Native actions:** compare touch and physical activation for legal/disabled actions, special battle modes, target slots and no-Cancel states. Confirm directional navigation matches the visible columns. Test maximum-length localized names rather than only short English labels.
3. **Return paths:** exercise nested Bag/party/Summary/naming flows, cancellation at every level, selected pocket/box preservation, forced switches, interruptions and app reentry. No stale context may own input after exit.
4. **Contact lifecycle:** test first/last canvas pixels, outside edges, multiple fingers, report reorder, contact loss, drag across controls, held inputs across transitions and opening/closing overlays with a finger still down.
5. **Sample integrity:** replay paths at requested sampling frequencies 1/2/4, ring wrap/start/stop, sparse host sampling and pen-up. Compare circular direction, flick angle/velocity and scratch coverage against the same native-coordinate history. Different render rates must not produce different game outcomes from the same timed input.
6. **Watch:** verify all 25 implementations through their native availability rules; hiding preserves drawings, markers and timers. Do not unlock normally unavailable apps to claim normal-game coverage.
7. **Timed activities:** compare the accepted Stop/dance/stir/pump/flick frame and original timer progression. No extra confirmation, pause while choosing tools, macro or frame-rate-dependent advantage.
8. **Resources/latency:** repeated open/close cycles should stabilize memory and preserve the game-update cadence. Emulator success cannot establish physical Vita performance; benchmark the actual device only when Sophie authorizes access.

## Source evidence and integration points

Paths below are relative to the repository root. These are the owning areas inspected for this plan; naming an area does not mean every state in it has been runtime-tested.

| Evidence | Source / integration point |
|---|---|
| Current one-engine presentation and naming/setup focus | `runtime/platform/vita_frontend.inc`: `SIM_GetScreensSwapped`, `DrawScreenQuad`, power-control-dependent `DrawEngine` selection |
| Current single-report touch bridge | `runtime/platform/vita_platform.c`: `sceTouchPeek`, `Vitanum_RouteCenterTouch` |
| Native overlays share one ID | `runtime/platform/resident_overlays.c`: resident image comment and `Overlay_LoadByID` |
| Battle readiness and native result mapping | `engine/src/battle/battle_subscreen.c`: `sBattleMenuConfigs`, `BattleSystem_MenuInput`, menu key/touch input |
| Bag primary list and secondary dial/pockets | `engine/src/applications/bag/main.c`: `bag_ui_main`/`item_list_border` on main layers, `DIAL_CENTER_*`, masked sub-layer hit tests |
| Party mode restrictions | `engine/src/applications/party_menu/main.c`: `SetupRequestedMode`, `CheckCancellableMode` |
| Summary page buttons and subsets | `engine/src/applications/pokemon_summary_screen/subscreen.c`: `PokemonSummaryScreen_CheckSubscreenButtonPress` and page/button tables |
| Storage grid and secondary controls | `engine/src/applications/pc_boxes/ov19_021D79F8.c`, `box_app_manager.c`, `touch_dial.c` |
| Watch lifecycle, coordinates and app availability | `engine/src/applications/poketch/poketch_system.c`: display held/tapped coordinate APIs, requested-page/app-registry checks; `engine/generated/poketch_apps.txt` |
| Auto-sampling API and latest/ring paths | `engine/src/touch_pad.c`, `engine/src/system.c`, `engine/subprojects/libntr/libraries/spi/src/tp.c` |
| Stirring and sampled flick consumers | `engine/src/overlay083/ov83_0223F7F4.c`, `engine/src/overlay115/ov115_02260CEC.c` |
| Balance and pump consumers | `engine/src/overlay116/ov116_02262A8C.c`, `engine/src/overlay117/ov117_022626B0.c` |
| Timing-sensitive Stop | `engine/src/applications/frontier/battle_arcade/main.c`: `CheckStopButtonPressed` and native timeout |
| Native dance button alternatives | `engine/src/overlay017/ov17_022492DC.c` |
| Other application owners | Per-interface paths in [the existing checklist](BOTTOM-SCREEN-CHECKLIST.md) |

This plan leaves visual styling and the watch binding open while making the behavior concrete enough to implement. Its high-risk assumptions are the sampled-touch bridge, mixed-screen information completeness and the live gesture prototypes; those need evidence before a feature is marked complete.
