"""Generate verified Vita SDK source overrides without changing the dependency."""

import importlib.util
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def apply_sdk_patches(output: Path) -> dict[str, Path]:
    engine = ROOT / "engine"
    sdk = engine / "subprojects/libntr"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", engine / "tools/scripts/sync_libntr_patch.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    replacements = {}
    for patch in sorted((ROOT / "patches/libntr").glob("*.patch")):
        for name, (original, updated, section) in helper.sections(patch.read_bytes()).items():
            relative = Path(name)
            if relative.is_absolute() or ".." in relative.parts or relative.parts[0] != "libraries" or relative.suffix not in {".c", ".cpp"}:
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
