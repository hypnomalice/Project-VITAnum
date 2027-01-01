#!/usr/bin/env python3
"""
Pack a self-contained Project VITAnum VPK (VITANUM01) containing:
  - build-runtime/eboot.bin
  - build-runtime/vitanum-boot.vpk_param.sfo -> sce_sys/param.sfo
  - runtime/branding/sce_sys/*
  - Optional private mod asset bundle when local-mods/private/pack_manifest.json is present
"""
import argparse
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build-runtime"
BRANDING = ROOT / "runtime/branding/sce_sys"
CUSTOM = ROOT / "assets/custom"
PRIVATE_MANIFEST = ROOT / "local-mods/private/pack_manifest.json"
OUT_VANILLA_VPK = ROOT / "release/VITAnum.vpk"

BETA2_README = """================================================================================
  Project VITAnum (Pokemon Platinum Native PS Vita Port) - Beta 2 Tester Pack
================================================================================

UPDATING FROM BETA 1? (YOUR SAVE IS SAFE!)
------------------------------------------
- Simply copy `VITAnum-Beta2.vpk` to `ux0:` and install it in VitaShell.
- Your existing save file (`ux0:data/VITAnum/save.bin`) and ROM
  (`ux0:data/VITAnum/platinum.nds`) are stored outside the app bubble and are
  100% preserved automatically! You do NOT need to re-copy `platinum.nds`.

PREREQUISITES ON YOUR PS VITA (NEW INSTALLS)
--------------------------------------------
1. Modded PS Vita (HENkaku / Enso) with VitaShell.
2. libshacccg.suprx installed at ur0:data/libshacccg.suprx
   (Most modded Vitas already have this via VitaDB Downloader / ShaRKBR33D.
    If the game fails to boot immediately, install libshacccg.suprx first!)

USB INSTALLATION STEPS (VitaShell)
----------------------------------
1. Open VitaShell on your PS Vita, press SELECT to connect via USB to your PC.
2. Copy `VITAnum-Beta2.vpk` to `ux0:` (e.g. `ux0:VITAnum-Beta2.vpk`).
3. Copy the `data` folder from inside `ux0\\` straight into `ux0:` so the ROM
   lands at this exact path:
       ux0:data/VITAnum/platinum.nds
4. Safely disconnect USB, find `ux0:VITAnum-Beta2.vpk` in VitaShell, and press
   Cross (X) to install it (confirm extended permissions if prompted).
   You can delete `ux0:VITAnum-Beta2.vpk` after installation.
5. Launch VITAnum from the LiveArea!
   (First boot verifies the ROM and caches assets automatically - wait a few
    seconds on the first launch; subsequent boots are fast.)

MODDING SUPPORT
---------------
Drop any data-driven mod pack into `ux0:data/VITAnum/mods/<mod_name>/` with a
`mod.ini` manifest (see docs/MODDING.md). Mods load automatically on boot and
store custom flags separately in `ux0:data/VITAnum/mods_flags.ini`.

CONTROLS & DEVELOPER MENU
-------------------------
- Standard PS Vita / DS controls + Touchscreen support.
- Press R + Start in the overworld or in battle to open the 5-tab QA Dev Menu:
    * L / R     : Switch tabs (MAIN / WARP / FLAGS / PARTY / INFO)
    * MAIN      : Reset/Fill Pokedex, 999 All Bag Items, Infinite HP/PP,
                  100% Catch Rate, 1-Hit KO, Max Money, All Poketch Apps,
                  Teleport to Dev Room (includes Music Player PC!)
    * WARP      : 51 Sinnoh & QA warps (all Cities, all 8 Gyms, Eterna Forest,
                  Cycling Road, Route 208/216/217, Spear Pillar, Distortion
                  World, Victory Road, Elite Four, Champion, Battle Frontier)
    * FLAGS     : Unlock 8 Badges / Fly / National Dex / Post-E4, No Encounters,
                  Walk Through Walls, Raw Event Flag & Event Var inspector
    * PARTY     : Heal Party, Boss+All-HM Test Team, Lv.100/50, Egg, Contest max,
                  Trigger Evolution / Champion Cynthia / Giratina / Hall of Fame
    * INFO      : Live Map ID, Pos (X, Z), Heap Used KB, Loaded Mod Count
  (Dev Menu changes stay in RAM only until you explicitly save in-game.)

KNOWN EXCLUSIONS IN BETA 2
--------------------------
- Wi-Fi / GTS / Union Room / local wireless multiplayer and GBA Slot-2 are
  excluded for now (single-player focus).
- Microphone blow-traps in the Underground use the R button.
"""


