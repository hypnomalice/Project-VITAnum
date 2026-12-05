<p align="center">
  <img src="docs/images/vitanum-logo.png" alt="Pokémon VITAnum Version" width="760">
</p>

# Project VITAnum

A native PlayStation Vita port of Pokémon Platinum, based on [xgcModding/platinum](https://github.com/xgcModding/platinum).

The planned Vita interface preserves Platinum's original artwork, menus, and touch interactions on one screen. The central game view stays fixed. Battle commands and moves will occupy the side columns, Bag and Pokémon menus will use the center, and holding a button will bring up the interactive Pokétch.

## Development status

The first milestone is the native build foundation. All 1,020 original game C sources cross-compile for Vita, with the original enum and character layout checked. The renderer and audio sources compile against the Vita libraries, and the native ROM tools link as ARM executables. The shared ROM validator, resource importer, and fixed-center touch mapping pass headless PC checks.

The local integration build links a native game executable and produces a ROM-free boot-test VPK. An isolated Vita3K run verifies/imports the supplied ROM and reaches Platinum's original title screen with “PRESS START.” Copyright and opening graphics are visible, and audio is audible. Some scenes retain black/magenta artifacts and audio stutters; gameplay, saves, input, and Vita performance remain unverified. The physical Vita has not been used. See [local integration](docs/LOCAL-INTEGRATION.md) and [the porting plan](docs/PORTING.md).

## Game data

The player supplies their own Pokémon Platinum dump. The initial compatibility profile targets Europe English revision 10, game code `CPUE`, with a size of 134,217,728 bytes.

```text
SHA-256
7f703c7911864a6a99e63339c6bb7f7a32aabd5fb7d56a902a949a2d8bfccba4
```

Check a local dump with Python 3.

```sh
python3 runtime/check_rom.py /path/to/platinum.nds
```

The repository stores source, project tooling, and branding. ROMs, saves, extracted assets, and build outputs stay local. Upstream source dependencies are pinned separately.

## Local build components

Use a Linux shell with VitaSDK (including pthread, zlib, and taihen development files), Python 3.11+, CMake, Ninja, Make, Git, native C/C++ compilers, and native libpng/zlib development files available. Set `VITASDK` to the SDK root.

```sh
git submodule update --init
python3 tools/prepare_dependencies.py --graphics --network --jobs 2
python3 tools/build_host_tools.py --jobs 2
python3 tools/build_vita.py --sdk --game-support --renderer --link-checks --jobs 2
python3 tools/check_vita_build.py --sdk --game-support --renderer --link-checks
```

Dependencies install into project-local prefixes. The build produces game objects and native support libraries. The optional renderer target checks the original renderer against VitaGL's API. Link checks produce ARM ROM-tool executables without running them. Add `--boot` to both build and inspection commands for the experimental `build-runtime/vitanum-boot.vpk` target. It contains only executable code and application metadata; it is not yet a playable release.

The subsequent [local integration checkpoint](docs/LOCAL-INTEGRATION.md) adds the portable SDK and game helper builds. It remains local until the next major milestone.

Import a verified local dump and check the native gate without opening a window.

```sh
python3 tools/import_assets.py /path/to/platinum.nds
python3 tools/check_rom_gate.py --rom /path/to/platinum.nds
build-host/vitanum-view-check
build-host/vitanum-rc4-check
```

Resources are written under the ignored `local-data/platinum` directory. [Porting details](docs/PORTING.md) describe the accepted layout and remaining runtime work. [Dependency notes](docs/DEPENDENCIES.md) cover pinned sources and local library builds.

## Development workflow

Changes are pushed at major milestones. Enable the local push guard after cloning.

```sh
git config core.hooksPath .githooks
python3 tools/check_push.py --index
```

On Windows, the hook can use the project's Ubuntu WSL environment when a native Python interpreter is unavailable.
