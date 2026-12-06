# Bottom-screen interaction checklist

Source audit for Project VITAnum, 5 December 2026. This inventories interfaces that need a visible input surface or an input adapter. It is not a claim that these features have been playtested or already ported.

The [implementation plan](BOTTOM-SCREEN-IMPLEMENTATION-PLAN.md), reviewed offline on 6 December, proposes a layout and input route for every interface below, including the full Pokétch list, shared input architecture, priorities and acceptance checks. These proposals are not implemented-status updates.

The fixed central viewport remains 720×540 at x120, y2. Showing an application's original lower screen there changes which screen is presented, not its viewport dimensions. Mixed interfaces need both useful information and their controls preserved; blindly switching every application to the lower screen will not solve them all.

## Confirmed in the current PC test

- Original title → Start → New Game → Rowan works.
- Rowan's Poké Ball step says “Tap the screen to open the Poké Ball.” A central tap targets the original ball button; Sophie confirmed Buneary appears.
- The original naming keyboard automatically occupies the central view and receives touch. Sophie confirmed keyboard and touch work. Its application exit restores the prior view; native logs recorded player and rival naming entering/exiting.
- The first-run setup contains Text Speed (Normal, Slow, Fast, Instant) and three Placeholder settings, each with four Placeholder values. It stores selections locally and reapplies text speed after New Game clears save options.
- The first Instant implementation froze Rowan because static-label printing returned a sentinel that dialogue treated as a task ID. The current build uses an asynchronous instant-dialogue path, retaining page waits and callbacks. Sophie confirmed Instant now progresses through Rowan and the ball step.
- Native logs measure approximately 30 game updates/s and 60 presentation frames/s. Movement and battle defaults are x1. Earlier 60-frame presentation measurements alone did not establish correct game speed.

## Interfaces to handle

“Buttons also work” refers to the original interface's main operation, not every auxiliary gesture. A feature may still need its lower-screen graphics even with a button alternative.