def pack_one(
    out_path: Path,
    custom_dirs: list[str],
    bgm_files: list[str],
    tester_default_off: bool = False,
):
    eboot = BUILD / "eboot.bin"
    sfo = BUILD / "vitanum-boot.vpk_param.sfo"
    assert eboot.is_file(), f"Missing {eboot}"
    assert sfo.is_file(), f"Missing {sfo}"

    out_path.parent.mkdir(parents=True, exist_ok=True)
    tmp_vpk = out_path.with_suffix(".vpk.tmp")

    with zipfile.ZipFile(tmp_vpk, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        zf.write(eboot, "eboot.bin")
        zf.write(sfo, "sce_sys/param.sfo")

        for rel in [
            "icon0.png",
            "pic0.png",
            "livearea/contents/bg0.png",
            "livearea/contents/startup.png",
            "livearea/contents/template.xml",
        ]:
            src = BRANDING / rel
            assert src.is_file(), f"Missing branding file {src}"
            zf.write(src, f"sce_sys/{rel}")

        for sub in custom_dirs:
            d = CUSTOM / sub
            assert d.is_dir(), f"Missing custom dir {d}"
            files = sorted(p for p in d.iterdir() if p.is_file())
            assert files, f"Empty custom dir {d}"
            for p in files:
                zf.write(p, f"assets/custom/{sub}/{p.name}")

        for rel in bgm_files:
            src = CUSTOM / rel
            assert src.is_file(), f"Missing BGM {src}"
            zf.write(src, f"assets/custom/{rel}", compress_type=zipfile.ZIP_STORED)

        if tester_default_off:
            zf.writestr("assets/custom/tester_default_off.flag", "0\n")

    tmp_vpk.replace(out_path)
    eboot_sha = hashlib.sha256(eboot.read_bytes()).hexdigest()[:16]
    vpk_sha = hashlib.sha256(out_path.read_bytes()).hexdigest()[:16]
    with zipfile.ZipFile(out_path, "r") as zf:
        names = zf.namelist()
    if not custom_dirs and not bgm_files:
        mode = "VANILLA + MOD LOADER"
    else:
        mode = "TESTER (custom OFF by default)" if tester_default_off else "DEV (custom ON by default)"
    print(f"Packed {out_path} [{mode}] ({out_path.stat().st_size:,} B, {len(names)} entries)")
    print(f"  eboot.bin sha256 : {eboot_sha}")
    print(f"  VPK sha256       : {vpk_sha}")


def pack_beta2_bundle(manifest: dict, tester_vpk: Path):
    nds_rom = ROOT / manifest["nds_rom"]
    beta2_dir = ROOT / manifest["beta2_dir"]
    beta2_zip = ROOT / manifest["beta2_zip"]
    if not nds_rom.is_file():
        print(f"Skipping Beta 2 USB bundle (ROM not present at {nds_rom})")
        return
    assert tester_vpk.is_file(), f"Missing {tester_vpk}"
    rom_dst = beta2_dir / "ux0/data/VITAnum/platinum.nds"
    rom_dst.parent.mkdir(parents=True, exist_ok=True)
    if not rom_dst.is_file() or rom_dst.stat().st_size != nds_rom.stat().st_size:
        shutil.copy2(nds_rom, rom_dst)
    vpk_dst = beta2_dir / "VITAnum-Beta2.vpk"
    shutil.copy2(tester_vpk, vpk_dst)
    readme_dst = beta2_dir / "README-TESTERS.txt"
    readme_dst.write_text(BETA2_README.lstrip("\n"), encoding="utf-8")

    tmp_zip = beta2_zip.with_suffix(".zip.tmp")
    with zipfile.ZipFile(tmp_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        zf.write(vpk_dst, "VITAnum-Beta2-USB/VITAnum-Beta2.vpk", compress_type=zipfile.ZIP_STORED)
        zf.write(readme_dst, "VITAnum-Beta2-USB/README-TESTERS.txt")
        zf.write(rom_dst, "VITAnum-Beta2-USB/ux0/data/VITAnum/platinum.nds")
    tmp_zip.replace(beta2_zip)
    print(f"Packed Tester Bundle: {beta2_dir}")
    print(f"Packed Tester ZIP   : {beta2_zip} ({beta2_zip.stat().st_size:,} B)")


def main():
    parser = argparse.ArgumentParser(description="Pack Project VITAnum VPK(s).")
    parser.add_argument(
        "--vanilla",
        action="store_true",
        help="Always pack only the clean public vanilla + mod-loader VPK (release/VITAnum.vpk).",
    )
    args = parser.parse_args()

    if not args.vanilla and PRIVATE_MANIFEST.is_file() and CUSTOM.is_dir():
        manifest = json.loads(PRIVATE_MANIFEST.read_text(encoding="utf-8"))
        dev_vpk = ROOT / manifest["dev_vpk"]
        tester_vpk = ROOT / manifest["tester_vpk"]
        pack_one(dev_vpk, manifest["custom_dirs"], manifest["bgm_files"], tester_default_off=False)
        pack_one(tester_vpk, manifest["custom_dirs"], manifest["bgm_files"], tester_default_off=True)
        pack_beta2_bundle(manifest, tester_vpk)
    else:
        pack_one(OUT_VANILLA_VPK, [], [], tester_default_off=False)


if __name__ == "__main__":
    main()
