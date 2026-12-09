"""Verify canonical restoration, idempotence, and preservation of unknown edits."""
from pathlib import Path
import subprocess
import tempfile
from apply_libntr_base import ROOT, patch_helper, local_versions, apply_base_patches

helper = patch_helper()
versions = local_versions()
canonical = helper.sections((ROOT / 'engine/subprojects/packagefiles/libntr-pokeplatinum.patch').read_bytes().replace(b'\r\n', b'\n'))
dependency = ROOT / 'engine/subprojects/libntr'
with tempfile.TemporaryDirectory(prefix='vitanum-libntr-base-') as directory:
    scratch = Path(directory) / 'sdk'
    originals = {}
    for name, (before, after, _) in versions.items():
        original, _, section = canonical[name]
        base = subprocess.check_output(['git', '-C', str(dependency), 'cat-file', 'blob', original])
        expected = helper.apply_section(base, section)
        assert helper.blob_hash(expected) == before
        assert helper.blob_hash((dependency / name).read_bytes().replace(b'\r\n', b'\n')) == after
        target = scratch / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(expected)
        originals[name] = expected
    last = sorted(versions)[-1]
    (scratch / last).write_bytes(originals[last] + b'\n// unknown local work\n')
    snapshots = {name: (scratch / name).read_bytes() for name in versions}
    try:
        apply_base_patches(scratch, versions)
        raise AssertionError('Unknown local edits were accepted')
    except ValueError as error:
        assert 'preserved' in str(error)
    assert all((scratch / name).read_bytes() == data for name, data in snapshots.items())
    (scratch / last).write_bytes(originals[last])
    assert apply_base_patches(scratch, versions) == len(versions)
    assert all(helper.blob_hash((scratch / name).read_bytes()) == entry[1] for name, entry in versions.items())
    assert apply_base_patches(scratch, versions) == 0
    try:
        apply_base_patches(scratch, {'../outside.c': next(iter(versions.values()))})
        raise AssertionError('A target escaped the dependency')
    except ValueError as error:
        assert 'Unsafe' in str(error)
print(f'{len(versions)} native source layers reproduce exactly; unknown edits are preserved before any writes; repeat application is a no-op; escaping targets are rejected.')
