# Project VITAnum

- Keep ROMs, saves, extracted game data, private mod packs (`local-mods/`), caches, and build outputs out of commits and pushes. Players supply their own supported Pokémon Platinum ROM locally.
- Run `python3 tools/check_push.py --index` before committing and enable the repository pre-push hook (`git config core.hooksPath .githooks`) before pushing.
- Keep the 720×540 central game view at x120, y2 on the Vita display. Battle side-panel work must preserve its position, dimensions, and content.
- Preserve Platinum's original assets and touch interactions. Fit platform controls around the game view.
- Keep the public repository 100% vanilla Pokémon Platinum + reusable modding infrastructure (`vitanum_mod_loader`). Do not commit third-party crossover assets or scripts.
