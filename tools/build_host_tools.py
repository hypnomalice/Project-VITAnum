#!/usr/bin/env python3
"""Build the original ROM importer with headless SDL, without opening a window."""

import argparse
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]


def run(arguments: list[str]) -> None:
    subprocess.run(arguments, cwd=ROOT, check=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX"), help="Native C++ compiler, if not the system default")
    parser.add_argument("--native-prefix", type=Path, help="Optional private prefix containing native PNG development files")
    parser.add_argument("--jobs", type=int, default=2, choices=range(1, 9), metavar="1..8")
    args = parser.parse_args()
    try:
        if not (ROOT / "toolchain/SDL2/CMakeLists.txt").is_file():
            raise ValueError("Initialize the pinned sources with git submodule update --init.")
        build = ROOT / "toolchain/build-sdl2-host"
        run([
            "cmake", "-S", str(ROOT / "toolchain/SDL2"), "-B", str(build), "-G", "Ninja",
            f"-DCMAKE_INSTALL_PREFIX={ROOT}/toolchain/host-target", "-DCMAKE_BUILD_TYPE=Release",
            "-DSDL_SHARED=OFF", "-DSDL_STATIC=ON", "-DSDL_TEST=OFF", "-DSDL_TESTS=OFF",
            "-DSDL_AUDIO=OFF", "-DSDL_VIDEO=OFF", "-DSDL_RENDER=OFF", "-DSDL_JOYSTICK=OFF",
            "-DSDL_HAPTIC=OFF", "-DSDL_SENSOR=OFF", "-DSDL_POWER=OFF",
        ])
        run(["cmake", "--build", str(build), "--parallel", str(args.jobs)])
        run(["cmake", "--install", str(build)])
        configure = [
            "cmake", "-S", str(ROOT / "runtime/host"), "-B", str(ROOT / "build-host"),
            "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        ]
        if args.cxx:
            configure.append(f"-DCMAKE_CXX_COMPILER={Path(args.cxx).resolve()}")
        if args.native_prefix:
            configure.append(f"-DCMAKE_PREFIX_PATH={args.native_prefix.resolve()}")
        run(configure)
        run(["cmake", "--build", str(ROOT / "build-host"), "--parallel", str(args.jobs)])
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Host tool build failed. {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
