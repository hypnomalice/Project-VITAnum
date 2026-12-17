# VITAnum next session — 10 December 2026

Sophie explicitly deferred the following work until resuming tomorrow. Stop implementation at this checkpoint. No reminder or unattended job was requested.

## Baseline and safety

Physical Vita: v86 installed and executable readback verified. The install left save.bin unchanged, trashed its staged VPK, and did not launch VITANUM01. Current code: K:\Platinum Vita. Native build mirror: /home/sophie/.cache/vitanum/swap-20261208. SDK: /home/sophie/.cache/nier-vita/agent-standard-2026.08/vitasdk.

v86 contains the actual rounded pixel Pokétch case, raised original right buttons, black/grey straps, LCD-only transparency and separate CPU watch raster path. It also contains the 290-tile native Battle Tower lobby dev room (previously 115), all six activity/return actors, native PC, 4x4 50:50 Rattata/Starly grass, Dialga, and field-only L+Start → Teleport to dev room.

Keep the watch design and dev room. Prior rollback: local-data/rollback-v85-before-watch-20261209. Before editing next session, create and verify a new v86 VPK/source/symbol rollback. Preserve dirty and unrelated work. Do not reset dependencies. Never auto-launch VITANUM01, never directly write ux0:data/VITAnum/save.bin, never close a running game without Sophie's instruction. Read-only captures/log pulls are authorized. Use one paired VitaClient session. Install code only, verify executable and unchanged save, trash the staged VPK. Never touch NieR.

## First: fix Pokédex and Pokémon Summary

Reported on v86: Pokédex browsing is still very slow; checking a Pokémon brings up the old UI; black squares appear when exiting. Summary changes/shrinks across navigation and can crash. Slowdowns also occur elsewhere. These are unresolved physical-hardware reports; prior host checks did not establish game stability or FPS.

Source-confirmed Summary defect: engine/src/applications/pokemon_summary_screen/window.c, PokemonSummaryScreen_RemoveExtraWindows calls Windows_Delete but does not null extraWindows or clear numExtraWindows. AddExtraWindows returns without creating windows on normal Condition/Exit pages. runtime/platform/wide_menu_view.inc then iterates the retained count/pointer in its custom renderer, including Exit. Fix ownership/reset and add an ASan regression that frees a real allocation before entering a page with no extra windows. Confirm native game call sites and all modes before changing behavior.

Source-confirmed layout switch: Vitanum_WideSummaryFrame sets custom only on Info/Skills/Memo/Exit AND state 2 or 15. The renderer switches to a centered original frame in other animation/detail states. Keep one scale/portrait anchor and coherent Platinum panels throughout transitions and across pages. Preserve move details/swapping, ribbons, condition/Poffin mode, eggs and original animations.

Source-confirmed Pokédex coverage gap: browsing is the only widescreen view. ov21_021D5AEC.c ov21_021D61D8 clears the entire wide view when list resources are freed, so the next entry/other page falls back to the old presentation. Distinguish list resource teardown from the full application lifetime; clear every borrowed Sprite pointer BEFORE native deletion. Hold a stable widescreen owner until PokedexGraphics_Free. No implementation of this fix has been made yet.

Possible exit-corruption source to audit: vita_frontend.inc reuses sNativeSceneTexture when the previous frame had G3 draws and the next has none, without a menu-transition generation check. Vitanum_SetMenuScreen currently only changes a bitmask. Invalidate presentation caches on screen/owner/context transitions; do not present freed/stale menu inputs. This is a hypothesis, not a proven cause of the black squares. Also inspect GPU texture lifetime, allocation initialization, blend/viewport state and texture-ring reuse.

Useful hooks: PokedexGraphics_Init/Free and PokemonGraphics_UpdateSprites in engine/src/applications/pokedex/pokedex_graphics.c; central update is called after all PokedexUpdater_UpdateGraphics calls in pokedex_main.c. Native entry navigation buttons are in ov21_021E29DC.c: ov21_021E3AF0 creates six Sprite pointers in UnkStruct_ov21_021E3900. ov21_021E3BC0 deletes them; ov21_021E3FE4 hides Forms when unavailable. Native centers are (28,24),(68,24),(108,24),(148,24),(188,24),(228,24), sprite Sub y includes +192. If exposing these in a footer, preserve their legal actions, visibility, live poses and touch targets. Other entry subpages have essential native controls (cry adjustors, search filters, etc.); do not silently discard them.

Post-catch registration already has an accepted native checkerboard extension: battle_script.c sets menu-screen bit 2 around ov21_021E8D48. Preserve this behavior while fixing full Pokédex browsing/entry. Avoid treating registration as normal list browsing.

## Deep performance / stutter audit

Profile real Vita overworld, battle, battle Bag, field Bag/Party, Summary, Pokédex and Pokétch. Separate CPU game/update time, native raster, custom UI paint, resource I/O, GPU submission/waits and frame pacing. Fix measured hot paths and lifetime faults; do not infer hardware performance from Vita3K. Prefer correct caching and less duplicate work to reduced animation rates, skipped logic or arbitrary timing changes.