| Interface | Input/display behavior to preserve | Main source area | Current Vita status |
|---|---|---|---|
| Rowan's introductory control help | Touch yes/no prompts as well as button dialogue | `src/applications/rowan_intro/rowan_intro_app.c` | Ball step adapted; other tutorial touch prompts need routing |
| Rowan's Poké Ball | Tap the ball's button | Same | Adapted and user-confirmed |
| Shared naming keyboard | Player, rival, Pokémon nicknames, PC boxes, groups, Pal Pad entries and Shaymin's gratitude text; letters, pages, delete and OK. Buttons also work | `src/applications/naming_screen.c`, `include/applications/naming_screen.h` | Automatic presentation and touch confirmed |
| Battle commands | Fight, Bag, Pokémon, Run and special battle commands | `src/battle/battle_subscreen.c` | Original-asset side prototype tested in isolated native fixtures; learning Yes/No and replacement/decline tested; Pal Park/recording Stop adapters host-tested only |
| Battle move/target selection | Four moves, PP/type display, cancel, target selection in multi-target battles | Same, `src/battle/battle_controller_player.c` | Four populated cards, empty slots, single/group/ally targets, invalid-target rejection and Cancel tested in unsaved native fixtures; fainted-target and other special states pending |
| Battle Bag | Pockets, items, quantities, item targets, back/cancel | `src/battle_sub_menus/battle_bag.c` | Original lower interface automatically centered; touch pocket/back/return tested with empty pockets; populated item/target flows pending |
| Battle party | Switches, replacement after fainting, selection and cancellation | `src/battle_sub_menus/battle_party.c` | Original lower interface centered; Summary/moves/back and active-Pokémon rejection tested; actual switches and forced replacement pending |
| Field Bag | Pocket changes, list/scroll controls, item operations, registered items and submenus; buttons also work | `src/applications/bag/main.c` | [Native side controls](FIELD-BAG-CONTROLS.md): eight empty pockets, held Back/Confirm, center preservation and battle return tested; populated items/dialogs and restricted callers pending |
| Field party menu | Pokémon selection, switching positions, item/field-move actions and context menus; buttons also work | `src/applications/party_menu/main.c` | [Side controls](FIELD-PARTY-CONTROLS.md): one-member selection/Summary, action menu, held contact and caller returns tested; multi-member switching/items/field moves and restricted callers pending |
| Pokémon summary | Page buttons, Pokémon changes, moves and their ordering/detail; Chatot-related controls are in this interface family | `src/applications/pokemon_summary_screen/` | [Side page/navigation controls](FIELD-PARTY-CONTROLS.md): Info/Memo/Skills/Moves, details/reorder/restore and party return native-tested; Eggs, contest/ribbons, restricted callers and microphone pending |
| Pokédex | List navigation, sorting/search, information pages, forms, size comparison and cry-analysis controls | `src/applications/pokedex/` | Pending |
| PC Pokémon storage | Selection/movement, box changes, touch dial, item/marking operations and related submenus | `src/applications/pc_boxes/` | Pending; mixed information/control screens |
| Town Map / map selection | Map navigation, touch selection/scrolling and destination interfaces; keep Fly's destination UI accessible | `src/applications/town_map/` | Pending |
| Trainer Card / badges | Card interactions, badge tapping/polishing and related controls | `src/applications/trainer_case/main.c` | Pending |
| Trainer signature | Freehand drawing, erasing and completion | `src/applications/signature.c` | Pending; continuous sampled strokes required |
| Easy Chat | Phrase/category/word selection for greetings, Mail and other callers; buttons also work | `src/applications/easy_chat/main.c` | Pending |
| Numeric/code entry | Keypad and code-entry controls used by callers | `src/unk_020890F4.c`, `src/unk_02089604.c` | Pending |
| Ball Capsules / Seals | Select capsules and seals, position/drag them, preview and confirm | `src/overlay076/` | Pending |
| Dress-up / accessories | Accessory selection, placement/dragging, background/photo-related controls | `src/overlay022/` | Pending |
| Super Contest Visual round | Dress-up/accessory surface and associated choices | `src/overlay017/`, `src/overlay022/` | Pending |
| Super Contest Dance round | Direction/timing controls. The source explicitly supports A/B/X/Y or directions as alternatives to touch | `src/overlay017/ov17_022492DC.c` | Pending; preserve both input methods |
| Super Contest Acting round | Move/judge selection and associated round/result controls | `src/overlay017/` | Pending |
| Poffin cooking | Continuous circular stirring, direction and speed changes; preparation/berry choices | `src/overlay083/` | Pending; cannot be reduced to a single tap |
| Poffin Case / berry-related screens | Poffin selection and feeding flow, berry tag navigation and linked menus | `src/applications/poffin_case/`, `src/applications/berry_tag.c` | Pending |
| Underground radar | Tap/pulse and location controls on the Underground's secondary interface | `src/underground/manager.c`, `src/underground/mining.c` | Pending |
| Underground mining | Pick/hammer choice and wall hit coordinates; message controls also accept buttons | `src/underground/mining.c` | Pending |
| Underground trap recovery | Touch/scrubbing interactions, including clearing smoke | `src/underground/traps.c` | Pending; some trap mechanics also involve non-touch inputs |
| Secret Base decoration | Selection, positioning and confirmation of decorations | `src/underground/base_decoration.c` | Pending |
| Battle Arcade roulette | Touch the stop button. The existing game also has a timeout; timeout is not a replacement for the player's stop control | `src/applications/frontier/battle_arcade/main.c` | Pending |
| Other Battle Frontier selection screens | Factory rentals/swaps, Hall choices, Castle menus and record views must retain the information needed for their button-driven choices | `src/applications/frontier/`, `src/overlay104/` | Presentation audit still needed; not all are touch-dependent |
| Scratch-Off tickets | Ticket/panel selection and scratching the surface | `src/overlay111/ov111_021D0D80.c` | Pending; continuous drag input |
| VS. Recorder / Global Terminal interfaces | Battle video and record browsing, rankings, shared box/dress-up displays and their selection controls | `src/overlay061/`, `src/overlay062/` | Pending; local viewing and network operations need separate tests |
| GTS / trade interfaces | Trade/search/deposit selections and avatar-related controls | `src/gts_application/`, `src/overlay088/`, `src/overlay098/` | Pending; networking unverified |
| Geonet / globe | Drag/rotate/select locations and countries | `src/overlay069/`, `src/overlay092/` | Pending |
| Spin Trade | Circular stylus motion and the exchange interface | `src/overlay109/ov109_021D0D80.c` | Pending; multiplayer unverified |
| Union Room / Wi-Fi Club | Trainer cards, phrase/choice prompts, friend/member lists and activity menus | `src/overlay056/`, `src/overlay065/` and shared applications | Pending; multiplayer unverified |
| Wi-Fi Plaza | Touch Toys, visitor controls and related interactions | `src/overlay070/` | Pending; networking unverified |
| Footprint board | Stamp/board interaction | `src/overlay113/` | Pending |
| Swalot Plop | Flick berries with direction/speed | `src/overlay115/` | Pending |
| Mime Jr. Top | Continuous stylus motion/balancing | `src/overlay116/` | Pending |
| Wobbuffet Pop | Repeated pumping strokes, while retaining the upper-screen game information | `src/overlay117/` | Pending; needs both information and touch surface |
| Generic yes/no and touch prompts | Shared hitboxes used by multiple applications, plus touch-aware message advancement | `src/yes_no_touch_menu.c`, `src/render_text.c` | Must be checked per caller/context |
| First-run settings (VITAnum addition) | Four settings, their choice lists and Continue; touch or arrows/A | `runtime/platform/first_run.c` | Implemented; Instant dialogue progression confirmed |

