# Source dependencies

The engine and SDL2 revisions are pinned by Git submodules. Additional source revisions are pinned in [tools/dependencies.json](../tools/dependencies.json). Preparation preserves an existing checkout if it is at a different revision, instead of replacing it.

The engine's bundled libntr patch is applied only after checking each file against its expected original or patched Git blob hash. `runtime/check_libntr_patch.py` verifies the resulting files.

Vita SDL2 and graphics libraries install into `toolchain/target`. Headless PC SDL2 installs into `toolchain/host-target`. Neither preparation path installs libraries into the shared VitaSDK. These directories, dependency checkouts, downloaded packages, generated resources, and build products stay outside Git.

| Component | Purpose | Source |
| --- | --- | --- |
| platinum | Original game and resource importer | [xgcModding/platinum](https://github.com/xgcModding/platinum) |
| SDL2 | Files, threads, audio, platform support | [libsdl-org/SDL](https://github.com/libsdl-org/SDL/tree/SDL2) |
| libntr, libntrsystem | Portable SDK and game support | [cybervisi0n](https://github.com/cybervisi0n) |
| libntrwifi, libntrdwc, libvct | Original communication interfaces | [cybervisi0n](https://github.com/cybervisi0n) |
| metang | Original generated constants | [lhearachel/metang](https://github.com/lhearachel/metang) |
| PicoSHA2 | Streaming SHA-256 | [okdshin/PicoSHA2](https://github.com/okdshin/PicoSHA2) |
| vitaGL | Vita graphics API | [Rinnegatamante/vitaGL](https://github.com/Rinnegatamante/vitaGL) |
| vitaShaRK | Vita shader compilation support | [Rinnegatamante/vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) |
| SceShaccCgExt | Shader compiler extensions | [bythos14/SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) |
| math-neon | ARM vector math used by vitaGL | [Rinnegatamante/math-neon](https://github.com/Rinnegatamante/math-neon) |
| ENet | Existing portable networking transport | [lsalzman/enet](https://github.com/lsalzman/enet) |

ENet uses the [official VitaSDK adaptation](https://github.com/vitasdk/packages/blob/ac2c3e5e4e35808f0fca66987b55923e16280f70/enet/enet.patch), recorded with source/result hashes in `patches/dependencies/enet-vita.patch`. It is built with 32-bit enums because its public peer structures are shared with the game SDK. The original networking code has not been verified on Vita.

Each source retains its own copyright and license notices. Distribution packaging must preserve the applicable notices and source/relinking material for the libraries it uses. No console modules or game resources are supplied by this repository.
