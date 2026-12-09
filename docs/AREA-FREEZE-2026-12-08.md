# Route 202 to Sandgem freeze — 8 December 2026

Sophie reports a hang while walking from Route 202 into Sandgem Town, with the picture still visible and no black fade. This is the seamless `FieldMap_ChangeZone` path. The cause is not confirmed.

The recovered v74 boot log ends after battle cleanup with no assertion. VITAnum was no longer running when inspected. The two most recent complete dumps belong to another application; they provide no VITAnum crash callsite. The old render profile is stale and cannot diagnose this incident.

## Diagnostic candidate v75

The v74 nickname alignment fix and Mart correction are retained. There is no speculative gameplay or renderer repair in this candidate.

`runtime/platform/vita_freeze_trace.inc` starts a low-priority watchdog only when `ux0:data/VITAnum/area-freeze-trace.enabled` exists. It writes `area-freeze.log` every five seconds during progress, or every two seconds after completed rendering has stopped for at least three seconds. Each record includes completed frames, elapsed time without a completed frame, current logic/render phase, map/player coordinates, the last zone-change phase, and the main thread's status/wait information. Process suspension can also pause progress; interpret the trace only with foreground/process observations.

`engine/src/overlay005/fieldmap.c` records zone checkpoints before header loading, game data update, object-view rebuild, object replacement, BGM, game update, weather and the name popup, and after completion. These also appear as `[zone]` lines in `boot.log`. Runtime phase markers distinguish game logic, G3 submission, composition, VBlank callbacks, presentation and display waits. No watchdog action closes, restarts or supplies input to the game.

The record/save declarations are unchanged. Native inspection passes for 1019 game sources and 18 ARM archives; the compiled nickname getter and setter retain their safe accesses. Matching private symbols and diagnostic receipts are in `local-data/reports/area-freeze-20261208/`. `local-data/candidate-v75-vita.vpk` contains only code and title metadata.

## Next observation

Manually launch VITAnum and walk from Route 202 into Sandgem. If it hangs, leave the application open and foregrounded and tell this chat. Retrieve `area-freeze.log` and `boot.log` without closing/relaunching it. Their final phases will distinguish a blocked CPU/GPU/I/O call from an in-game state that remains stuck while frames continue. A successful crossing alone does not establish the cause or prove a repair.

To disable the additional diagnostics later, remove only the opt-in trace flag. The original Vita save remains protected.

## Installation receipt

v75 is installed. Read-back of the installed executable matched SHA-256 `735598fd8d2db607fe73486e50d1fc736b2d87ccbe82d8afa262bab8340cf4a1` (5,697,747 bytes). The trace flag is enabled. The save hash was unchanged before/after installation, and the staged VPK was trashed. No application launch was performed. The watchdog itself still awaits the next manual hardware run.