## Pokétch

The entire watch needs the planned hold-to-show interactive overlay, including its app-switch buttons. Viewing an app must not send taps through to the underlying world. Release/drag events and the app's own touch coordinates matter as well as initial taps.

The source enumerates these 25 apps in `engine/generated/poketch_apps.txt`; app code is under `engine/src/applications/poketch/`.

| # | App | Input to preserve |
|---|---|---|
| 1 | Digital Watch | Touch backlight interaction |
| 2 | Calculator | Number/operator keys |
| 3 | Memo Pad | Drawing and erasing |
| 4 | Pedometer | Counter/reset control |
| 5 | Pokémon List / party status | Pokémon taps and reactions |
| 6 | Friendship Checker | Pokémon touch/hold interactions |
| 7 | Dowsing Machine | Tap location and scan pulse |
| 8 | Berry Searcher | Map touch/refresh behavior |
| 9 | Day-Care Checker | Touch refresh/check behavior |
| 10 | Pokémon History | Pokémon icon taps |
| 11 | Counter | Increment control |
| 12 | Analog Watch | Touch/backlight behavior |
| 13 | Marking Map | Select and drag markers; keep location/roamer display |
| 14 | Link Searcher | Search/start control |
| 15 | Coin Toss | Tap to toss |
| 16 | Move Tester | Select types/controls |
| 17 | Calendar | Touch day markings |
| 18 | Dot Artist | Edit the pixel grid |
| 19 | Roulette | Draw/edit and spin/stop controls |
| 20 | Trainer Counter | Pokémon/record display taps |
| 21 | Kitchen Timer | Set/start/stop timer |
| 22 | Color Changer | Select the watch color |
| 23 | Matchup Checker | Pair selection/checking |
| 24 | Stopwatch | Start/stop/reset; present in code but not normally obtainable |
| 25 | Alarm Clock | Set time and enable/disable; present in code but not normally obtainable |

The last two should not silently become normal unlocks just because the port supports them. Their unobtainable status is also documented in the [Pokétch reference](https://bulbapedia.bulbagarden.net/wiki/Poketch#Stopwatch).

## Source-only and display-only cases

- Wireless drawing canvas: `src/overlay058/ov58_021D0D80.c` has actual sampled drawing input and a script launch route (`ScrCmd_0AC`). Keep it in the compatibility inventory; whether ordinary retail gameplay can reach that route remains unverified.
- Extra/unused Pokétch implementations (`backlight_toggle`, `unused/2`) are not additional normal retail apps.
- Starter selection initializes touch sampling, but the inspected selection code uses left/right and A. It should not be classified as a mandatory stylus step solely because of that initialization.
- Credits likewise initialize touch sampling; this alone is not evidence of a required touch interaction.
- Some diplomas, result pages and other views accept a tap to dismiss. Keep these convenience inputs when the view is shown, rather than treating each as a new gameplay system.
- Original Nintendo WFC configuration and communication dialogs need their own platform review. Routing a touchscreen does not establish that networking works.

## Audit method and remaining validation

Searched game C sources for direct `gSystem.touch*`, `TouchScreen*`, `TouchPad*`, `TP_*`, and sampled-buffer input, then followed indirect Pokétch display/button APIs and named overlay resources. The initial broad search recorded 132 source files, including helpers and initialization-only references, in the ignored local report `local-data/reports/touch-source-inventory.json`. This is a static source inventory, not a count of 132 different player features.

The major remaining adapter types are: a focused lower-screen application; side controls while preserving the battle/information view; the held Pokétch overlay; and continuous coordinate input for drawing, dragging, stirring, scratching and flicking. Every implementation needs a return-path check so closing a menu restores the correct screen and touch target.

No physical Vita or networking was used for this audit or the current PC tests.
