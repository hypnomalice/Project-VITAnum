#!/usr/bin/env python3
"""Prepare an isolated Vita3K filesystem using local firmware and verified inputs.

Never reads a physical console, modifies another emulator profile, or includes
player data/compiler modules in a VPK. Supports Windows and Windows-mounted WSL.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import zipfile


ROOT = Path(__file__).resolve().parents[1]
MODULE_HASH = "188adb8c34c3983d63244c32d981fd7b518a8dcfd200f5886233fface6b5fa40"
TITLE_ID = "VITANUM01"


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def windows_path(path: Path) -> str:
    path = path.resolve()
    if os.name == "nt":
        return path.as_posix()
    match = re.fullmatch(r"/mnt/([a-z])/(.*)", path.as_posix())
    if not match:
        raise ValueError("The Windows emulator profile must be on a Windows-mounted drive")
    return f"{match[1].upper()}:/{match[2]}"


def copy_verified(source: Path, target: Path, expected: str) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists():
        if digest(target) != expected:
            raise ValueError(f"Preserved unexpected existing test data: {target}")
        return
    temporary = target.with_name(target.name + ".pending")
    shutil.copyfile(source, temporary)
    if digest(temporary) != expected:
        raise ValueError(f"Copy did not verify: {temporary}")
    temporary.replace(target)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True, help="Existing Vita3K config, read only")
    parser.add_argument("--system-prefix", type=Path, required=True, help="Existing emulator firmware tree, read only")
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--shader-compiler", type=Path, required=True)
    parser.add_argument("--vpk", type=Path)
    capture = parser.add_mutually_exclusive_group()
    capture.add_argument("--capture", action="store_true", help="Enable a few guest-frame dumps for boot validation")
    capture.add_argument("--no-capture", action="store_true", help="Disable guest-frame dumps and use the source config's normal synchronization settings")
    parser.add_argument("--emulator-exe", type=Path, help="Copy an existing Windows emulator into a local runner directory")
    args = parser.parse_args()
    supported = json.loads((ROOT / "runtime/supported_roms.json").read_text())
    profiles = supported["roms"]
    rom_hash = digest(args.rom)
    profile = next((entry for entry in profiles if entry["sha256"].lower() == rom_hash), None)
    if profile is None:
        raise ValueError("The supplied ROM does not match a supported SHA-256")
    if digest(args.shader_compiler) != MODULE_HASH:
        raise ValueError("The local compiler module does not match the published SHA-256")
    base = ROOT / "local-data/vita3k"
    prefix = base / "pref"
    prefix.mkdir(parents=True, exist_ok=True)
    for partition in ("vs0", "sa0", "os0"):
        source = args.system_prefix / partition
        if not source.is_dir():
            raise ValueError(f"Required local firmware partition is missing: {source}")
        for path in source.rglob("*"):
            if path.is_symlink():
                raise ValueError(f"Do not follow firmware redirects: {path}")
            target = prefix / partition / path.relative_to(source)
            if path.is_dir():
                target.mkdir(parents=True, exist_ok=True)
            elif path.is_file() and not target.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(path, target)
    copy_verified(args.rom, prefix / "ux0/data/VITAnum/platinum.nds", rom_hash)
    copy_verified(args.shader_compiler, prefix / "ur0/data/libshacccg.suprx", MODULE_HASH)
    if args.capture:
        (prefix / "ux0/data/VITAnum/capture.enabled").write_text("Boot-test frame capture enabled\n")
    elif args.no_capture:
        (prefix / "ux0/data/VITAnum/capture.enabled").unlink(missing_ok=True)
    config = args.config.read_text(encoding="utf-8-sig")
    settings = {
        "pref-path": windows_path(prefix) + "/", "check-for-updates-mode": "0",
        "discord-rich-presence": "false", "http-enable": "false", "log-level": "2",
    }
    if args.capture or (prefix / "ux0/data/VITAnum/capture.enabled").is_file():
        # Guest glReadPixels requires GPU color surfaces to be synchronized
        # back to guest memory. The normal emulator profile is read only.
        settings["disable-surface-sync"] = "false"
        settings["async-pipeline-compilation"] = "false"
    for name, value in settings.items():
        pattern = rf"^{re.escape(name)}:.*$"
        if not re.search(pattern, config, re.M):
            raise ValueError(f"Review the current Vita3K configuration key: {name}")
        config = re.sub(pattern, lambda _: f"{name}: {value}", config, flags=re.M)
    (base / "config.yml").write_text(config)
    if args.emulator_exe:
        # Vita3K validates -r against its initial adjacent config before reading
        # -c. A private runner gives that initial load the correct filesystem
        # and keeps its host caches/logs separate as well.
        runner = base / "runner"
        runner.mkdir(parents=True, exist_ok=True)
        binaries = [args.emulator_exe, *args.emulator_exe.parent.glob("*.dll")]
        for source in binaries:
            target = runner / source.name
            if not target.exists() or target.stat().st_size != source.stat().st_size:
                shutil.copyfile(source, target)
        for name in ("shaders-builtin", "data", "icons", "translations", "plugins"):
            source = args.emulator_exe.parent / name
            if source.is_dir():
                shutil.copytree(source, runner / name, dirs_exist_ok=True)
        print(f"Prepared private emulator runner: {windows_path(runner / args.emulator_exe.name)}")
    if (base / "runner/Vita3K.exe").is_file():
        (base / "runner/config.yml").write_text(config)
    if args.vpk:
        expected_members = {"eboot.bin", "sce_sys/param.sfo"}
        with zipfile.ZipFile(args.vpk) as archive:
            members = [info for info in archive.infolist() if not info.is_dir()]
            if {info.filename for info in members} != expected_members or len(members) != 2:
                raise ValueError("The boot-test VPK must contain only executable code and metadata")
            if any(info.file_size > 64 * 1024 * 1024 for info in members):
                raise ValueError("Unexpected boot-test package member size")
            files = {info.filename: archive.read(info) for info in members}
        if not files["eboot.bin"].startswith(b"SCE\0") or not files["sce_sys/param.sfo"].startswith(b"\0PSF"):
            raise ValueError("The VPK executable/metadata headers did not verify")
        if TITLE_ID.encode() not in files["sce_sys/param.sfo"]:
            raise ValueError("The boot-test VPK uses an unexpected title ID")
        for name, data in files.items():
            target = prefix / "ux0/app" / TITLE_ID / name
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_name(target.name + ".pending")
            temporary.write_bytes(data)
            temporary.replace(target)
        print("Installed the validated code-and-metadata-only VPK into the isolated test profile.")
    (base / "provenance.json").write_text(json.dumps({
        "rom_sha256": rom_hash, "shader_compiler_sha256": MODULE_HASH,
        "shader_compiler_source": "https://github.com/AnimMouse/SceShaccCg",
        "title_id": TITLE_ID, "physical_console_access": False,
    }, indent=2) + "\n")
    print(f"Prepared isolated Windows emulator config: {windows_path(base / 'config.yml')}")
    print("Existing emulator games/saves/configuration and the physical Vita were not modified.")


if __name__ == "__main__":
    main()
