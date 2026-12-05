# Local integration after the build foundation milestone

The first milestone remains the published source checkpoint. This subsequent work stays local until the next major milestone.

## SDK and helper libraries

`tools/generate_sdk_build.py` selects 174 portable SDK 4 C sources from 26 original component manifests. It selects the SDK 4 branches, excludes hardware-only ARM7 modules, and retains the portable companion implementation. New manifest conditions cause generation to stop for review instead of silently selecting extra code.

Two verified source overrides correct the multiboot identifier's UTF-16 literal and use SDL's exact timer callback type. They are generated into the build tree. The original 38-file dependency patch remains intact.

`runtime/platform/registers.c` supplies the original portable register and memory storage in one translation unit, retaining the required declaration order. Initialization and frame/device behavior still belong to the Vita frontend.

The particle, signature/bignum, GDS, and lobby helper build follows the original source lists. Lobby allocator definitions use the original `LINK_PPWLOBBY` feature flag. Lobby C++03 settings remain local to those helper sources.

The upstream portable RC4 encrypt function was empty. `runtime/rc4.c` provides the byte-state and fast-state operations, preserving the original assembly's high-byte fast-state representation and original key initialization. Headless checks cover [RFC 6229](https://www.rfc-editor.org/rfc/rfc6229) reference vectors, state layout, streaming boundaries, in-place operation, and round trips. Both implementations cross-compile for ARM.

## Completed offline checks

The combined two-job Vita cross-build completed successfully with the SDK, helper, renderer, and native ROM-tool link checks enabled. `tools/check_vita_build.py --sdk --game-support --renderer --link-checks` verified all 1,020 game source objects, 174 portable SDK sources, 27 original helper sources, 12 ARM archives, the original 32-bit enum and signed-character ABI, and both ARM ELF32 hard-float ROM-tool executables. It executes none of the target binaries.

All 38 original libntr dependency-patch result hashes still match. The SDK compatibility overrides are separate generated files. The RC4 headless checks passed. Existing ROM-gate, import, and fixed-center touch checks remain recorded in [the foundation validation](VALIDATION.md).

## Integration inventory

`tools/report_link_symbols.py` inventories compiled game objects and support archives. Its report is written under the ignored build directory. This includes unused archive members and native C/C++ or kernel imports, so the unresolved list is a planning aid rather than proof that every symbol needs an implementation. It does not link or run the game.

The combined inventory inspected 1,038 artifacts and found zero duplicate strong definitions. Its 712 unresolved names include unused members and expected native imports; this count is not an executable link result.

The WiFi/DWC/VCT implementation libraries and the Vita frame/device layer remain integration work. In particular, register storage, frame timing, graphics-command dispatch, shader adaptation, presentation, input, and audio startup must be connected to the original game. These required behaviors must not be replaced with empty stubs to obtain a link.

The original WiFi transport currently selects desktop socket implementations with Windows/Linux conditionals. A Vita transport must be deliberately adapted and checked; compiling the other game sources does not establish networking support. Original communication manifests also contain hardware-only prebuilt libraries and fallback stub libraries, which must not be indiscriminately combined into the native port.

The runtime is still unverified on device. No physical Vita, Vita3K, or interactive test window is used by these checks.
