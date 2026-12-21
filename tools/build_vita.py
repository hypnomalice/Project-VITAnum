#!/usr/bin/env python3
"""Cross-compile the Vita runtime components without launching an emulator."""

import argparse
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build-runtime")
    parser.add_argument("--support-only", action="store_true", help="Build the platform support libraries without game objects")
    parser.add_argument("--renderer", action="store_true", help="Also compile the original renderer against VitaGL")
    parser.add_argument("--link-checks", action="store_true", help="Link the native ROM tools for ARM without running them")
    parser.add_argument("--sdk", action="store_true", help="Also compile the remaining portable NitroSDK libraries")
    parser.add_argument("--game-support", action="store_true", help="Also compile the original particle, crypto, and lobby libraries")
    parser.add_argument("--boot", action="store_true", help="Link the native game and package an experimental boot-test VPK")
    parser.add_argument("--target", help="Build one named CMake target instead of all components")
    parser.add_argument("--keep-going", action="store_true", help="Collect errors from independent Ninja targets in one build")
    parser.add_argument("--jobs", type=int, default=2, choices=range(1, 9), metavar="1..8")
    args = parser.parse_args()
    try:
        sdk_value = os.environ.get("VITASDK")
        if not sdk_value:
            raise ValueError("Set VITASDK to the VitaSDK root.")
        sdk = Path(sdk_value).resolve()
        if not (sdk / "share/vita.toolchain.cmake").is_file():
            raise ValueError("VITASDK does not contain share/vita.toolchain.cmake.")
        env = os.environ.copy()
        env["PATH"] = str(sdk / "bin") + os.pathsep + env.get("PATH", "")
        build = args.build_dir.resolve()
        subprocess.run([
            "cmake", "-S", str(ROOT / "runtime"), "-B", str(build), "-G", "Ninja",
            f"-DCMAKE_TOOLCHAIN_FILE={sdk}/share/vita.toolchain.cmake", "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
            f"-DVITANUM_BUILD_GAME_CORE={'OFF' if args.support_only else 'ON'}",
            f"-DVITANUM_BUILD_RENDERER={'ON' if args.renderer else 'OFF'}",
            f"-DVITANUM_BUILD_LINK_CHECKS={'ON' if args.link_checks else 'OFF'}",
            f"-DVITANUM_BUILD_SDK={'ON' if args.sdk else 'OFF'}",
            f"-DVITANUM_BUILD_GAME_SUPPORT={'ON' if args.game_support else 'OFF'}",
            f"-DVITANUM_BUILD_BOOT={'ON' if args.boot else 'OFF'}",
        ], env=env, check=True)
        command = ["cmake", "--build", str(build), "--parallel", str(args.jobs)]
        if args.target:
            command += ["--target", args.target]
        if args.keep_going:
            command += ["--", "-k", "0"]
        subprocess.run(command, env=env, check=True)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Vita build failed. {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
