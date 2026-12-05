#!/usr/bin/env python3
"""Generate the native compatibility profile from the same JSON as the PC check."""

import argparse
import json
from pathlib import Path
import re


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    profiles = json.loads(args.profile.read_text())["roms"]
    if len(profiles) != 1:
        raise ValueError("The native gate currently requires exactly one supported ROM profile.")
    profile = profiles[0]
    if not re.fullmatch(r"[0-9a-f]{64}", profile["sha256"]):
        raise ValueError("Invalid SHA-256 profile.")
    if not re.fullmatch(r"[A-Z0-9]{4}", profile["game_code"]):
        raise ValueError("Invalid Nintendo DS game code.")
    content = (
        "/* Generated from supported_roms.json. */\n#pragma once\n#include <stdint.h>\n"
        f'#define VITANUM_ROM_SHA256 "{profile["sha256"]}"\n'
        f'#define VITANUM_ROM_GAME_CODE "{profile["game_code"]}"\n'
        f'#define VITANUM_ROM_SIZE UINT64_C({int(profile["size"])})\n'
        f'#define VITANUM_ROM_REVISION {int(profile["revision"])}\n'
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.exists() or args.output.read_text() != content:
        args.output.write_text(content)


if __name__ == "__main__":
    main()
