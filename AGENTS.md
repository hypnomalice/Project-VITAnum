# Project VITAnum

- Push to `hypnomalice/Project-VITAnum` only at major milestones. Routine edits and branding changes stay local until a milestone is ready.
- Keep ROMs, saves, extracted game data, mockup source sheets, caches, and build outputs out of commits and pushes. The player supplies the supported ROM locally.
- Run `tools/check_push.py --index` before committing and use the repository pre-push guard before every push.
- Keep the 720×540 central game view at x120, y2 on the Vita display. Battle side-panel work must preserve its position, dimensions, and content.
- Preserve Platinum's original assets and touch interactions. Fit platform controls around the game view.
- The physical Vita remains occupied by the NieR work and must not be accessed. Sophie has now authorized Vita3K boot testing. Keep routine builds and checks headless, use two low-priority build jobs, and keep this boot-integration work local and offline.
