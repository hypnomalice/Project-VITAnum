# Isolated native boot test

This is a development test, not a playable release. The physical Vita remains unavailable. Use a separate Vita3K filesystem and runner so the normal emulator profile is preserved.

Build and inspect the experimental package with VitaSDK configured:

```sh
python3 tools/build_vita.py --sdk --game-support --renderer --link-checks --boot --jobs 2
python3 tools/check_vita_build.py --sdk --game-support --renderer --link-checks --boot
```

For code-only rebuilds, `cmake --build build-runtime --parallel 2` uses the existing configuration. Run only one build at a time. Keep the build at low process priority on a shared PC.

The VitaGL runtime compiler needs a separate local `libshacccg.suprx`. The test helper accepts only SHA-256 `188adb8c34c3983d63244c32d981fd7b518a8dcfd200f5886233fface6b5fa40` (3,407,920 bytes), matching the file and published checksum in [AnimMouse/SceShaccCg](https://github.com/AnimMouse/SceShaccCg). The module is never included in the VPK or repository.

Prepare using paths to an existing Windows Vita3K installation and filesystem. In WSL, use `/mnt/...` paths:

```sh
python3 tools/prepare_vita3k.py \
  --config /path/to/Vita3K/config.yml \
  --system-prefix /path/to/existing/Vita3K/filesystem \
  --emulator-exe /path/to/Vita3K/Vita3K.exe \
  --rom /path/to/your/platinum.nds \
  --shader-compiler /path/to/your/libshacccg.suprx \
  --vpk build-runtime/vitanum-boot.vpk --capture
```

The helper validates the full ROM hash and VPK members, creates the ignored `local-data/vita3k` profile, and copies the emulator into a private runner directory. Its adjacent configuration is necessary because Vita3K validates the installed title before loading a command-line configuration override. Later VPK updates can omit `--emulator-exe`. Do not install files into a running test profile.

Capture tests enable surface synchronization and synchronous pipeline compilation in the private configuration so GPU readback can be inspected. The normal emulator configuration is preserved. Captures remain enabled while the private data directory contains `capture.enabled`.

From PowerShell in the project directory:

```powershell
.\tools\run_vita3k.ps1 -TimeoutSeconds 120
```

The runner starts its own emulator below normal priority, records its PID, and ends only that process at the time limit. It does not control the desktop or other emulator instances. Guest progress is in `local-data/vita3k/pref/ux0/data/VITAnum/boot.log`; host diagnostics are `emu-stdout.txt` and `emu-stderr.txt` in the test directory.

With `--capture`, the guest dumps raw RGBA frames 1, 30, 60, 300, 900, 1800, 3600, and 6000. Decode a completed capture with `python3 tools/decode_frame.py /path/to/frame-000300.rgba`. The resulting PNG preserves the captured pixels with the OpenGL row orientation corrected. Frame submission alone does not establish visible rendering. Check capture timestamps after each run; files from earlier runs may remain.

Cross/Circle/Triangle/Square map to the original A/B/X/Y controls. D-pad, shoulders, Start, and Select use their corresponding controls. Touch currently targets the lower screen only when it is displayed; the planned battle columns and held Pokétch interaction remain future work. No Pokétch button has been chosen.

Detailed GPU diagnostics require an additional `raster-trace.enabled` file in the private guest data directory. At frame 60, they dump CPU layers, uploaded texture storage, original register fields, and offscreen sampling/composition probes. They can stall audio and are disabled during normal boot checks. The files contain player-derived game graphics, stay local, and must never be committed.

The current local run reaches the original title screen. Some scenes still contain a black/magenta artifact, and audio stutters were reported. Reaching the title establishes native boot, not a playable release or full rendering correctness. This PC's OpenGL emulator backend crashes during graphics initialization; the observed title run uses Vulkan underneath the game's VitaGL renderer.
