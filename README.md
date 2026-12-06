<p align="center">
  <img src="docs/images/vitanum-logo.png" alt="Pokémon VITAnum Version" width="760">
</p>

# Project VITAnum

> **VERY EARLY WORK IN PROGRESS (WIP)**
> This project is in active early development and is **not** a finished or general-use release. Expect rough edges, unverified late-game progression, missing secondary interfaces (such as the full Pokétch), and ongoing visual/UI iteration. No prebuilt release binaries are published yet.

A native PlayStation Vita (ARMv7 / VitaGL) port of Pokémon Platinum, based on [xgcModding/platinum](https://github.com/xgcModding/platinum).

## Current WIP Highlights

- **Native ARMv7 Vita Runtime:** All 1,020 original Pokémon Platinum C sources cross-compile natively for PS Vita with VitaSDK + VitaGL, reading assets from a user-supplied Europe English rev 10 ROM (`CPUE`).
- **Locked 30.0 fps Retail DS Pacing:** Hardware 2-VBlank OLED phase-locking (`33.33 ms`), persistent ref-counted ROM file + 4 MiB block cache, zero-`malloc` borrowed G3 command lists, lazy clip matrix, deferred G3 clears, and direct 1-sampler SGX543 presentation.
- **Unstretched 16:9 Presentation (`960×544`):**
  - True unstretched 16:9 widescreen 3D overworld rendered at 2× vertical resolution (`512×384`) with crisp pixel-area scaling and seam healing.
  - Seamless 16:9 edge-extended framing for 2D menus/screens (no harsh 4:3 black pillarboxes, zero sprite stretching).
  - Custom **960×544 Single-Screen Battle UI** using original Platinum ROM button/move-plate artwork: unstretched battle stage on top + a `960×144` Bottom Command Dock (live dialogue + `FIGHT`/`BAG`/`POKéMON`/`RUN` cluster + in-place 1×4 Move Strip with live Type/Category/Power/Accuracy/Description bar and 2-tap touch safeguard).
- **Controls & Prompts:**
  - Choice of **Vita controls (`✕ = A, ○ = B`)** or **Classic controls (`✕ = B, ○ = A`)** in First-Run Setup and in-game Options.
  - D-Pad + 4-way dominant-axis left analog stick support, plus direct front touchscreen support.
  - Contextual runtime adaptation of DS `"Touch Screen"` / `"bottom screen"` / `"A/B/X/Y Button"` prompts for PS Vita.
- **Optional QoL Features:** Configurable in First-Run Setup (reusable TMs, 2× HP bar speed, BW2 repel prompt, Bag+Badge HMs, instant honey trees, no-trade evolutions, nature stat hints, decapitalized battle names, and more).

## Game data

The player supplies their own Pokémon Platinum dump. The initial compatibility profile targets Europe English revision 10, game code `CPUE`, with a size of 134,217,728 bytes.

```text
SHA-256
7f703c7911864a6a99e63339c6bb7f7a32aabd5fb7d56a902a949a2d8bfccba4
```

Check a local dump with Python 3:

```sh
python3 runtime/check_rom.py /path/to/platinum.nds
```

The repository stores source, patches, project tooling, and branding only. ROMs, saves, extracted assets, and build outputs are never committed.

## Local build components

Use a Linux shell (or WSL Ubuntu) with VitaSDK (including pthread, zlib, and taihen development files), Python 3.11+, CMake, Ninja, Make, Git, native C/C++ compilers, and native libpng/zlib development files available. Set `VITASDK` to the SDK root.

```sh
git submodule update --init
python3 tools/prepare_dependencies.py --graphics --network --jobs 2
python3 tools/build_host_tools.py --jobs 2
python3 tools/build_vita.py --sdk --game-support --renderer --link-checks --jobs 2
python3 tools/check_vita_build.py --sdk --game-support --renderer --link-checks
```

Add `--boot` to both build and inspection commands for the experimental `build-runtime/vitanum-boot.vpk` target. It contains only executable code and application metadata.

## Development workflow

Enable the local push guard after cloning to ensure no ROMs, saves, extracted assets, or build artifacts are staged:

```sh
git config core.hooksPath .githooks
python3 tools/check_push.py --index
```
