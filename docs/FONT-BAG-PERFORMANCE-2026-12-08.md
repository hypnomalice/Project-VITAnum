# V78: native font/item caches and completed Bag frames

## Hardware evidence

The user still reported overworld/battle stutter and particularly the battle Bag after v77. The native evidence pulled before editing is under local-data/reports/battle-performance-20261208/1796757344993963019. At collection VITANUM01 was not running. The boot log confirms legacy verbose profiling is absent.

The captured windows average27.58 updates/s for field/other,28.38 for battle, and27.61 for battle submenus (Bag and Party combined). Longest frames in those groups are533.9ms,1117.8ms and350.4ms. Window-end scene labels can include transitions/entry work and do not identify each long frame's precise menu. Phase timings are wall-clock times, including waits, not pure CPU or isolated GPU timings. In the submenu group outside-render time averages21.83ms versus0.96ms composing the completed screen; outside-render also includes ordinary game pacing. These numbers support investigating game-side work but do not establish the cause of every stall.

## Removed repeated work

### Compressed font data

FontManager's lazy reader called NARC_ReadFromMember for every requested glyph; that path seeks/reads the member table and glyph bytes even when lower-level file-cache requests hit RAM. Repeated text painting and measuring therefore traversed archive/FS code for each character.

On Vita, lazy access now attempts a bounded native-heap copy of the compressed glyph block once per FontManager. The supported English font has509 glyphs of64 compressed bytes:32,576 bytes per font, up to130,304 for all four faces. It uses the original RAM decompressor on every glyph, honoring the current text-color lookup. Colored/decompressed glyph output is not cached. Widths, heights, glyph data and the FontManager struct layout remain original. Small DS menu heaps are unaffected. Lazy-cache freeing uses native free; original immediate-mode buffers retain Heap_Free. Mode switches and manager destruction follow those existing ownership paths. Allocation failure or a font exceeding512KiB retains the original lazy archive reader. Zero/unsupported glyph codes select the original question-mark fallback instead of permitting a zero-code underflow during direct RAM access.

### Read-only item attributes

Item_LoadParam previously loaded/freed one item record on every attribute query, including battle calculations and Bag preparation. V78 retains one immutable native-heap table, mapped through the original sItemArchiveIDs and read by the unchanged Item_Get/ItemPartyParam_Get.

The supported archive has446 records with34-byte serialized payloads and36-byte aligned stride:16,056 bytes retained. Initialization checks file/FAT/image bounds, mapped row count, every member offset and payload extent, and complete FAT/data reads before publishing. The trailing alignment padding is not treated as part of the serialized payload. Cache initialization uses a one-time atomic state; simultaneous/in-progress queries use the original loader without waiting. Allocation/layout/short-read failure frees temporary allocations and permanently retains the original loader for that process. Invalid item IDs normalize exactly as before. Item_Load still returns independently allocated mutable records; the cache exposes only attribute values.

### Battle Bag frames and text

The pocket grid already cached its item names/descriptions, while USE_ITEM still reloaded both on pulse redraws. USE_ITEM now uses the same existing text caches, with identical positions, lengths, colors and wrapping.

The three cursor-pulse variants of a completed480x272 Bag frame can now be reused byte-for-byte. The original pixel renderer runs on cache misses. Exact zero-initialized keys cover owner/context, pocket/page/page-count, selected/focused slot, state/queued state/screen/use-screen, slide state/direction, all six item IDs/quantities, and live error text. Long error strings bypass caching. Entrance/pocket slide animation retains the original renderer. At most three CPU frames (1,566,720 bytes) are allocated on demand; allocation failure retains original rendering. They are released at battle end. No GPU readback, new shader, resolution reduction or layout redesign is involved.

## Deferred instrumentation

The existing background CSV adds fs_opens,fs_misses,bag_rebuilds,bag_cache_hits,bag_paint_ms and bag_max_paint_ms. The paint average is measured total rebuild wall time divided by completed frames in the window; the maximum is the slowest measured rebuild in that window. Cache-hit copies are counted separately. This lets a subsequent physical-Vita run distinguish remaining cache misses, menu rebuild cost and unrelated phase delays. The existing nonblocking queue and background writer remain in place; no new main-thread log writes were added.

## Verification

- check_font_bag_cache.py compiles actual font access, decompression and color-table functions. Native RAM and original archive outputs agree across all four glyph shapes and changing colors. Warm glyph reads disappear; non-Vita negative control retains per-glyph reads. It checks mode switches, allocator failure, oversized-font fallback and zero/unsupported codes. Known unchanged legacy C warnings are narrowly allowed in that harness; the new standalone frame-cache header compiles with warnings treated as errors.
- The completed-frame test compares full480x272 images across pulse cycles and tests quantity/error invalidation, invalid bounds, resize, allocation failure and repeated release. Native integration checks cover both frame-publication exits and USE_ITEM text-cache reuse.
- check_item_param_cache.py compiles the actual initializer, attribute getters and Item_LoadParam. Every attribute matches the original getter, including aliases and invalid IDs;10,000 warm queries add no archive I/O. Layout/bounds/short-read/allocation failure and in-progress initialization use the original fallback. The user's supported local archive confirms the actual record layout.
- Existing developer-menu controls, compiled Pokemon alignment (including party/PC/daycare layouts), and native build/link/enum/char ABI checks pass. The final build covers1019 game sources and18 archives and remains within the existing per-PT_LOAD48MiB loader limit. The build's existing unrelated terrain patch-base drift remains preserved by the established manifest guard.
- The hardware-approved post-catch Pokedex extension is unchanged. Native source/cache hashes and matching ELF/VPK/debug symbols are recorded privately under local-data/reports/font-bag-pacing-20261208.

These checks establish cache correctness and removal of repeated work. They do not establish the physical-Vita frame-rate improvement or prove all overworld/battle hitches fixed. Manual hardware comparison is still required; Vita3K was not used as performance or crash evidence.

## Installed candidate

V78 installed successfully after reconnecting the existing saved pairing. Executable readback matches SHA256 4f5a78aba4b12503133522a074adc09e30ab590c58e0a376608ca60a3e22cfad. The save hash before/after is unchanged, only this update's staged VPK was trashed, and VITAnum was not automatically launched. Hardware comparison remains pending the user's next manual run.
