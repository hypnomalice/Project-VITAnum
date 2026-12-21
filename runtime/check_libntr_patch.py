#!/usr/bin/env python3
"""Verify the bundled dependency patch using the upstream synchronization helpers."""

import importlib.util
from pathlib import Path
import sys


def main() -> int:
    root = Path(__file__).resolve().parents[1] / "engine"
    helper_path = root / "tools/scripts/sync_libntr_patch.py"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", helper_path)
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    patch = (root / helper.PATCH).read_bytes().replace(b"\r\n", b"\n")
    sys.path.insert(0, str(root.parent / "tools"))
    from apply_libntr_base import local_versions
    known_local = local_versions()
    mismatches = []
    sections = helper.sections(patch)
    for path, (_, updated, _) in sections.items():
        current = (root / "subprojects/libntr" / path).read_bytes().replace(b"\r\n", b"\n")
        expected = known_local[path][1] if path in known_local else updated
        if not helper.blob_hash(current).startswith(expected):
            mismatches.append(path)
    if mismatches:
        print("Dependency patch verification failed for " + ", ".join(mismatches), file=sys.stderr)
        return 1
    print(f"Verified all {len(sections)} patched libntr files against the bundled and verified local-layer hashes.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
