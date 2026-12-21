#!/usr/bin/env python3
"""Prepare pinned sources and build libraries into the project-local Vita prefix."""

import argparse
import configparser
import importlib.util
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
from apply_libntr_base import local_versions, apply_base_patches


ROOT = Path(__file__).resolve().parents[1]


def run(arguments: list[str], cwd: Path = ROOT, env: dict | None = None) -> None:
    subprocess.run(arguments, cwd=cwd, env=env, check=True)


def prepare_sources(group: str) -> None:
    manifest = json.loads((ROOT / "tools/dependencies.json").read_text())
    for entry in manifest[group]:
        dependency = ROOT / entry["path"]
        if not dependency.exists():
            run(["git", "init", str(dependency)])
            run(["git", "remote", "add", "origin", entry["url"]], cwd=dependency)
            run(["git", "fetch", "--no-tags", "--depth=1", "origin", entry["revision"]], cwd=dependency)
            run(["git", "checkout", "--detach", "FETCH_HEAD"], cwd=dependency)
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=dependency).decode().strip()
        if revision != entry["revision"]:
            raise ValueError(f"The existing {entry['path']} checkout uses a different revision. Its files were preserved.")


def prepare_libntr() -> None:
    engine = ROOT / "engine"
    wrap = configparser.ConfigParser()
    wrap.read(engine / "subprojects/libntr.wrap")
    settings = wrap["wrap-git"]
    dependency = engine / "subprojects/libntr"
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=dependency).decode().strip()
    if revision != settings["revision"]:
        raise ValueError("The existing libntr checkout uses a different revision. Its files were preserved.")

    helper_path = engine / "tools/scripts/sync_libntr_patch.py"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", helper_path)
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    patch = (engine / helper.PATCH).read_bytes().replace(b"\r\n", b"\n")
    changes = []
    known_local = local_versions()
    for path, (original, updated, section) in helper.sections(patch).items():
        target = dependency / path
        before = target.read_bytes()
        normalized = before.replace(b"\r\n", b"\n")
        current_hash = helper.blob_hash(normalized)
        if current_hash.startswith(updated) or (path in known_local and current_hash == known_local[path][1]):
            continue
        if not current_hash.startswith(original):
            raise ValueError(f"Local dependency changes were preserved at {path}.")
        base = helper.git(dependency, "cat-file", "blob", original)
        replacement = helper.apply_section(base, section)
        if not helper.blob_hash(replacement).startswith(updated):
            raise ValueError(f"The bundled patch result did not verify for {path}.")
        changes.append((target, before, replacement))

    for target, before, _ in changes:
        if target.read_bytes() != before:
            raise ValueError(f"A dependency file changed during preparation at {target}.")
    for target, _, replacement in changes:
        target.write_bytes(replacement)
    apply_base_patches()
    run([sys.executable, str(ROOT / "runtime/check_libntr_patch.py")])


def build_graphics(sdk: Path, env: dict, jobs: int) -> None:
    prefix = ROOT / "toolchain/target"
    build = ROOT / "toolchain/build-shacccg"
    run([
        "cmake", "-S", str(ROOT / "toolchain/SceShaccCgExt"), "-B", str(build), "-G", "Ninja",
        f"-DCMAKE_TOOLCHAIN_FILE={sdk}/share/vita.toolchain.cmake",
        f"-DCMAKE_INSTALL_PREFIX={prefix}", "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_C_FLAGS=-std=gnu11 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types",
    ], env=env)
    run(["cmake", "--build", str(build), "--parallel", str(jobs)], env=env)
    run(["cmake", "--install", str(build)], env=env)
    for name, archive, header, options in (
        ("math-neon", "libmathneon.a", "math_neon.h", []),
        ("vitaShaRK", "libvitashark.a", "vitashark.h", []),
        ("vitaGL", "libvitaGL.a", "vitaGL.h", ["NO_SPLASHSCREEN=1"]),
    ):
        source = ROOT / "toolchain" / name
        run(["make", f"-j{jobs}", f"CPPFLAGS=-I{shlex.quote(str(prefix / 'include'))}", *options], cwd=source, env=env)
        # Upstream install targets write into the shared SDK. Keep these private.
        shutil.copy2(source / archive, prefix / "lib" / archive)
        shutil.copy2(source / "source" / header, prefix / "include" / header)


