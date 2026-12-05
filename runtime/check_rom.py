#!/usr/bin/env python3
"""Identify the exact player-supplied ROM accepted by this port's asset pipeline."""

import argparse
import hashlib
import json
from pathlib import Path
import sys


def check_rom(path: Path) -> dict:
    profiles = json.loads(Path(__file__).with_name("supported_roms.json").read_text())["roms"]
    digest = hashlib.sha256()
    with path.open("rb") as source:
        header = source.read(512)
        if len(header) != 512:
            raise ValueError("The file is too short to contain a Nintendo DS header.")
        digest.update(header)
        size = len(header)
        while chunk := source.read(256 * 1024):
            size += len(chunk)
            digest.update(chunk)

    fingerprint = digest.hexdigest()
    profile = next((entry for entry in profiles if entry["sha256"] == fingerprint), None)
    if profile is None:
        raise ValueError(f"Unsupported ROM SHA-256 {fingerprint}. Expected the Europe English revision 10 dump.")
    if size != profile["size"] or header[12:16] != profile["game_code"].encode("ascii") or header[30] != profile["revision"]:
        raise ValueError("The ROM metadata does not match its supported profile.")
    return {**profile, "path": str(path.resolve())}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    args = parser.parse_args()
    try:
        result = check_rom(args.rom)
    except (OSError, ValueError) as error:
        print(f"ROM check failed. {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
