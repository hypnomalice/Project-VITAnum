#!/usr/bin/env python3
"""Reject player data and generated files from the index or outgoing Git history."""

import argparse
from pathlib import Path, PurePosixPath
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
BLOCKED_SUFFIXES = {
    ".nds", ".srl", ".sav", ".dsv", ".duc", ".narc", ".ncgr", ".nclr", ".nscr",
    ".4bpp", ".gbapal", ".vpk", ".elf", ".velf", ".o", ".a", ".zip", ".7z", ".rar",
    ".obj", ".exe", ".dll", ".pdb", ".self", ".suprx", ".skprx", ".sfo", ".lib", ".gxp",
}
BLOCKED_FOLDERS = {"assets", "roms", "saves", "imported", "local-data", "local-mods", "mockups", "outputs", "__pycache__", ".unslop-anything"}


def git(*arguments: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(ROOT), *arguments])


def forbidden_path(name: str) -> bool:
    path = PurePosixPath(name.lower())
    return path.suffix in BLOCKED_SUFFIXES or any(
        part in BLOCKED_FOLDERS or part == "build" or part.startswith("build-")
        for part in path.parts[:-1]
    )


def forbidden_header(data: bytes) -> bool:
    return data.startswith((b"POKEMON PL", b"NARC", b"\x7fELF", b"MZ", b"PK\x03\x04")) or data[192:200] == bytes.fromhex("24ffae51699aa221")


def blob_header(object_id: str) -> bytes:
    command = ["git", "-C", str(ROOT), "cat-file", "blob", object_id]
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
        header = process.stdout.read(512)
        # Drain the pipe before closing it: Windows Git otherwise reports a
        # broken stdout stream for large source files. Keep memory bounded.
        while process.stdout.read(65536):
            pass
        error = process.stderr.read()
        result = process.wait()
        if result:
            raise subprocess.CalledProcessError(result, command, stderr=error)
        return header


def check_objects(objects: set[tuple[str, str]]) -> list[str]:
    blocked = []
    for object_id, name in objects:
        if forbidden_path(name) or forbidden_header(blob_header(object_id)):
            blocked.append(name)
    return blocked


def staged_objects() -> set[tuple[str, str]]:
    result = set()
    for entry in git("ls-files", "--stage", "-z").split(b"\0"):
        if not entry:
            continue
        metadata, name = entry.split(b"\t", 1)
        mode, object_id, _ = metadata.decode().split()
        if mode != "160000":
            result.add((object_id, name.decode("utf-8")))
    return result


def outgoing_objects() -> set[tuple[str, str]]:
    revisions = []
    for line in sys.stdin:
        _, local_id, _, _ = line.split()
        if local_id != "0" * 40:
            revisions.append(local_id)
    result = set()
    if not revisions:
        return result
    for commit in git("rev-list", *revisions).decode("ascii").splitlines():
        for entry in git("ls-tree", "-r", "-z", commit).split(b"\0"):
            if not entry:
                continue
            metadata, name = entry.split(b"\t", 1)
            _, kind, object_id = metadata.decode("ascii").split()
            if kind == "blob":
                result.add((object_id, name.decode("utf-8")))
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--index", action="store_true", help="Check the staged snapshot")
    parser.add_argument("--files", nargs="+", type=Path, help="Check local files without staging them")
    parser.add_argument("remote", nargs="*")
    args = parser.parse_args()
    try:
        if args.files:
            blocked = []
            for path in args.files:
                with path.open("rb") as source:
                    header = source.read(512)
                try:
                    name = path.resolve().relative_to(ROOT).as_posix()
                except ValueError:
                    name = path.as_posix()
                if forbidden_path(name) or forbidden_header(header):
                    blocked.append(path.name)
        else:
            blocked = check_objects(staged_objects() if args.index else outgoing_objects())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Push guard could not finish. {error}", file=sys.stderr)
        return 1
    if blocked:
        print("Push guard rejected player data or generated files", file=sys.stderr)
        for name in sorted(set(blocked)):
            print(f"  {name}", file=sys.stderr)
        return 1
    print("Push guard passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