def build_network(sdk: Path, env: dict, jobs: int) -> None:
    dependency = ROOT / "toolchain/ENet"
    spec = importlib.util.spec_from_file_location("sync_libntr_patch", ROOT / "engine/tools/scripts/sync_libntr_patch.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    patch = (ROOT / "patches/dependencies/enet-vita.patch").read_bytes().replace(b"\r\n", b"\n")
    for name, (original, updated, section) in helper.sections(patch).items():
        if name != "unix.c":
            raise ValueError("Unexpected ENet patch path.")
        target = dependency / name
        before = target.read_bytes().replace(b"\r\n", b"\n")
        if helper.blob_hash(before).startswith(updated):
            continue
        if not helper.blob_hash(before).startswith(original):
            raise ValueError("The ENet source differs from its expected patch base; its changes were preserved.")
        after = helper.apply_section(before, section)
        if not helper.blob_hash(after).startswith(updated):
            raise ValueError("The ENet Vita patch result did not verify.")
        target.write_bytes(after)
    prefix = ROOT / "toolchain/target"
    build = ROOT / "toolchain/build-enet"
    run([
        "cmake", "-S", str(dependency), "-B", str(build), "-G", "Ninja",
        f"-DCMAKE_TOOLCHAIN_FILE={sdk}/share/vita.toolchain.cmake",
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5", "-DCMAKE_BUILD_TYPE=Release",
        # ENet exposes enum fields in public structs. Match the game/SDK ABI.
        "-DCMAKE_C_FLAGS=-fno-short-enums -fsigned-char",
    ], env=env)
    run(["cmake", "--build", str(build), "--parallel", str(jobs)], env=env)
    shutil.copy2(build / "libenet.a", prefix / "lib/libenet.a")
    shutil.copytree(dependency / "include/enet", prefix / "include/enet", dirs_exist_ok=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--graphics", action="store_true", help="Also prepare the VitaGL renderer dependencies")
    parser.add_argument("--network", action="store_true", help="Also prepare the Vita ENet networking library")
    parser.add_argument("--jobs", type=int, default=2, choices=range(1, 9), metavar="1..8")
    args = parser.parse_args()
    try:
        sdk_value = os.environ.get("VITASDK")
        if not sdk_value:
            raise ValueError("Set VITASDK to the VitaSDK root before preparing the libraries.")
        sdk = Path(sdk_value).resolve()
        if not (sdk / "share/vita.toolchain.cmake").is_file():
            raise ValueError("VITASDK does not contain share/vita.toolchain.cmake.")
        for source in (ROOT / "engine/meson.build", ROOT / "toolchain/SDL2/CMakeLists.txt"):
            if not source.is_file():
                raise ValueError("Initialize the pinned sources with git submodule update --init.")
        prepare_sources("core")
        prepare_libntr()
        env = os.environ.copy()
        env["PATH"] = str(sdk / "bin") + os.pathsep + env.get("PATH", "")
        build = ROOT / "toolchain/build-sdl2"
        run([
            "cmake", "-S", str(ROOT / "toolchain/SDL2"), "-B", str(build), "-G", "Ninja",
            f"-DCMAKE_TOOLCHAIN_FILE={sdk}/share/vita.toolchain.cmake",
            f"-DCMAKE_INSTALL_PREFIX={ROOT}/toolchain/target",
            "-DCMAKE_BUILD_TYPE=Release", "-DSDL_SHARED=OFF", "-DSDL_STATIC=ON",
            "-DSDL_TEST=OFF", "-DSDL_TESTS=OFF", "-DSDL_STATIC_PIC=OFF",
        ], env=env)
        run(["cmake", "--build", str(build), "--parallel", str(args.jobs)], env=env)
        run(["cmake", "--install", str(build)], env=env)
        if args.graphics:
            prepare_sources("graphics")
            build_graphics(sdk, env, args.jobs)
        if args.network:
            prepare_sources("network")
            build_network(sdk, env, args.jobs)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Dependency preparation failed. {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
