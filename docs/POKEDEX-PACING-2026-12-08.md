# Post-catch Pokedex and frame pacing: v76

## Screenshot evidence

The newest physical-Vita screenshot reviewed was `ux0:picture/SCREENSHOT/gj/2026-12-08-172439.png`. Its registration entry has unwanted olive and yellow/green bands in the side extensions. The native center entry remains intact.

The presentation shader treated positive UV spans smaller than 0.01 as a full texture span. The old one-row sample uses 1/192, so it sampled unrelated rows. Positive spans now retain their value. Registration wings tile a clean 8x8 patch of the live original BG3 checker artwork instead of stretching a composed column containing cards and text. Center placement stays 117,0,726,544. Wings overlap the center boundary by one output pixel (left ends at118, right starts842) to remove the reported black join. The original header and separator extend independently. The64 source texels receive the selected BG3 brightness effect and master brightness before upload, so side wings follow native entry fades.

## Area-change hitches

The retrieved v75 trace completes each recorded Route 201 (map342) / Sandgem Town (map418) transition. This is evidence of completed sampled transitions, not proof every transition is free of hangs or short hitches. The earlier Route202 description was an unverified assumption; the actual map ID is Route201.

The v75 zone breadcrumbs wrote to unbuffered stderr on the game thread. V76 places timestamps and labels into a bounded SPSC queue. The low-priority existing watchdog drains the queue and writes buffered batches. A full queue drops diagnostic lines and increments a counter rather than waiting. This removes a possible contributor introduced by diagnostics; it does not establish the cause of every loading hitch.

## Stutter and performance

Coarse watchdog frame-completion windows include roughly 18-21 updates/s at the Mart counter, and some slower field windows. These counts are not GPU time or LCD scanout FPS, and map alone does not distinguish every submenu. The retrieved render-profile.csv predates the current run and profile.enabled was absent, so that CSV cannot diagnose the reported current stutter.

The proposed new general 2D fast path and startup shader prewarm were removed from the final candidate after an ambiguous emulator render result. The original general 2D presentation remains in place; no performance benefit from that experiment is claimed. Frame profiling now adds counts over40ms and over100ms, longest-frame duration, scene code and map. Both profile.enabled and area-freeze-trace.enabled enable deferred logging on the writer thread. Phase values are wall-clock durations including waits, not pure CPU/GPU counters. Scene codes:0 field/other,1 battle,2 battle submenu,3 shop,4 registration. A one-second window's scene/map identify the end of that window and can contain a transition.

## Verification and limits

Native ARM build/link/ABI checks and the compiled Pokemon getter/setter alignment regression pass. The presentation oracle covers24 draws and4,983,558 pixels, positive one-row sampling with a failing old-behavior negative control, and alpha-blend equivalence for the unfaded 2D fast path. A200,000-record concurrent queue test verifies ordering and accounted drops, plus capacity/wrap/truncation/routing checks. The pre-existing presentation test used implicit transparent input despite the runtime forcing opacity; its baseline failure is preserved separately and the oracle now uses explicit appropriate alpha contracts.

The independent emulator catch fixture has separate qa.enabled and qa-battle-fixture.enabled gates and requires autosave disabled. Its RAM-only battle bag and Dex enable first-registration visual testing without modifying a physical save. It is not story progression or hardware timing evidence.

The emulator catch test displayed the monster but omitted center text/cards and showed a lavender center. Removing the proposed general 2D fast path did not establish hardware behavior. The user explicitly reiterated Vita3K is unreliable. Treat this as unresolved emulator-only evidence, not a confirmed native fault or a successful native visual check. The final candidate preserves original center composition, with only the side extension changed. Physical-Vita visual and frame-pacing comparison remains required. Never launch VITANUM01 automatically, never write ux0:data/VITAnum/save.bin, and trash only this update's own staging VPK after verified installation. Private screenshot, logs, checks, symbols and installation receipt are under local-data/reports/pokedex-pacing-20261208; do not commit these artifacts or game data.

## Physical installation

V76 installed successfully (native_result0). Readback of the installed executable matches the final candidate SHA256 ad703a2915475536163cef30678fe491a0c3650fbbd5cb100eaf979769bfac29. Save hashes before/after match. Both scoped diagnostic flags are enabled. Only this update's staged VPK was trashed. VITAnum was not launched. Native visual and performance comparison remains pending the user's manual playtest.
