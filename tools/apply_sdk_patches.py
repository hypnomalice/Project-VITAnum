"""Generate verified Vita SDK source overrides without changing the dependency."""

import importlib.util
import hashlib
from apply_libntr_base import apply_base_patches
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def apply_sdk_patches(output: Path) -> dict[str, Path]:
    apply_base_patches()
    replacements = apply_source_overrides(ROOT / "engine/subprojects/libntr", ROOT / "patches/libntr", output)
    # A newly shadowed SDK header is absent from existing compiler depfiles.
    # Include a content fingerprint in every native translation unit so adding
    # or removing an override invalidates PCHs as well as ordinary objects.
    digest = hashlib.sha256()
    for name, path in sorted(replacements.items()):
        if name.startswith("include/"):
            digest.update(name.encode()); digest.update(path.read_bytes())
    fingerprint = output / "vitanum_sdk_overrides.h"
    content = '#define VITANUM_SDK_OVERRIDE_HASH "' + digest.hexdigest() + '"\n'
    if not fingerprint.is_file() or fingerprint.read_text() != content:
        fingerprint.parent.mkdir(parents=True, exist_ok=True)
        fingerprint.write_text(content)
    return replacements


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
            if helper.blob_hash(before).startswith(updated):
                after = before
            else:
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
