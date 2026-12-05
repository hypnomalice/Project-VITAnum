#!/usr/bin/env python3
"""Reuse the upstream constant definitions and game source list for the Vita build."""

import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
from apply_engine_patches import apply_engine_patches


ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    engine = ROOT / "engine"
    output = args.output.resolve()
    generated = output / "generated"
    generated.mkdir(parents=True, exist_ok=True)
    version = (engine / "VERSION.txt").read_text().splitlines()[0].strip()
    version_header = output / "pokeplatinum_version.h"
    version_content = f"#pragma once\n#define POKEPLATINUM_VERSION {json.dumps(version)}\n"
    if not version_header.exists() or version_header.read_text() != version_content:
        version_header.write_text(version_content)
    definition = (engine / "generated/meson.build").read_text()
    start = definition.index("{", definition.index("metang_generators ="))
    end = definition.index("\nc_consts_generators", start)
    generators = ast.literal_eval(definition[start:end].strip())
    cache_path = output / "constant-cache.json"
    try:
        cache = json.loads(cache_path.read_text())
    except (OSError, ValueError):
        cache = {}
    generator_hash = hashlib.sha256()
    for module in sorted((engine / "subprojects/metang").rglob("*.py")):
        generator_hash.update(module.read_bytes())
    cache_updates = {}
    for name, settings in generators.items():
        source = engine / "generated" / (name + ".txt")
        header = generated / (name + ".h")
        fingerprint = hashlib.sha256(generator_hash.digest() + source.read_bytes() + json.dumps(settings, sort_keys=True).encode()).hexdigest()
        previous = cache.get(name, {})
        if header.is_file() and previous.get("input") == fingerprint and previous.get("output") == hashlib.sha256(header.read_bytes()).hexdigest():
            cache_updates[name] = previous
            continue
        subprocess.run([
            sys.executable, str(engine / "subprojects/metang/metang.py"), settings["type"],
            "--tag-name", settings["tag"], "--guard", "POKEPLATINUM_GENERATED",
            "--output", str(header), *settings.get("extra", []), str(source),
        ], check=True)
        cache_updates[name] = {"input": fingerprint, "output": hashlib.sha256(header.read_bytes()).hexdigest()}
    cache_path.write_text(json.dumps(cache_updates, indent=2) + "\n")

    # This upstream-only menu icon is built by Meson alongside the constants.
    # Keep its generated binary and header in the build tree as well.
    converter = ROOT / "build-host/nitrogfx"
    if not converter.is_file():
        raise ValueError("Build the headless host tools with tools/build_host_tools.py first.")
    mods_output = output / "mods"
    mods_output.mkdir(exist_ok=True)
    icon = mods_output / "mod_loader_icon.NCGR"
    header = mods_output / "mod_loader_icon.h"
    icon_source = engine / "mods/mod_loader/res/graphics/start_menu/icon.png"
    embedder = engine / "mods/mod_loader/embed_icon.py"
    inputs = (icon_source, converter, embedder)
    if not header.is_file() or any(path.stat().st_mtime_ns > header.stat().st_mtime_ns for path in inputs):
        subprocess.run([str(converter), str(icon_source), str(icon), "-clobbersize", "-version101"], check=True)
        subprocess.run([sys.executable, str(embedder), str(icon), str(header)], check=True)

    source_definition = (engine / "src/meson.build").read_text()
    sources = re.findall(r"'([^']+\.c)'", source_definition)
    # The desktop inspector and debug dialogs are frontend implementation files.
    # Their Vita replacements will be supplied by the platform integration.
    desktop_frontend = {
        "port/debug_field.c", "port/sim_gui_prj.c", "port/gui_createitem.c",
        "port/gui_createmon.c", "port/gui_fieldinfo.c", "port/gui_mapjump.c",
    }
    apply_engine_patches()
    selected = [engine / "src" / name for name in sources if name not in desktop_frontend]
    missing = [str(path) for path in selected if not path.is_file()]
    if missing:
        raise ValueError("Upstream game source files are missing. " + ", ".join(missing))
    cmake = "set(VITANUM_GAME_SOURCES\n" + "".join(f'    "{path.as_posix()}"\n' for path in selected) + ")\n"
    (output / "game_sources.cmake").write_text(cmake)
    print(f"Generated {len(generators)} constant headers and selected {len(selected)} game source files.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Game build generation failed. {error}", file=sys.stderr)
        sys.exit(1)