Current wide UI hot paths: wideBackground hashes all 512 palette bytes and 32 KiB tiles, then can call fieldBg/getter APIs for each of 94,656 pixels on a rebuild. Native palette animation can make irrelevant changes invalidate the whole background. wideDexCard rasterizes the same original plates via fieldSprite every frame; the original full Main G2 capture separately rasterizes those cards again. Footer and window paths repeatedly decode tiles and perform per-pixel clipping. Explore exact caches of consumed sprite/cell/palette/tile data and clipped row writes; preserve every original animation and label update. Avoid sampled hashes that miss real updates.

The main wide-menu capture unconditionally takes the expensive original G2 compositor path (sWideMenuRaster branch). A carefully guarded 1-sampler layer path may be useful for simple native menu states, with original fallback for windows, semitransparent OBJ and nontrivial blends. Correct premultiplied G3 alpha, layer tie priorities, original BLD targets and fade behavior are required; do not bypass these for speed. This is an investigation idea, not an implemented or approved fidelity compromise.

Latest read-only pull: E:\Documents\ChatGPT\Plugins\outputs\vitanum-menu-regressions-v86-20261209. The newest screenshot, 2026-12-09-040103.png, shows the Bidoof entry in the original centered view with black sides. The second screenshot is an older Summary shot from 02:09, not new evidence. Pulled boot/profile/area logs only cover the latest title/startup session (~20 seconds), with no Summary/Pokédex scene windows or fault callsite. They do not quantify the reported menu slowdown or explain the crash. Ask for a fresh reproduction/log pull only when needed; do not call those startup logs a before/after benchmark.

No runtime/source edits, new build, installation or gameplay test were made during the v86-menu investigation before this checkpoint. Only read-only inspection, screenshot/log pulls and helper/handoff files were created.

## Next: dual-screen features on one Vita screen

Sophie's classification is a starting point. Verify native callbacks, essential information, touch and return flow before assuming no redesign is needed.

Bottom screen focused on top, preserving native artwork and direct touch where all essential interaction is there:
- Underground mining (mining.c): pick/hammer and digging wall.
- Poffin cooking (overlay083): stirring pot.
- Trainer Card / badge polishing (trainer_case).
- Town Map / Fly (town_map).
- All 23 Pokétch apps: existing toggle overlay; verify every app.
- Ball Capsules / Seals and Dress-Up (overlay076, overlay022): native drag/placement; verify access to the top preview.
- Trainer signature (signature.c), numeric keypad (unk_020890F4.c), Scratch-Off Tickets (overlay111), Easy Chat (easy_chat.c).
- Battle Arcade roulette: native stop button, optionally Cross.
- Generic Yes/No and tutorial touch prompts (yes_no_touch_menu.c, rowan_intro_app.c): original controls and A/B.

Actually need a unified widescreen layout or explicit access to both information sets:
- Battle Party and Battle Bag: use accepted party-widescreen.png / bag-widescreen.png references, not a fresh design.
- Field Party, Field Bag and Summary: preserve approved original Platinum styling, all features and native animations.
- PC storage (pc_boxes): 30-slot box plus selected Pokémon stats/moves, naturally side by side.
- Pokédex: entry/sprite and browsing/search; preserve native pages and legal controls.
- Underground radar: map plus radar tap, with a deliberate toggle or side-by-side view.

Start with Poffins, mining, scratch card and Yes/No flows after the menu stability/performance fixes. Use the dev room for native application testing. Restore the correct field/battle screen, camera, touch ownership, input history, fade and audio on every exit/cancel/failure.

## DS accuracy is the priority

Use original Platinum assets, fonts, palette, glyph sizes, animation timing, gameplay state, legal actions and native transitions. Preserve window masks, alpha blending, OAM/BG priority, master brightness and fade timing. Keep normal movement/battle speed: original 30 game updates/s with 60 VBlanks; no un-interpolated 60 Hz game-speed change. Test raster/state ownership and memory lifetimes, not just still mockups. Preserve the established battle viewport and battler positions. Widescreen extensions must feel like the original panels and scene, not stretched complete screens or disconnected new decoration.

Build with two low-priority jobs. Keep work local until a genuine major milestone; no commit or push has been requested. Keep ROMs, saves, extracted art and build outputs out of commits.

## Quick 3D resolution test after the Git checkpoint

At Sophie's request, the existing `ux0:data/VITAnum/g3-lowres.enabled` flag was uploaded and read back successfully after commit 0367a5e. The installed executable remains verified v86. On the next launch, 3D uses 512x192 per screen instead of 512x384; UI buffers remain unchanged. No game was running or launched, and save hashes were unchanged. No QA-resolution overrides were present. Record: `local-data/reports/lowres-test-20261209/enabled.json`. Account for this flag before comparing performance against the normal-resolution baseline. Reverting the test means removing only this flag and relaunching; no save or binary replacement is needed. This operational note was added locally after the pushed checkpoint.

## VPK artwork selected on 2026-12-09

User-selected Pokemon Platinum shell artwork is now copied under `runtime/branding/sce_sys` and included by `runtime/boot.cmake`. Both emulator preparation tools accept and preserve the complete shell artwork set. `local-data/candidate-v86-branded-vita.vpk` is ready for the next install; its executable and SFO are identical to v86. Not installed on the physical Vita. Original v86 VPK and source artwork are preserved. See `local-data/reports/branding-20261209/package.json` for verified hashes.
