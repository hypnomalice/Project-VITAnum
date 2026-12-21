#!/usr/bin/env python3
"""Select the pinned NitroSDK 4 portable C sources from its original manifests."""

import argparse
import json
from pathlib import Path
import re
import sys
from apply_sdk_patches import apply_sdk_patches


ROOT = Path(__file__).resolve().parents[1]
COMPONENTS = (
    "card", "cp", "ctrdg", "demo", "dgt", "env", "ext", "fs", "gx", "init",
    "math", "mb", "mi", "os", "prc", "pxi", "rtc", "snd", "spi", "std",
    "utest", "wbt", "wfs", "wm", "wvr", "sim7",
)


def sources_for(definition: Path, variable: str) -> list[Path]:
    lines = definition.read_text().splitlines()
    conditions = []
    result = []
    index = 0
    while index < len(lines):
        line = lines[index].split("#", 1)[0].strip()
        index += 1
        if not line:
            continue
        if line.startswith("if("):
            match = re.fullmatch(r"if\(sdk_version_major == ([45])\)", line)
            if not match:
                raise ValueError(f"Review the new source condition in {definition}: {line}")
            conditions.append(int(match[1]) == 4)
            continue
        if line == "endif":
            if not conditions:
                raise ValueError(f"Unbalanced source condition in {definition}")
            conditions.pop()
            continue
        if line == "else" or line.startswith("elif"):
            raise ValueError(f"Review the new source branch in {definition}: {line}")
        match = re.match(r"(\w+)\s*(\+?=)\s*files\(", line)
        if not match:
            raise ValueError(f"Review the new source expression in {definition}: {line}")
        expression = line
        while expression.count("(") > expression.count(")"):
            if index >= len(lines):
                raise ValueError(f"Unterminated source list in {definition}")
            expression += "\n" + lines[index].split("#", 1)[0]
            index += 1
        if match[1] != variable or not all(conditions):
            continue
        if match[2] == "=":
            result = []
        for name in re.findall(r"'([^']+)'", expression):
            path = definition.parent / name
            if path.suffix != ".c" or not path.is_file():
                raise ValueError(f"Expected a portable C source at {path}")
            result.append(path)
    if conditions or not result:
        raise ValueError(f"No complete source list for {variable} in {definition}")
    return list(dict.fromkeys(result))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    sdk = ROOT / "engine/subprojects/libntr"
    inventory = {}
    definitions = []
    includes = [sdk / "libraries/sim/include", sdk / "include/nitro_wl/ARM7"]
    for component in COMPONENTS:
        directory = sdk / "libraries" / component
        definition = directory / "src/meson.build"
        definitions.append(definition)
        inventory[component] = sources_for(definition, f"lib{component}_srcs")
        if (directory / "include").is_dir():
            includes.append(directory / "include")
    sources = list(dict.fromkeys(path for paths in inventory.values() for path in paths))
    replacements = apply_sdk_patches(output / "patched")
    includes.insert(0, output / "patched/include")
    sources = [replacements.get(path.relative_to(sdk).as_posix(), path) for path in sources]
    content = ""
    for name, paths in (("VITANUM_NITRO_SOURCES", sources), ("VITANUM_NITRO_DEFINITIONS", definitions), ("VITANUM_NITRO_INCLUDES", includes), ("VITANUM_NITRO_PATCH_INPUTS", [sdk / name for name in replacements])):
        content += f"set({name}\n" + "".join(f'    "{path.as_posix()}"\n' for path in paths) + ")\n"
    (output / "sdk_sources.cmake").write_text(content)
    (output / "source-inventory.json").write_text(json.dumps({name: [str(path.relative_to(sdk)) for path in paths] for name, paths in inventory.items()}, indent=2) + "\n")
    print(f"Selected {len(sources)} portable SDK 4 sources across {len(inventory)} components.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        print(f"SDK source generation failed. {error}", file=sys.stderr)
        sys.exit(1)
