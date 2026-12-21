# Build foundation milestone

Recorded on 2026-12-05. These checks used background builds and headless PC tools. Neither the physical Vita nor Vita3K was used.

## Native compilation

- Engine source pinned to `4c16eec561f28e61df264cf1a78f15e2c25cb945`.
- SDL2 source pinned to `0000a4b07a9cf42ec8327bc2a5e466253a432b49`.
- VitaSDK GCC 15.2.0 compiled all 1,020 selected original game C sources.
- Compile-time checks passed for 32-bit pointers and enums, signed `char`, and original integer widths. The ABI object records ARMv7-A, hard-float VFP arguments, and integer-sized enums.
- Original fixed-point math, NitroSystem support, audio synthesis, renderer code, ROM gate/importer, and viewport libraries build for ARM.
- The checksum and import link-check tools link as ARM ELF32 executables. They were inspected without being executed on Vita.

The renderer check establishes C/C++ API compatibility with VitaGL. Its GLSL shaders still require adaptation and device validation. The remaining NitroSDK system libraries and platform/frontend implementation are needed before the game executable can link.

Upstream compiler warnings remain, including legacy pointer casts and header syntax. Successful compilation is not gameplay or binary-resource compatibility verification.

## Headless checks

- Both validators accepted the supported Europe English revision 10 dump using its complete SHA-256.
- The native gate passed ten hash/rejection fixtures, including streaming boundaries, standard SHA-256 inputs, and a forged dump with the correct size and header. Missing files were reported correctly. The importer rejected the forged dump before creating output.
- The shared import pipeline extracted 343 resource files totaling 100,098,964 bytes. Every file matched the initial extraction byte for byte.
- The fixed viewport/touch check covered all 522,240 display pixels. Side columns and borders were rejected, central coordinates stayed in range, and all 49,152 original touch coordinates remained reachable. This module still needs connection to the frame loop and menu routing.
- The repository guard rejected the actual ROM, renamed ROM headers, title-hidden NDS data, a renamed ARM build, and a renamed archive. Project documentation and the supplied logo passed.

## Remaining verification

Game boot, scene rendering, audio playback, controller and physical touch behavior, saving/loading, suspend/resume, and performance remain unverified. There is no playable VPK in this milestone. ROMs, extracted assets, saves, and build products are excluded from the repository.
