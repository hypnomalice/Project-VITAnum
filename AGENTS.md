# Project VITAnum

- Keep ROMs, saves, extracted game data, private mod packs (`local-mods/`), caches, and build outputs out of commits and pushes. Players supply their own supported Pokémon Platinum ROM locally.
- Run `python3 tools/check_push.py --index` before committing and enable the repository pre-push hook (`git config core.hooksPath .githooks`) before pushing.
- Keep the 720×540 central game view at x120, y2 on the Vita display. Battle side-panel work must preserve its position, dimensions, and content.
- Preserve Platinum's original assets and touch interactions. Fit platform controls around the game view.
- Keep the public repository 100% vanilla Pokémon Platinum + reusable modding infrastructure (`vitanum_mod_loader`). Do not commit third-party crossover assets or scripts.
- Never pass flag IDs `>= 2912` (`NUM_FLAGS`) to `VarsFlags_*Flag`: `VarsFlags` (940 B) sits directly before `SAVE_TABLE_ENTRY_POKETCH` with zero padding, so out-of-range flags corrupt Pokétch state. Store custom persistent flags/state in unused `u16` save vars (`VAR_UNUSED_0x40FA+`) instead.
- When modifying files inside `engine/`, sync/verify the patch set via `python3 tools/apply_engine_patches.py` before committing.
- Do not leave debug or dev-test shortcuts active in normal gameplay or tester builds (e.g., always gate Pokétch UI on `Poketch_IsEnabled`).
- Verify `MapHeaderID`, NARC index (`engine/include/constants/narc.h`), flag, and item constants directly against live headers rather than guessing or copying from older docs.
- Keep `CREDITS.md`, `THIRD_PARTY_LICENSES.md`, and `LICENSES/` accurate whenever adding or updating third-party code or dependencies.
