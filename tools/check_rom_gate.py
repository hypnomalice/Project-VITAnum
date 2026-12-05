#!/usr/bin/env python3
"""Check native SHA-256 streaming and importer rejection without opening a window."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, help="Also verify the player's supported dump")
    args = parser.parse_args()
    checker = ROOT / "build-host/vitanum-check-rom"
    importer = ROOT / "build-host/vitanum-import"
    fixtures = [b"", b"abc", b"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", b"a" * 1_000_000]
    fixtures += [bytes(index % 251 for index in range(size)) for size in (32767, 32768, 32769, 65537)]
    forged_header = bytearray(512)
    forged_header[:10] = b"POKEMON PL"
    forged_header[12:16] = b"CPUE"
    forged_header[30] = 10
    fixtures.append(bytes(forged_header))
    with tempfile.TemporaryDirectory(prefix="rom-gate-", dir=ROOT / "build-host") as directory:
        work = Path(directory)
        for index, content in enumerate(fixtures):
            fixture = work / f"fixture-{index}.bin"
            fixture.write_bytes(content)
            result = subprocess.run([str(checker), str(fixture)], capture_output=True, text=True)
            expected = hashlib.sha256(content).hexdigest()
            if result.returncode != 1 or f"SHA-256 {expected}\n" not in result.stdout:
                raise RuntimeError(f"Native hash or rejection failed for fixture {index}: {result.stdout} {result.stderr}")
        missing = subprocess.run([str(checker), str(work / "missing.bin")], capture_output=True, text=True)
        if missing.returncode != 1 or "Cannot open ROM" not in missing.stdout:
            raise RuntimeError("Native gate did not report an unreadable file correctly.")
        # Correct size and header are insufficient: the complete payload must
        # match the supported digest before the native importer accepts it.
        profile = json.loads((ROOT / "runtime/supported_roms.json").read_text())["roms"][0]
        forged = work / "metadata-only.bin"
        with forged.open("wb") as output:
            output.write(forged_header)
            output.truncate(profile["size"])
        result = subprocess.run([str(checker), str(forged)], capture_output=True, text=True)
        with forged.open("rb") as source:
            expected = hashlib.file_digest(source, "sha256").hexdigest()
        if result.returncode != 1 or f"SHA-256 {expected}\n" not in result.stdout or "Unsupported dump" not in result.stdout:
            raise RuntimeError("Native gate accepted forged metadata or failed to hash the complete payload.")
        destination = work / "must-not-be-created"
        rejected = subprocess.run([str(importer), str(forged), str(destination)], capture_output=True, text=True)
        if rejected.returncode != 1 or destination.exists():
            raise RuntimeError("Importer created output for an unsupported dump.")
    if args.rom:
        subprocess.run([str(checker), str(args.rom.resolve())], check=True)
    print(f"Native gate passed {len(fixtures) + 1} hash/rejection fixtures, missing-file handling, and importer output protection.")


if __name__ == "__main__":
    main()
