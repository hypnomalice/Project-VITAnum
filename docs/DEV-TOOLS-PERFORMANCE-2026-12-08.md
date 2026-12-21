# V77 developer menu and performance comparison

## Hardware findings

Sophie confirmed the v76 post-catch Pokedex entry looks good on the physical Vita. V77 preserves that extension byte-for-byte.

The latest pulled v76 hardware capture is in local-data/reports/battle-performance-20261208/1796755429440590861. Window labels identify the scene/map at the end of each one-second window and can include entry/exit work. These are completed game/render updates and wall-clock phases, not LCD scanout FPS or isolated GPU timings.

- Battle:62 windows over62.4s,29.62 updates/s, three frames over100ms; longest233.6ms.
- Battle submenus:only two windows over2.0s,35.46 updates/s, one183.5ms long frame. Too little data to describe every submenu.
- Field/other:121 windows over135.2s,25.01 updates/s including loading/menu transitions and stalls. Around the Route201/Sandgem boundary the trace records6.423s,5.505s and3.086s frames, followed by resumed progression. This sampled run recovered; it does not prove every reported freeze is temporary.
- Recorded zone-change breadcrumb stages complete in a few milliseconds. Some slow-frame records report no new filesystem opens/misses; the cause of the multi-second rendering stalls is not established.

## Performance changes

The profile.enabled flag previously enabled both the deferred CSV and legacy synchronous diagnostics: main-loop spike dumps (including a walking-history dump), per-second G3 output and per-second command-list output. That made the diagnostic setup a possible additional source of SD contention and timing disturbance. The legacy streams now require a separate verbose-profile.enabled flag. The normal profile.enabled CSV and watchdog retain the existing background writer. This is a correction to measurement overhead, not proof that every earlier hitch was caused by logging.

The battle-submenu exception that requested60Hz logic is removed. All ordinary gameplay and battle menus now use the existing fixed30Hz game-loop target. This avoids requesting inconsistent30-60Hz menu updates on a port without60Hz logic interpolation. Existing VBlank pacing remains; no graphics, resolution, sprite placement, or healthbox art is changed.

Scene5 in the CSV identifies the developer overlay. Scene0 field/other,1 battle,2 battle submenu,3 shop and4 registration retain their meanings.

## L-shoulder developer menu

L opens a native480x272 pixel buffer rendered at exactly2x using the original game font. D-pad selects; the configured confirm button applies; the configured back button or L closes. Gameplay tasks pause while the overlay is open. The opening/closing press is consumed and a release gate prevents it leaking into gameplay. The roughly510KiB CPU pixel buffer is allocated only while open, avoiding enlargement of the executable's loader segment; it is freed on close. The overlay is available from overworld and battle contexts, with title/intro/naming/Pokedex and unsupported field-menu contexts excluded.

- Reset Pokedex clears seen/caught data while retaining the existing obtained/National Dex unlock flags.
- Fill Pokedex marks all493 species seen and caught using native Pokemon/Dex APIs and obtains the National Dex. It does not manufacture a full collection of alternate forms or add Pokemon to the party/PC.
- 999 of every bag item adds/refills all444 valid bag items, including TMs/HMs and key items. Unused IDs and the Safari Ball (which uses a separate Safari counter) are excluded. Native item-pocket metadata verifies all444 fit the original pocket capacities. Existing registered-item selection is retained; no bag/save ABI change is used. Unexpected full/invalid pockets are bounded and reported rather than overwritten.
- Infinite HP suppresses negative player-side HP updates and their healthbar animation; direct KO effects are intercepted before the faint flag, restoring through the ordinary gauge message. Field party HP is replenished while enabled. Opponents are unaffected.
- Infinite PP restores native maximum PP with PP Ups on the player side, prevents ordinary move consumption, and updates an already-open move menu's displayed PP. Other PP reductions are replenished on the next battle tick.
- 100% catch rate applies to otherwise eligible wild catches; original trainer/link restrictions remain.
- Max money uses the native trainer-money clamp.

HP,PP and catch-rate flags default OFF on a fresh process and are not persisted. Dex/items/money actions are disabled during battle because battle owns separate data copies; use those actions from the overworld. Developer actions edit RAM and never call saving or directly open/write save.bin. They can become persistent when the player chooses to save through the original game.

## Validation and limits

The actual pure input-state header passes host-C checks for context-gated opening, every action, battle restrictions, default-off toggles, wrap navigation, held-key suppression, and closing-key isolation. A source contract checks diagnostic-flag separation and absence of direct file/save writes in developer actions. All444 bag item assignments fit capacities: items162/165,medicine38/40,balls15/15,TMs100/100,berries64/64,mail12/12,battle items13/30,key items40/50. The compiled Pokemon alignment regression retains party,PC and daycare layouts with no unsafe8-byte nickname vector access.

The final ARM build/link check covers1019 original game sources and18 archives, plus the existing per-PT_LOAD48MiB Vita loader budget. An initial static debug pixel buffer exceeded that budget; the final on-demand allocation resolves it without raising the loader limit. Existing unrelated terrain patch-base drift is preserved by the established manifest guard; no unknown engine edits were reset or discarded. Changed engine files are captured in their existing owning patches, with the new battle-controller hook in engine-vita-dev-tools.patch.

Hardware developer-menu operation, cheat behavior, and actual frame-pacing improvement still require a manual physical-Vita playtest. Vita3K was not used to claim performance or crash correctness for this candidate. Never automatically launch VITANUM01 or write ux0:data/VITAnum/save.bin. Installation verifies the executable and before/after save hashes, and trashes only its own staging VPK.

## Installation result

V77 installed successfully; installed executable readback SHA256 matches 82edc18624aba391f2415c83d07d7d4c882800f1991725acff371433f52b1ef9. Save hashes before/after match. This update's staged VPK was trashed. VITAnum was not running at installation preflight, so no live game session was closed. It was not automatically launched. Manual hardware validation remains pending.
