# Performance pass — candidate v81

Baseline is v80. A verified code rollback is at local-data/rollback-v80-before-performance-20261208/candidate-v80-vita.vpk. Its executable SHA-256 is e45abd84356984e23c8c857f64545db4387dc783c55afd5068a97c9363bd5d5b. The same directory contains executable/debug symbols, root and engine diffs, and a verified source-before.zip with 102 baseline files. No save is included or required for rollback. Installing the v80 code-only package restores the executable while keeping current save progress; never replace save.bin to roll back a code build.

## Changes

- Avoid DrawEngine and native-scene presentation while the new field menu provides a valid opaque fullscreen canvas. Original game tasks, sprite clocks, IRQ/VBlank callbacks, palettes and fade registers still execute. Special 3D form-change fallback retains the original path.
- Keep validated immutable copies of four small NARCs: move data, zone events, encounters and init scripts. Their supported installed files total 553,000 bytes. Prewarm them after verified ROM import during startup so cold initialization is outside route crossings. All member access and FAT/image bounds are checked; explicit spanning reads retain the original bulk move-table behavior. Cache initialization never waits on another caller, and bad layouts, short reads or allocation failure retain original loaders. Mutable destination buffers are still independent original allocations. No struct or save format changes.
- Retain original battle move/ability/description text in 32 bounded native-heap entries, returning independent String objects to callers. Retain immutable decoded dock/icon graphics with exact archive/member/type/compression keys (24 entries, at most 1 MiB of cached payload). Native palettes and live tilemaps remain live. Allocation failure keeps the original loaded graphic alive until the caller releases it.
- Reuse field Party name and Bag description pixels by exact text, size and color equality. Names use six fixed entries and descriptions four bounded entries. Live cards, windows, HP counters, status and sprite animation continue to render. Clear these caches with their field owner. A failed allocation uses the original raster path. Reuse an unchanged completed frame to avoid redundant GPU upload; any changed pixel or owner forces publication. The v80 344-pixel GPU row pitch is preserved.
- Compile one shared original solid-fade program during startup instead of compiling two identical programs on first fade. Fade duration/readiness gates are unchanged.
- Add distinct field Party (scene 6) and field Bag (scene 7) labels to render-profile.csv, plus field_paint_ms, field_max_paint_ms, field_frames and field_uploads. The existing bounded background trace queue writes these counters. Timings remain wall clock; outside_ms still includes main-loop pacing.

## Verification

The native build/ABI check passes for 1019 game sources and 18 ARM archives. Maximum PT_LOAD is 49,824,144 bytes, within 48 MiB. The VPK contains only eboot.bin and sce_sys/param.sfo with title VITANUM01. Source hashes match the final build cache and matching debug symbols are retained under local-data/reports/performance-pass-20261208.

Sanitizer checks compile the actual new archive, text, graphics and field-cache functions. They verify warm load elimination, immutable copies, Unicode/format code preservation, LRU/key separation, all four real supported archive layouts, bounds/malformed image handling, in-progress init, allocation failure and allocator ownership. Field names match the original v80 name raster pixel-for-pixel; descriptions match the uncached wrapper across lengths and palette changes. Dynamic pixel/owner changes publish fresh frames while identical pixels do not. Existing live sprite SRT/rotation/translucency/clipping, all sixteen swap positions, GPU row pitch, font/item caches, Party/Bag controls, developer controls, engine patch reproduction and compiled Pokemon/PC/daycare ABI checks pass. One alignment test invocation initially used a stale build path; it was rerun successfully against the current native build with compiled getter/setter inspection.

The executable is be71649fabb0c45313468475d1b8417c07b731975ffa08767f236e56189b7fe4. VPK SHA-256 is 3cb916192e1098faa22984df938adc5da5d916e2fe96e3d8d7d7f30485be1e30.

## Hardware confirmation and remaining work

These checks demonstrate removal of repeated work and output preservation for tested functions, not measured Vita FPS improvement. No emulator performance result is used. Test repeated route/town crossings, field Party swapping, field Bag scrolling and item use, battle move navigation, battle Party summary and PP-item handling. Capture the next physical render-profile.csv and area-freeze.log after representative play.

True asynchronous model streaming, wider file-cache indexing, GPU/3D texture eviction policy and VBlank wait changes remain untouched pending fresh evidence. The existing battle transition can intentionally hold for readiness; its timings are preserved. Infinite HP/PP behavior is preserved; move-data caching removes its repeated move archive work. No launch or saved-game manipulation is part of these changes. Do not install over a running user session.

## Installation result

v81 installed successfully on the physical Vita. Executable readback matches the candidate hash, save hashes before and after are equal, and only the update staging VPK was trashed. VITANUM01 was not launched. The v80 rollback package was reverified after installation. Physical gameplay/performance confirmation remains pending.
