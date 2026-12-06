#!/usr/bin/env python3
"""Inspect an existing ARM cross-build without running any target executable."""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
ABI_TARGETS = {
    "platinum_game", "platinum_fx", "platinum_nitrosystem", "platinum_audio",
    "platinum_renderer", "platinum_nitro", "platinum_registers",
    "platinum_runtime_util", "platinum_game_support", "vitanum_crypto",
    "platinum_frontend", "platinum_wifi", "platinum_dwc", "platinum_voice",
    "platinum_game_hooks", "vitanum",
}


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build-runtime")
    parser.add_argument("--sdk", action="store_true")
    parser.add_argument("--game-support", action="store_true")
    parser.add_argument("--renderer", action="store_true")
    parser.add_argument("--link-checks", action="store_true")
    parser.add_argument("--boot", action="store_true", help="Also inspect the fully linked native game")
    args = parser.parse_args()
    try:
        build = args.build_dir.resolve()
        sdk = os.environ.get("VITASDK")
        readelf = str(Path(sdk) / "bin/arm-vita-eabi-readelf") if sdk else shutil.which("readelf")
        require(bool(readelf), "Set VITASDK or put readelf on PATH.")
        commands = json.loads((build / "compile_commands.json").read_text())
        sources = {}
        for entry in commands:
            arguments = entry.get("arguments") or shlex.split(entry["command"])
            output = Path(entry.get("output") or arguments[arguments.index("-o") + 1])
            if not output.is_absolute():
                output = Path(entry["directory"]) / output
            match = re.search(r"CMakeFiles/([^/]+)\.dir/", output.as_posix())
            if not match or match[1] not in ABI_TARGETS:
                continue
            target = match[1]
            require(output.is_file(), f"Missing compiled object: {output}")
            for flag in ("-fno-short-enums", "-fsigned-char", "-DSDK_PORT", "-DSDK_BUILD_VITA"):
                require(flag in arguments, f"Missing {flag} for {entry['file']}")
            source = Path(entry["file"]).resolve()
            if "cmake_pch" not in source.name:
                sources.setdefault(target, []).append(source)
            if target == "platinum_game":
                require("-DLINK_PPWLOBBY" in arguments, f"Missing lobby ABI flag for {source}")
        game = sources.get("platinum_game", [])
        expected_game_sources = 1019 if args.boot else 1020
        require(len(game) == len(set(game)) == expected_game_sources,
                f"Expected {expected_game_sources} distinct game sources, found {len(game)}")
        archives = ["libplatinum_fx.a", "libplatinum_nitrosystem.a", "libplatinum_audio.a",
                    "libvitanum_assets.a", "libvitanum_view.a", "rom/libvitanum_rom.a"]
        if args.renderer:
            archives.append("libplatinum_renderer.a")
        if args.sdk:
            require(len(sources.get("platinum_nitro", [])) == 174, "Expected 174 original portable SDK sources")
            archives += ["libplatinum_nitro.a", "libplatinum_registers.a", "libplatinum_runtime_util.a"]
        if args.game_support:
            require(len(sources.get("platinum_game_support", [])) == 27, "Expected 27 original game helper sources")
            archives.append("libplatinum_game_support.a")
        if args.sdk or args.game_support:
            archives.append("libvitanum_crypto.a")
        if args.boot:
            for target, count in (("platinum_wifi", 28), ("platinum_dwc", 129), ("platinum_voice", 12)):
                require(len(sources.get(target, [])) == count, f"Expected {count} original sources for {target}")
            archives += ["libplatinum_frontend.a", "libplatinum_wifi.a", "libplatinum_dwc.a",
                         "libplatinum_voice.a", "libplatinum_game_hooks.a", "libplatinum_trainer_ai.a"]
        for name in archives:
            path = build / name
            require(path.is_file() and path.stat().st_size > 0, f"Missing archive: {path}")
            headers = subprocess.check_output([readelf, "-h", str(path)], text=True)
            machines = re.findall(r"Machine:\s*(.+)", headers)
            require(bool(machines) and all(machine.strip() == "ARM" for machine in machines),
                    f"Archive contains a non-ARM object: {path}")
            require("ELF64" not in headers, f"Archive contains a 64-bit object: {path}")
        abi = subprocess.check_output([readelf, "-A", str(build / "CMakeFiles/platinum_fx.dir/abi.c.obj")], text=True)
        require(bool(re.search(r"Tag_ABI_enum_size:\s+int", abi)), "Game enums must occupy 32 bits")
        require("Tag_ABI_VFP_args: VFP registers" in abi, "Expected hard-float calling convention")
        executables = []
        if args.link_checks:
            executables += ["vitanum-rom-linkcheck", "vitanum-import-linkcheck"]
        if args.boot:
            executables.append("vitanum")
        for executable in executables:
            header = subprocess.check_output([readelf, "-h", str(build / executable)], text=True)
            require("ELF32" in header and bool(re.search(r"Machine:\s+ARM", header))
                    and "hard-float ABI" in header, f"Unexpected executable format: {executable}")
        if args.boot:
            symbols = subprocess.check_output([readelf, "-Ws", str(build / "vitanum")], text=True)
            from generate_register_banks import layout
            symbol_addresses = {m[3]: (int(m[1],16),int(m[2])) for m in re.finditer(
                r'^\s*\d+:\s+([0-9a-fA-F]+)\s+(\d+)\s+OBJECT\s+GLOBAL\s+\w+\s+\w+\s+(\S+)\s*$',symbols,re.M)}
            for kind,size,name,bank,offset in layout()[1]:
                require(bank in symbol_addresses and name in symbol_addresses,
                        f"Missing native G3 table storage or alias: {name}")
                require(symbol_addresses[name] == (symbol_addresses[bank][0]+offset,size),
                        f"Wrong native G3 table alias address/size: {name}")
            for symbol in ("Vitanum_CardRead", "Vitanum_CardWrite", "CARDi_VitanumBackupComplete"):
                require(bool(re.search(r"\b" + symbol + r"$", symbols, re.M)),
                        f"Native save backend not linked: {symbol}; check for stale SDK precompiled headers")
            for symbol in ("Vitanum_BattleMenuInput", "Vitanum_BattleControlsTouch", "Vitanum_QABattleFixture"):
                require(bool(re.search(r"\b" + symbol + r"$", symbols, re.M)),
                        f"Native battle adapter/test hook not linked: {symbol}")
            require(bool(re.search(r"\bsceUserMainThreadStackSize$", symbols, re.M)),
                    "Real Vita build must set sceUserMainThreadStackSize")
            phdrs = subprocess.check_output([readelf, "-l", str(build / "vitanum")], text=True)
            for m in re.finditer(r"^\s*LOAD\s+\S+\s+\S+\s+\S+\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)", phdrs, re.M):
                memsz = int(m[2], 16)
                require(memsz <= 48 * 1024 * 1024,
                        f"PT_LOAD MemSiz {memsz / (1024*1024):.1f} MiB exceeds 48 MiB real-Vita loader budget (C1-14738-3)")
        report = {
            "scope": "Cross-build inspection only; no target executable was run.",
            "game_sources": len(game), "source_counts": {name: len(paths) for name, paths in sorted(sources.items())},
            "enum_bits": 32, "signed_char": True, "arm_hard_float": True,
            "archives": archives, "native_rom_link_checks": args.link_checks,
            "native_game_link": args.boot,
        }
        (build / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
        print(f"Verified {len(game)} game sources, original enum/char ABI, and {len(archives)} ARM archives.")
        if args.link_checks:
            print("Both native ROM tools link as ARM ELF32 hard-float; neither was executed.")
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        print(f"Build inspection failed. {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
