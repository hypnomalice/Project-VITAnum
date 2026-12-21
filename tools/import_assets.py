#!/usr/bin/env python3
"""Validate the supported dump and run the upstream importer without a window."""

import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--destination", type=Path, default=ROOT / "local-data/platinum")
    parser.add_argument("--importer", type=Path, default=ROOT / "build-host/vitanum-import")
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location("check_rom", ROOT / "runtime/check_rom.py")
    validator = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(validator)
    try:
        profile = validator.check_rom(args.rom)
        if not args.importer.is_file():
            raise ValueError("Build the headless importer before importing game data.")
        subprocess.run([str(args.importer), str(args.rom.resolve()), str(args.destination.resolve())], check=True)
        (args.destination / "rom-profile.json").write_text(json.dumps(profile, indent=2) + "\n")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Import failed. {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
