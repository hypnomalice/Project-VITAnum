<p align="center">
  <img src="docs/images/vitanum-logo.png" alt="PokÃ©mon VITAnum Version" width="760">
</p>

# Project VITAnum

> **VERY EARLY WORK IN PROGRESS (WIP)**
> This project is an experimental work in progress, not a finished release. The v86 development build is installed on a physical Vita, but Pokédex browsing remains slow, entry screens still fall back to the older layout, and Summary navigation can resize or crash. Other slowdown/stutter and dual-screen flows remain under investigation. No prebuilt release binaries are published.

A native PlayStation Vita (ARMv7 / VitaGL) port of PokÃ©mon Platinum, based on [xgcModding/platinum](https://github.com/xgcModding/platinum).

## Current development checkpoint — v86

- Native ARMv7 / VitaGL runtime: the inspected build compiles 1,019 game C sources and 18 ARM archives, using a player-supplied supported Platinum ROM.
- Widescreen single-screen battle and field-menu work uses original Platinum assets and glyphs. Party, Bag, Summary and Pokédex implementations are still being tested and are not all complete or stable.
- Pokétch has a rounded native-pixel casing, raised original animated buttons, black/grey straps, a 160 ms toggle slide, walking/run input passthrough and LCD-only transparency. Its separate CPU raster path preserves native app updates and avoids the overworld's GPU background texture rings; hardware performance still needs retesting.
- A native developer room provides a PC, Poffin and Scratch Card activities, Ball Capsule/Seals editing, repeatable mining and Dialga, plus 50:50 Rattata/Starly grass. The expanded lobby has 290 walkable tiles. `L+Start` opens developer tools, including teleport to the room; `L` toggles Pokétch. Temporary acquisition-on-L remains for testing.
- Timing targets the original 30 game updates with 60 VBlanks per second. This is a pacing target, not a claim that every scene holds 30 FPS. Measured phase logs and physical Vita playtests take precedence over Vita3K results.
- Vita/Classic face-button options, direct touch, native menu actions and optional QoL remain available. Developer actions change in-game RAM; normal game saving persists those changes.

See [the checkpoint](docs/PROGRESS-V86-2026-12-09.md) for source recovery and validation, and [the next-session handoff](docs/NEXT-SESSION-2026-12-10.md) for unresolved faults and the DS-accuracy roadmap.

## Game data

The player supplies their own PokÃ©mon Platinum dump. The initial compatibility profile targets Europe English revision 10, game code `CPUE`, with a size of 134,217,728 bytes.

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
