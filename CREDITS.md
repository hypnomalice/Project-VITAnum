# Credits & Acknowledgments

Project VITAnum is a non-commercial, fan-made PlayStation Vita port of *Pokémon Platinum*. This repository contains **only port source code, patches, build tooling, and documentation**—no copyrighted Nintendo DS ROMs or proprietary game assets are included. Players must supply their own legally obtained *Pokémon Platinum* ROM dump.

---

## Original Game

- **Pokémon Platinum Version** — © Nintendo / Creatures Inc. / GAME FREAK inc. Project VITAnum is an unofficial, non-commercial port project and is not affiliated with or endorsed by Nintendo, Creatures Inc., or GAME FREAK inc.

---

## Upstream Decompilation & Portable Engine Base

- **[xgcModding/platinum](https://github.com/xgcModding/platinum)** — Upstream asset-free C port base (`engine/` submodule).
- **The Pokémon Platinum Decompilation Community (`pret/pokeplatinum` contributors)** — Original reverse-engineering and decompilation work that made portable builds possible.
- **cybervisi0n** — Drop-in Nintendo DS library implementations:
  - [`libntr`](https://github.com/cybervisi0n/libntr) (MIT)
  - [`libntrsystem`](https://github.com/cybervisi0n/libntrsystem)
  - [`libntrwifi`](https://github.com/cybervisi0n/libntrwifi)
  - [`libntrdwc`](https://github.com/cybervisi0n/libntrdwc)
  - [`libvct`](https://github.com/cybervisi0n/libvct)
- **lhearachel** — [`metang`](https://github.com/lhearachel/metang) (Apache-2.0).

---

## PlayStation Vita Toolchain & Runtime Libraries

- **[VitaSDK](https://vitasdk.org/)** & **taiHEN** maintainers — PlayStation Vita open-source toolchain, stubs, and packaging utilities.
- **Rinnegatamante** — [`vitaGL`](https://github.com/Rinnegatamante/vitaGL) (LGPL-3.0), [`vitaShaRK`](https://github.com/Rinnegatamante/vitaShaRK) (LGPL-3.0), and the Vita port of [`math-neon`](https://github.com/Rinnegatamante/math-neon) (MIT, originally by **Lachlan Tychsen-Smith**).
- **bythos14** — [`SceShaccCgExt`](https://github.com/bythos14/SceShaccCgExt) (GPL-3.0).
- **Sam Lantinga & libsdl-org** — [`SDL2`](https://github.com/libsdl-org/SDL) (zlib License).
- **Lee Salzman** — [`ENet`](https://github.com/lsalzman/enet) (MIT).
- **okdshin** — [`PicoSHA2`](https://github.com/okdshin/PicoSHA2) (MIT).
- **Ivan Roberto de Oliveira (`StrikerX3`)** — [`nds-interp`](https://github.com/StrikerX3/nds-interp) (MIT), vendored in `runtime/platform/third_party/nds_interp/` for hardware-accurate DS polygon/texture interpolation reference.
- **Sean Barrett (`nothings`)** — [`stb_vorbis.c`](https://github.com/nothings/stb) (Public Domain / MIT), vendored in `runtime/third_party/stb_vorbis.c`.

---

## Bundled Engine Build Tools (`engine/tools/`)

- **`nitrogfx`** — YamaArashi, red031000 (MIT).
- **`nitrobtx`** — nitrobtx authors (GPL-3.0).
- **`nitrosfx`** — h2o-DS (LGPL-2.1).
- **`pugixml`** — Arseny Kapoulkine (MIT).
- **`optparse`** — Christopher Wellons (Unlicense).

See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for full open-source license notices and repository references.
