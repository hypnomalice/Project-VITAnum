#!/usr/bin/env python3
"""Select the original portable WiFi, DWC, and voice source manifests."""

import argparse
import json
from pathlib import Path
import re
from generate_sdk_build import sources_for
from apply_sdk_patches import apply_source_overrides


ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    projects = ROOT / "engine/subprojects"
    definitions = []
    wifi = []
    dwc = []
    for name in ("cps", "soc", "ssl", "wcm"):
        manifest = projects / "libntrwifi/libraries" / name / "src/meson.build"
        definitions.append(manifest)
        wifi += sources_for(manifest, f"lib{name}_srcs")
    # GameSpy's portable build delegates MD5 to the real SDK implementation.
    # Keep that original adapter, without the socket or SSL fallback stubs.
    manifest = projects / "libntrwifi/libraries/stubs/md5/src/meson.build"
    definitions.append(manifest)
    wifi += sources_for(manifest, "libstubsmd5_srcs")
    for name in ("ac", "account", "auth", "base", "bm", "nd", "nhttp"):
        manifest = projects / "libntrdwc/libraries" / name / "src/meson.build"
        definitions.append(manifest)
        dwc += sources_for(manifest, f"libdwc{name}_srcs")
    for name in ("chat", "common", "ghttp", "gp", "gstats", "gt2", "natneg", "qr2", "serverbrowsing"):
        manifest = projects / "libntrdwc/libraries/gs" / name / "meson.build"
        definitions.append(manifest)
        text = re.sub(r"#.*", "", manifest.read_text())
        matches = re.findall(r"sources:\s*files\(([^)]*)\)", text, re.S)
        if len(matches) != 1:
            raise ValueError(f"Review the original GameSpy source expression: {manifest}")
        for relative in re.findall(r"'([^']+)'", matches[0]):
            source = (manifest.parent / relative).resolve()
            if source.suffix != ".c" or not source.is_file() or not source.is_relative_to(projects):
                raise ValueError(f"Unexpected communication source: {source}")
            dwc.append(source)
    manifest = projects / "libvct/src/meson.build"
    definitions.append(manifest)
    voice = sources_for(manifest, "libvct_srcs")
    inventory = {"wifi": wifi, "dwc": dwc, "voice": voice}
    replacements = apply_source_overrides(projects / "libntrwifi", ROOT / "patches/libntrwifi", output / "patched")
    wifi = [replacements.get(path.relative_to(projects / "libntrwifi").as_posix(), path) for path in wifi]
    content = ""
    for name, paths in (("WIFI_SOURCES", wifi), ("DWC_SOURCES", dwc), ("VOICE_SOURCES", voice), ("COMMUNICATION_DEFINITIONS", definitions), ("COMMUNICATION_PATCH_INPUTS", [projects / "libntrwifi" / name for name in replacements])):
        content += f"set({name}\n" + "".join(f'    "{path.as_posix()}"\n' for path in dict.fromkeys(paths)) + ")\n"
    target = output / "communication_sources.cmake"
    if not target.is_file() or target.read_text() != content:
        target.write_text(content)
    (output / "source-inventory.json").write_text(json.dumps({name: [path.relative_to(projects).as_posix() for path in paths] for name, paths in inventory.items()}, indent=2) + "\n")
    print("Selected original communication sources: " + ", ".join(f"{name}={len(paths)}" for name, paths in inventory.items()))


if __name__ == "__main__":
    main()
