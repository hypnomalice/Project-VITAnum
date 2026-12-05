"""Generate verified Vita SDK source overrides without changing the dependency."""

import importlib.util
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def apply_sdk_patches(output: Path) -> dict[str, Path]:
    return apply_source_overrides(ROOT / "engine/subprojects/libntr", ROOT / "patches/libntr", output)


def apply_source_overrides(sdk: Path, patch_directory: Path, output: Path) -> dict[str, Path]:
    engine = ROOT / "engine"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", engine / "tools/scripts/sync_libntr_patch.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    replacements = {}
    for patch in sorted(patch_directory.glob("*.patch")):
        for name, (original, updated, section) in helper.sections(patch.read_bytes()).items():
            relative = Path(name)
            source_path = relative.parts[0] == "libraries" and relative.suffix in {".c", ".cpp"}
            header_path = relative.parts[0] == "include" and relative.suffix == ".h"
            if relative.is_absolute() or ".." in relative.parts or not (source_path or header_path):
                raise ValueError(f"Unsupported SDK override path {name}.")
            if name in replacements:
                raise ValueError(f"Multiple SDK overrides target {name}.")
            before = (sdk / relative).read_bytes().replace(b"\r\n", b"\n")
            if not helper.blob_hash(before).startswith(original):
                raise ValueError(f"The SDK override base changed at {name}; its files were preserved.")
            after = helper.apply_section(before, section)
            if not helper.blob_hash(after).startswith(updated):
                raise ValueError(f"The SDK override result did not verify at {name}.")
            target = output / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            if not target.is_file() or target.read_bytes() != after:
                target.write_bytes(after)
            replacements[name] = target
    return replacements


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    apply_sdk_patches(args.output.resolve())
