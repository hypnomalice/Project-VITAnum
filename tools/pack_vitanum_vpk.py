#!/usr/bin/env python3
"""
Pack a self-contained VITAnum-Kaine-Zero-Test.vpk (VITANUM01) containing:
  - build-runtime/eboot.bin
  - build-runtime/vitanum-boot.vpk_param.sfo -> sce_sys/param.sfo
  - runtime/branding/sce_sys/*
  - assets/custom/{zero/bin,kaine/bin,floette_lunar_tear/bin,mikhail/bin,maps/lunar_tear_cave,bgm/*.ogg}
"""
import hashlib
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build-runtime"
BRANDING = ROOT / "runtime/branding/sce_sys"
CUSTOM = ROOT / "assets/custom"
OUT_VPK = ROOT / "release/VITAnum-Kaine-Zero-Test.vpk"
OUT_TESTER_VPK = ROOT / "release/VITAnum-Tester.vpk"
BETA2_DIR = ROOT / "release/VITAnum-Beta2-USB"
BETA2_ZIP = ROOT / "release/Platinum Beta 2.zip"
NDS_ROM = ROOT / "release/VITAnum-Beta1-USB/ux0/data/VITAnum/platinum.nds"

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

WHAT'S NEW / FIXED IN BETA 2
----------------------------
- Fixed Eterna Forest fog & Route 206 Cycling Road slowdown (locked 30fps!).
- Fixed Route 208 (and Route 206 / Pokemon League / Sendoff Spring / Iron
  Island) 3D terrain seam bleed that looked like stuck white snow pixels.
- Fixed full 16:9 edge-to-edge snowfall/weather particles on snow routes.
- Fixed overworld poison slowdown, keyboard/menu double-step skips, FPS
  counter display, widescreen menu fade-ins, summary screen flash, and slow
  battle HP bar drain.
- Added a Dev Room Music Player PC (press A on the PC right in front of spawn
  in the Dev Room to play all in-game Platinum music!).
- Added `1-Hit KO` toggle and QA warps for Eterna Forest, Route 206 (Cycling
  Road), Route 208, Route 216 (Heavy Snow), and Route 217 (Blizzard).
- Experimental Custom Content is DISABLED by default for clean vanilla QA.
  If you want to preview early custom bosses/maps/NPCs (may be unstable!),
  open Dev Menu (L + Start) -> INFO -> `Enable Custom Content (UNSTABLE)`.
  Please back up `ux0:data/VITAnum/save.bin` before enabling it!

CONTROLS & DEVELOPER MENU
-------------------------
- Standard PS Vita / DS controls + Touchscreen support.
- Press L + Start in the overworld or in battle to open the 5-tab QA Dev Menu:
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
    * INFO      : Live Map ID, Pos (X, Z), Heap Used KB, Active Toggles, and
                  optional `Enable Custom Content (UNSTABLE)` switch
  (Dev Menu changes stay in RAM only until you explicitly save in-game.)

KNOWN EXCLUSIONS IN BETA 2
--------------------------
- Wi-Fi / GTS / Union Room / local wireless multiplayer and GBA Slot-2 are
  excluded for now (single-player focus).
- Microphone blow-traps in the Underground use the R button.

BUG REPORTING
-------------
Please submit every bug (separate submission per bug - multiple submissions are
encouraged!) using the QA form:
  https://docs.google.com/forms/d/e/1FAIpQLScj6DTnAGn5vOdySQODTITHwGlzyRqOWLnSBFkzcXP2OLfrSg/viewform?usp=dialog

If the game hasn't crashed, press L + Start -> L to INFO and include:
  Map ID, Pos (X, Z), Heap Used KB, and any active Dev Menu toggles.
If it crashes, you can also share `ux0:data/VITAnum/boot.log` and `save.bin`.
"""

CUSTOM_DIRS = [
    "zero/bin",
    "kaine/bin",
    "floette_lunar_tear/bin",
    "mikhail/bin",
    "accord/bin",
    "victoria/bin",
    "serra/bin",
    "zinnia/bin",
    "maps/lunar_tear_cave",
    "maps/floaroma_grotto",
    "maps/birth_island",
    "maps/faraway_island",
    "maps/sky_pillar",
    "gallery",
    "sfx",
]
BGM_FILES = [
    "bgm/battle_zero.ogg",
    "bgm/cave_kaine.ogg",
    "bgm/peak_wind.ogg",
    "bgm/battle_deoxys.ogg",
    "bgm/faraway_island.ogg",
    "bgm/battle_mew.ogg",
    "bgm/battle_reborn_gym.ogg",
    "bgm/battle_zinnia.ogg",
    "bgm/battle_rayquaza.ogg",
    "bgm/sky_pillar.ogg",
]


def pack_one(out_path: Path, tester_default_off: bool = False):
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

        for sub in CUSTOM_DIRS:
            d = CUSTOM / sub
            assert d.is_dir(), f"Missing custom dir {d}"
            files = sorted(p for p in d.iterdir() if p.is_file())
            assert files, f"Empty custom dir {d}"
            for p in files:
                zf.write(p, f"assets/custom/{sub}/{p.name}")

        for rel in BGM_FILES:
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
    mode = "TESTER (custom OFF by default)" if tester_default_off else "DEV (custom ON by default)"
    print(f"Packed {out_path} [{mode}] ({out_path.stat().st_size:,} B, {len(names)} entries)")
    print(f"  eboot.bin sha256 : {eboot_sha}")
    print(f"  VPK sha256       : {vpk_sha}")


def pack_beta2_bundle():
    assert NDS_ROM.is_file(), f"Missing unmodified ROM at {NDS_ROM}"
    assert OUT_TESTER_VPK.is_file(), f"Missing {OUT_TESTER_VPK}"
    rom_dst = BETA2_DIR / "ux0/data/VITAnum/platinum.nds"
    rom_dst.parent.mkdir(parents=True, exist_ok=True)
    if not rom_dst.is_file() or rom_dst.stat().st_size != NDS_ROM.stat().st_size:
        shutil.copy2(NDS_ROM, rom_dst)
    vpk_dst = BETA2_DIR / "VITAnum-Beta2.vpk"
    shutil.copy2(OUT_TESTER_VPK, vpk_dst)
    readme_dst = BETA2_DIR / "README-TESTERS.txt"
    readme_dst.write_text(BETA2_README.lstrip("\n"), encoding="utf-8")

    tmp_zip = BETA2_ZIP.with_suffix(".zip.tmp")
    with zipfile.ZipFile(tmp_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        zf.write(vpk_dst, "VITAnum-Beta2-USB/VITAnum-Beta2.vpk", compress_type=zipfile.ZIP_STORED)
        zf.write(readme_dst, "VITAnum-Beta2-USB/README-TESTERS.txt")
        zf.write(rom_dst, "VITAnum-Beta2-USB/ux0/data/VITAnum/platinum.nds")
    tmp_zip.replace(BETA2_ZIP)
    print(f"Packed Tester Bundle: {BETA2_DIR}")
    print(f"Packed Tester ZIP   : {BETA2_ZIP} ({BETA2_ZIP.stat().st_size:,} B)")


def main():
    pack_one(OUT_VPK, tester_default_off=False)
    pack_one(OUT_TESTER_VPK, tester_default_off=True)
    pack_beta2_bundle()


if __name__ == "__main__":
    main()
