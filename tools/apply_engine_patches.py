"""Apply verified Vita patches while preserving unknown local engine changes."""

import importlib.util
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def apply_engine_patches() -> None:
    engine = ROOT / "engine"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", engine / "tools/scripts/sync_libntr_patch.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    patched_paths = set()
    changes = []
    for patch in sorted((ROOT / "patches").glob("*.patch")):
        for name, (original, updated, section) in helper.sections(patch.read_bytes()).items():
            if name in patched_paths:
                raise ValueError(f"Multiple patches target {name}; combine them into one patch.")
            relative = Path(name)
            if relative.is_absolute() or ".." in relative.parts or relative.parts[0] not in {"src", "include"} or (relative.suffix not in {".c", ".h"} and name != "src/port/rom_import.cpp"):
                raise ValueError(f"Unsupported engine patch path {name}.")
            target = engine / relative
            existing = target.read_bytes()
            before = existing.replace(b"\r\n", b"\n")
            patched_paths.add(name)
            if helper.blob_hash(before).startswith(updated):
                continue
            if not helper.blob_hash(before).startswith(original):
                raise ValueError(f"Engine patch base differs at {name}. Its local changes were preserved.")
            after = helper.apply_section(before, section)
            if not helper.blob_hash(after).startswith(updated):
                raise ValueError(f"Engine patch result failed to verify at {name}.")
            changes.append((target, existing, after))
    for target, existing, _ in changes:
        if target.read_bytes() != existing:
            raise ValueError(f"An engine file changed during patch preparation at {target}.")
    for target, _, after in changes:
        target.write_bytes(after)
    print(f"Verified {len(patched_paths)} Vita-patched engine files.")
