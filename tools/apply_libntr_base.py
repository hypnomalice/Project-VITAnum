"""Restore verified local libntr changes before applying Vita SDK overrides."""
import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def patch_helper():
    path = ROOT / 'engine/tools/scripts/sync_libntr_patch.py'
    spec = importlib.util.spec_from_file_location('vitanum_libntr_patch', path)
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    return helper


def local_versions():
    helper = patch_helper()
    canonical = helper.sections((ROOT / 'engine/subprojects/packagefiles/libntr-pokeplatinum.patch').read_bytes().replace(b'\r\n', b'\n'))
    versions = {}
    for patch in sorted((ROOT / 'patches/libntr-base').glob('*.patch')):
        for name, entry in helper.sections(patch.read_bytes()).items():
            path = Path(name)
            if path.is_absolute() or '..' in path.parts or path.parts[0] not in {'libraries', 'include'} or path.suffix not in {'.c', '.cpp', '.h'}:
                raise ValueError(f'Unsupported local libntr patch path: {name}')
            before, after, _ = entry
            if name in versions or name not in canonical or not before.startswith(canonical[name][1]):
                raise ValueError(f'Local libntr patch base changed or duplicates a target: {name}')
            if not before or not after:
                raise ValueError(f'Missing local libntr patch hashes: {name}')
            versions[name] = entry
    return versions


def apply_base_patches(dependency=None, versions=None):
    dependency = Path(dependency) if dependency is not None else ROOT / 'engine/subprojects/libntr'
    helper = patch_helper()
    versions = local_versions() if versions is None else versions
    changes = []
    for name, (before, after, section) in versions.items():
        target = dependency / name
        if target.is_symlink() or not target.resolve().is_relative_to(dependency.resolve()):
            raise ValueError(f'Unsafe local libntr target: {name}')
        existing = target.read_bytes()
        normalized = existing.replace(b'\r\n', b'\n')
        digest = helper.blob_hash(normalized)
        if digest == after:
            continue
        if digest != before:
            raise ValueError(f'Unknown local libntr changes preserved at {name}')
        updated = helper.apply_section(normalized, section)
        if helper.blob_hash(updated) != after:
            raise ValueError(f'Local libntr patch verification failed at {name}')
        changes.append((target, existing, updated))
    for target, existing, _ in changes:
        if target.read_bytes() != existing:
            raise ValueError(f'libntr changed during verification: {target}')
    for target, _, updated in changes:
        target.write_bytes(updated)
    return len(changes)


if __name__ == '__main__':
    print(f'Applied {apply_base_patches()} verified local libntr source updates.')
