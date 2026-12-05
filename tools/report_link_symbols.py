#!/usr/bin/env python3
"""Inventory remaining symbols across game objects and compiled support archives.

This includes unused archive members. It guides integration; it is not a game
link or a statement that every reported symbol is required at runtime.
"""

import argparse
from collections import Counter, defaultdict
import json
import os
from pathlib import Path
import re
import shlex
import subprocess


ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-build", type=Path, default=ROOT / "build-runtime")
    parser.add_argument("--sdk-build", type=Path, help="SDK build directory, if different from --game-build")
    args = parser.parse_args()
    build = args.game_build.resolve()
    sdk_build = args.sdk_build.resolve() if args.sdk_build else build
    sdk = Path(os.environ["VITASDK"])
    artifacts = []
    commands = json.loads((build / "compile_commands.json").read_text())
    for entry in commands:
        source = Path(entry["file"]).resolve()
        if source.suffix != ".c" or not source.is_relative_to(ROOT / "engine/src"):
            continue
        arguments = shlex.split(entry["command"])
        output = Path(entry.get("output") or arguments[arguments.index("-o") + 1])
        artifacts.append(output if output.is_absolute() else Path(entry["directory"]) / output)
    artifacts += [build / name for name in (
        "libplatinum_fx.a", "libplatinum_nitrosystem.a", "libplatinum_audio.a",
        "libplatinum_renderer.a", "libvitanum_assets.a", "libvitanum_view.a", "rom/libvitanum_rom.a",
    )]
    artifacts += [sdk_build / "libplatinum_nitro.a"]
    if (build / "libplatinum_game_support.a").is_file():
        artifacts.append(build / "libplatinum_game_support.a")
    if (build / "libplatinum_registers.a").is_file():
        artifacts.append(build / "libplatinum_registers.a")
    if (build / "libplatinum_runtime_util.a").is_file():
        artifacts.append(build / "libplatinum_runtime_util.a")
    crypto = build / "libvitanum_crypto.a"
    if not crypto.is_file():
        crypto = sdk_build / "libvitanum_crypto.a"
    if crypto.is_file():
        artifacts.append(crypto)
    artifacts += [ROOT / "toolchain/target/lib" / name for name in (
        "libSDL2.a", "libvitaGL.a", "libvitashark.a", "libSceShaccCgExt.a", "libmathneon.a", "libenet.a",
    )]
    for artifact in artifacts:
        if not artifact.is_file():
            raise ValueError(f"Build the missing artifact first: {artifact}")
    definitions = set()
    strong = defaultdict(list)
    references = defaultdict(list)
    pattern = re.compile(r"^(.+?): (\S+) ([A-Za-z?])(?:\s|$)")
    for offset in range(0, len(artifacts), 64):
        output = subprocess.check_output([
            str(sdk / "bin/arm-vita-eabi-nm"), "-A", "-P", "-g",
            *map(str, artifacts[offset:offset + 64]),
        ], text=True)
        for line in output.splitlines():
            match = pattern.match(line)
            if not match:
                if line.strip():
                    raise ValueError(f"Unexpected nm output: {line}")
                continue
            owner, symbol, kind = match.groups()
            if kind == "U":
                references[symbol].append(owner)
            elif kind not in {"w", "v", "?"}:
                definitions.add(symbol)
                if kind not in {"W", "V", "u"}:
                    strong[symbol].append(owner)
    unresolved = sorted(set(references) - definitions)
    prefixes = Counter()
    for symbol in unresolved:
        match = re.match(r"[A-Za-z][A-Za-z0-9]*(?=_)", symbol)
        prefixes[match[0] if match else "other/native"] += 1
    duplicates = {name: owners for name, owners in strong.items() if len(owners) > 1}
    report = {
        "note": "Static symbol inventory includes unused members; it does not link or run the game.",
        "artifacts": len(artifacts), "unresolved_count": len(unresolved),
        "prefix_counts": dict(prefixes.most_common()),
        "unresolved": {name: references[name] for name in unresolved},
        "strong_duplicates": duplicates,
    }
    destination = build / "link-symbols.json"
    destination.write_text(json.dumps(report, indent=2) + "\n")
    print(f"Inventoried {len(artifacts)} artifacts: {len(unresolved)} unresolved symbol names, {len(duplicates)} duplicate strong definitions.")
    print("Leading prefixes: " + ", ".join(f"{name}={count}" for name, count in prefixes.most_common(15)))
    print(f"Detailed inventory written to {destination}")


if __name__ == "__main__":
    main()
