# Native port plan

VITAnum uses the original game logic through the portable implementation in the pinned `xgcModding/platinum` source. The Vita target cross-compiles that C and C++ code to ARMv7. It does not run a Nintendo DS emulator.

## Display and touch

The central viewport is always 720×540 at x120, y2 on the 960×544 display. Its content, framing, and position must stay intact. Each side column is 120 pixels wide. Final side-panel artwork will be revisited after the game runtime works.

`runtime/view.c` defines the immutable viewport and maps central display touches to the original 256×192 coordinates. Its headless check covers all 522,240 display pixels, rejects the side columns and borders, and verifies that every original touch coordinate can be reached. The native input layer uses this mapping when the lower screen is displayed. Context-specific menu routing and side controls remain integration work.

In the overworld, holding a button will show the original interactive Pokétch over the center. The button is still undecided. The side columns will eventually support user-selected information.

In battle, the center keeps the original battle view. The side columns contain commands. Selecting Fight replaces those commands with four moves. Selecting Bag or Pokémon puts the corresponding original menu in the same central viewport. Touch must remain available, with coordinates routed to the original game interface.

## Game data

`runtime/supported_roms.json` is the compatibility profile used by both the Python check and the generated native header. The native SHA-256 gate streams the file in small chunks. It verifies the entire dump, its size, game code, and revision before the importer writes resources.

`runtime/assets.cpp` wraps the upstream transactional importer. The PC tool and Vita library build the same gate and import code. Extracted resources belong in the ignored local-data directory during development and in the application's data directory on Vita. They must never become repository or VPK contents.

The supported dump is English Europe revision 10. Other regions and revisions require separate compatibility work before they can be accepted.

## Runtime work

The current CMake targets build the fixed-point math, NitroSystem support libraries, native ROM gate and importer, and original game objects. The optional renderer target compiles the original rasterizer and geometry handling against VitaGL. Compiling those objects does not establish that their shaders or output work on Vita.

Game and portable SDK targets use 32-bit enums, matching the original compiler's `-enum int` setting. VitaSDK otherwise defaults to compact enums. Compile-time assertions check the enum width alongside the original integer widths and Vita's 32-bit pointers.

The local boot target links the portable SDK, communication libraries, and native frontend into the game executable. It initializes VitaGL on the game thread, adapts the original shaders, supplies register storage and timing, verifies/imports the ROM into the application data directory, and initializes controller, touch, and audio interfaces. Vita3K reaches the original `NitroMain`; this establishes startup progress, not correct gameplay or audio output. See the integration notes for current limits.

The native build uses resident overlay code rather than loading DS ARM machine code. The original game objects are already in the Vita executable, and the portable SDK maps named overlays to a single resident image. Application init/exit callbacks continue to own their original tasks, heaps, and resources. The image stays resident, including across nested users. Unloading an inactive overlay is harmless, matching the original game's contract; a shared reference count cannot distinguish aliased overlay IDs. Broader overlay transitions and static-state reuse still require gameplay testing.

Desktop GUI and inspector implementations are excluded from the Vita source list. The boot target retains the original field-system accessors from `debug_field.c` in its game-support target. Required game behavior must not be replaced by empty stubs to obtain a successful link.

The Vita patches in `patches/engine-vita-callbacks.patch` store static callback addresses in pointer-sized integers. The Bag getter preserves the existing 64-bit cancel sentinel when returning its result. The build applies these patches to the pinned engine checkout after verifying every original or already-patched Git blob hash. Unknown local changes are preserved and cause preparation to stop. Git reports the expected patched engine files as local submodule modifications; the pinned upstream commit does not change.

`patches/engine-vita-menu-values.patch` returns a menu choice's full index, matching the external-input and sound variants. Reading the pointer member of that union on 32-bit Vita would truncate 64-bit cancel/header sentinels.

## Validation milestones

1. Cross-compile the original logic and supporting libraries, verify the ROM gate, and exercise resource extraction headlessly.
2. Link a native runtime and produce a ROM-free VPK that reaches the original title and intro from supplied game data.
3. Verify overworld play, saves, audio, controller input, touch, and the held Pokétch overlay.
4. Integrate battle commands and move selection into the side columns while preserving the center.
5. Check other menus and game modes, performance, suspend/resume, and longer play sessions.

Only major milestones are pushed. Build success, headless checks, visual correctness, and gameplay verification are recorded separately. Sophie has authorized Vita3K testing in an isolated local profile. The physical Vita remains unavailable and must not be accessed.
