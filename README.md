> [!IMPORTANT]
> **Development Notice:** Another Pokémon Platinum PS Vita port ([Arfatnaik0/CLN-Pokemon-HGSS-PSvita](https://github.com/Arfatnaik0/CLN-Pokemon-HGSS-PSvita)) has now released. As a result, **Project VITAnum is ceasing development for the time being.**
>
> The current build has been published as **v1.0** in [Releases](https://github.com/hypnomalice/Project-VITAnum/releases) and will probably never be updated.

<p align="center">
  <img src="docs/images/vitanum-logo.png" alt="Pokémon VITAnum Version" width="760">
</p>

# Project VITAnum

A native PlayStation Vita (ARMv7 / VitaGL) port of Pokémon Platinum with widescreen presentation, quality-of-life options, and a built-in data-driven modding framework, based on [xgcModding/platinum](https://github.com/xgcModding/platinum).

> **STATUS — v1.0 (DEVELOPMENT CEASED)**
> Single-player campaign, battles, menus, Pokétch, Underground, and saving are playable on real PlayStation Vita hardware; Wi-Fi / GTS / Union Room / local wireless multiplayer and GBA Slot-2 features are excluded. No copyrighted game assets or ROMs are distributed in this repository.

## Key Features

- **Native ARMv7 / VitaGL Runtime:** Compiles the full Platinum C engine natively for PlayStation Vita, using a user-supplied Pokémon Platinum ROM (`ux0:data/VITAnum/platinum.nds`) at runtime without modifying the ROM.
- **Widescreen 960×544 Presentation:** Native 16:9 overworld, weather, battle stage, layered 2×2 Platinum battle UI, Pokétch slide-in overlay (`L`), VS dialogue portraits, and native touch + Vita/Classic button controls.
- **Optional Quality-of-Life Suite:** Toggleable via the built-in options menu (Instant text, BW2-style Repel reuse prompt, Reusable TMs, 2× HP/EXP bar speed, Natural Title Case names, Summary Nature stat hints, Bag+Badge field HMs, Solo trade-evolutions, Fast Eggs, D/P exclusives, and more).
- **Data-Driven External Mod Loader & Main Menu Mod Manager:** Drop INI-manifest mod packs into `ux0:data/VITAnum/mods/<pack>/` and toggle them ON/OFF directly from the Platinum **Main Menu → `MODS`** screen (with live rescan) to add custom NPCs, single/double trainer battles, static wild encounters, looping OGG Vorbis BGM, custom sprites/maps/NARC overrides, weather/area labels, and text overrides — zero recompiling required. See [docs/MODDING.md](docs/MODDING.md) and [docs/example_mod/](docs/example_mod/).
- **Developer Tools & Dev Room:** Press `R + Start` for a 5-tab QA & debugging overlay (warps, flags/vars, party utilities, loaded mod telemetry, and a native Dev Room with an in-game Platinum Music Player PC).

## Game Data (User-Supplied ROM)

Players supply their own legal Pokémon Platinum dump. The primary compatibility profile targets Europe English revision 10, game code `CPUE`, size 134,217,728 bytes:

```text
SHA-256
7f703c7911864a6a99e63339c6bb7f7a32aabd5fb7d56a902a949a2d8bfccba4
```

Verify a local dump with Python 3:

```sh
python3 runtime/check_rom.py /path/to/platinum.nds
```

On PS Vita, place your verified ROM at `ux0:data/VITAnum/platinum.nds`. Save data is stored at `ux0:data/VITAnum/save.bin` (and external mod flags at `ux0:data/VITAnum/mods_flags.ini`).

The repository stores source code, patches, tooling, documentation, and original branding only. ROMs, saves, extracted assets, and build outputs are never committed.

## Building from Source

Use a Linux shell (or WSL Ubuntu) with VitaSDK (including `pthread`, `zlib`, and `taihen` development files), Python 3.11+, CMake, Ninja, Make, Git, native C/C++ compilers, and native `libpng`/`zlib` development files installed. Set `VITASDK` to the SDK root.

```sh
git submodule update --init
python3 tools/prepare_dependencies.py --graphics --network --jobs 2
python3 tools/build_host_tools.py --jobs 2
python3 tools/build_vita.py --sdk --game-support --renderer --boot --jobs 2
python3 tools/pack_vitanum_vpk.py
```

The resulting VPK (`release/VITAnum.vpk`) contains only the compiled executable and LiveArea metadata.

## Development Workflow

Enable the local push guard after cloning to ensure no ROMs, saves, extracted assets, private mods, or build artifacts are ever staged:

```sh
git config core.hooksPath .githooks
python3 tools/check_push.py --index
```

## Modding

- Complete data-driven modding guide: [docs/MODDING.md](docs/MODDING.md)
- Vanilla-safe starter template pack: [docs/example_mod/](docs/example_mod/)

## License & Credits

All original PlayStation Vita port source code, modding framework (`vitanum_mod_loader`), build tooling, and documentation in this repository are released under the **MIT License** — see [LICENSE](LICENSE). You are free to use, modify, fork, remix, and build upon the original Vita port code however you want, as long as you follow the license agreements of the upstream dependencies you include or link against.

Because compiled VPK binaries statically link `SceShaccCgExt` (`GPL-3.0`) and `vitaGL` / `vitaShaRK` (`LGPL-3.0`), any distributed combined binary/VPK is governed by **GNU GPL-3.0** terms ([LICENSES/GPL-3.0.txt](LICENSES/GPL-3.0.txt)) and must preserve all upstream notices.

- Full project attributions, upstream engine credits, and non-commercial disclaimers: [CREDITS.md](CREDITS.md)
- Complete third-party library & tool license notices (with pinned revisions): [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) and [LICENSES/](LICENSES/)
