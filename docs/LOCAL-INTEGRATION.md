# Local integration after the build foundation milestone

The first milestone remains the published source checkpoint. This subsequent work stays local until the next major milestone.

## SDK and helper libraries

`tools/generate_sdk_build.py` selects 174 portable SDK 4 C sources from 26 original component manifests. It selects the SDK 4 branches, excludes hardware-only ARM7 modules, and retains the portable companion implementation. New manifest conditions cause generation to stop for review instead of silently selecting extra code.

Verified source overrides correct the multiboot identifier's UTF-16 literal and SDL's timer callback type, register the native launcher thread with the original SDK, and preserve 32-bit sound archive layouts. They are generated into the build tree. The original 38-file dependency patch remains intact.

`runtime/platform/registers.c` supplies the original portable register and memory storage in one translation unit, retaining the required declaration order. The boot frontend initializes this storage and implements frame/device behavior.

The particle, signature/bignum, GDS, and lobby helper build follows the original source lists. Lobby allocator definitions use the original `LINK_PPWLOBBY` feature flag. Lobby C++03 settings remain local to those helper sources.

The upstream portable RC4 encrypt function was empty. `runtime/rc4.c` provides the byte-state and fast-state operations, preserving the original assembly's high-byte fast-state representation and original key initialization. Headless checks cover [RFC 6229](https://www.rfc-editor.org/rfc/rfc6229) reference vectors, state layout, streaming boundaries, in-place operation, and round trips. Both implementations cross-compile for ARM.

## Completed offline checks

The combined two-job Vita cross-build completed successfully with the SDK, helper, renderer, and native ROM-tool link checks enabled. `tools/check_vita_build.py --sdk --game-support --renderer --link-checks` verified all 1,020 game source objects, 174 portable SDK sources, 27 original helper sources, 12 ARM archives, the original 32-bit enum and signed-character ABI, and both ARM ELF32 hard-float ROM-tool executables. It executes none of the target binaries.

All 38 original libntr dependency-patch result hashes still match. The SDK compatibility overrides are separate generated files. The RC4 headless checks passed. Existing ROM-gate, import, and fixed-center touch checks remain recorded in [the foundation validation](VALIDATION.md).

## Integration inventory

`tools/report_link_symbols.py` inventories compiled game objects and support archives. Its report is written under the ignored build directory. This includes unused archive members and native C/C++ or kernel imports, so the unresolved list is a planning aid rather than proof that every symbol needs an implementation. It does not link or run the game.

The combined inventory inspected 1,038 artifacts and found zero duplicate strong definitions. Its 712 unresolved names include unused members and expected native imports; this count is not an executable link result.

The subsequent boot build links 28 WiFi, 129 DWC, and 12 voice sources selected from the original manifests. Hardware-only archives and fallback socket/SSL stubs are excluded. The Vita socket adaptation follows the original POSIX code. Startup initializes disconnected state without starting network workers; no online feature is verified.

The original WiFi transport currently selects desktop socket implementations with Windows/Linux conditionals. A Vita transport must be deliberately adapted and checked; compiling the other game sources does not establish networking support. Original communication manifests also contain hardware-only prebuilt libraries and fallback stub libraries, which must not be indiscriminately combined into the native port.

## Native boot integration

The `--boot` build produces an ARM ELF32 hard-float executable, Vita SELF, and `vitanum-boot.vpk`. The VPK contains only `eboot.bin` and `sce_sys/param.sfo`. The native ROM gate verifies the player's dump before the original importer prepares local resources. Saves, synthetic user settings, extracted resources, and diagnostic captures stay under `ux0:data/VITAnum`.

The native renderer keeps one VitaGL context on the game thread and submits only the selected physical DS screen into the fixed center. It reuses the original geometry dispatch, textures, rasterization, and composition. G3 uses adapted GLSL with affine-coordinate reconstruction. G2 emits native Cg from the equivalent adapted GLSL body, with scalar sampler/order uniforms and arithmetic extraction of bounded register fields. DISPCNT is masked to the 16-bit range used by the shader; game register values remain intact.

Software EGL checks compile/link the original and adapted GLSL references and compare actual pixels across all four BG/OBJ layers, blending, brightness, and all 64 window masks. Arithmetic field extraction matches integer operations across every 16-bit register value. These are reference checks, separate from compilation of the native Cg shaders by the local Sony compiler and execution in Vita3K. The observed boot uses standard O3 shader optimization with fast math, fast precision, and fast integer options disabled. O1 produced incorrect combined-shader output even where individual probes worked; the physical GPU has not been tested.

The boot build replaces the cartridge overlay loader with reference tracking for the statically linked native image. It therefore builds 1,019 core C objects, the original field accessors separately, native overlay support, and the original trainer-AI assembly data. Inspection verifies 18 ARM archives and the full game executable. This is separate from the historical 1,020-object compilation baseline above.

An isolated Vita3K profile passes ROM verification/import, graphics/audio initialization, and original `NitroMain` startup. A continuous run submits 3,600 game frames and reaches the original Pokémon Platinum title screen with “PRESS START.” Inspected guest captures show the copyright screen, Pokémon opening logo, trainer animation, and title artwork. A recurring black/magenta artifact remains in some scenes, including part of the title. Sophie confirmed audible sound with occasional stutters. Controller/touch behavior, save round trips, gameplay, complete visual correctness, and physical Vita performance remain unverified.

The former overlay-loader assertion and later sound-code invalid read no longer occur in the observed title-screen run. The sound fix restores cartridge-compatible bank/wave layouts on 32-bit Vita. Earlier black captures also required surface synchronization in the isolated emulator. Vulkan runs the boot test; this PC's OpenGL backend crashes during graphics initialization. Neither result changes the game's VitaGL graphics API.

Vita3K testing is now authorized. The existing emulator's configuration, games, and saves are preserved. No physical Vita has been accessed. See [the isolated boot-test procedure](BOOT-TEST.md).
