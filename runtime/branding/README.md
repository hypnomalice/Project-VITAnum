# VITAnum Vita shell artwork

User-selected packaging artwork copied byte-for-byte from
`E:\Pictures\vita cards\output\Pokemon Platinum\sce_sys` on 2026-12-09.

`runtime/boot.cmake` includes these five files in every native boot VPK:
`icon0.png`, `pic0.png`, `livearea/contents/bg0.png`,
`livearea/contents/startup.png`, and `livearea/contents/template.xml`.
The sources use the required Vita image sizes and indexed PNG palettes.
These files provide the bubble icon, launch image and LiveArea presentation.
They do not replace in-game graphics.

Local verification and artwork SHA-256 hashes:
`local-data/reports/branding-20261209/package.json`.
The branding-only candidate preserves the v86 executable and metadata exactly:
`local-data/candidate-v86-branded-vita.vpk`.
It has not been installed on the physical Vita.
