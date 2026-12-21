#!/usr/bin/env python3
"""Check the affine-varying adaptation mathematically, without GPU execution."""

from pathlib import Path
import math
import random
import shutil
import struct
import subprocess
import tempfile
from generate_vita_shaders import ROOT, SHADERS, adapt


def f32(value):
    return struct.unpack("f", struct.pack("f", value))[0]


def main():
    randomizer = random.Random(0x56495441)
    worst = 0.0
    for _ in range(10000):
        weights = [randomizer.random() for _ in range(3)]
        total = sum(weights)
        weights = [value / total for value in weights]
        clip_w = [f32(10 ** randomizer.uniform(-3, 3)) for _ in range(3)]
        screen = [f32(randomizer.uniform(-1, 1)) for _ in range(3)]
        expected = sum(weight * coordinate for weight, coordinate in zip(weights, screen))
        numerator = sum(weight * (f32(coordinate * w) / w) for weight, coordinate, w in zip(weights, screen, clip_w))
        reciprocal_w = f32(sum(weight / w for weight, w in zip(weights, clip_w)))
        reconstructed = f32(f32(numerator / reciprocal_w) / f32(1.0 / reciprocal_w))
        error = abs(expected - reconstructed)
        if not math.isfinite(reconstructed) or error > 0.00001:
            raise ValueError(f"Affine interpolation changed: {expected} vs {reconstructed}")
        worst = max(worst, error)
    print(f"Affine coordinate reconstruction passed 10,000 weighted triangles with varying clip W; max error {worst:.3g}.")
    source = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders/g3_fragment.glsl"
    generated = adapt(source.read_text(), "g3_fragment")
    assert "coords.z / coords.w" in generated and "fogLutTex" in generated
    assert "fogRange" in generated
    for slot in range(31):
        for fraction in (0, 0.125, 0.5, 0.875):
            depth = slot + fraction
            lo, hi = 0, 31
            for _ in range(5):
                mid = (lo + hi) // 2
                if depth < mid:
                    hi = mid
                else:
                    lo = mid
            assert (lo, hi) == (slot, slot + 1)
    print("All 31 fog intervals retain the adjacent samples, including the last interval.")
    fields = {(shift, 1) for shift in range(16)} | {(0, 5), (8, 5), (0, 6), (8, 6), (6, 2)}
    for value in range(65536):
        for shift, width in fields:
            scale, period = float(2 ** shift), float(2 ** width)
            divided = math.floor(f32(value / scale))
            arithmetic = int(f32(divided - period * math.floor(f32(divided / period))))
            if arithmetic != ((value >> shift) & ((1 << width) - 1)):
                raise ValueError(f"Arithmetic register-field extraction changed {value}/{shift}/{width}")
    print("Arithmetic composition fields match integer extraction across all 65,536 16-bit register values.")
    validator = shutil.which("glslangValidator")
    if validator:
        with tempfile.TemporaryDirectory(prefix="vitanum-shaders-") as temporary:
            for name in SHADERS.values():
                source = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders" / f"{name}.glsl"
                stage = "vert" if name.endswith("vertex") else "frag"
                target = Path(temporary) / f"{name}.{stage}"
                target.write_text(adapt(source.read_text(), name))
                subprocess.run([validator, "-S", stage, str(target)], check=True)
        print("Adapted shader syntax passed glslangValidator.")
    else:
        print("glslangValidator is unavailable; target shader compilation and rendering remain unverified.")


if __name__ == "__main__":
    main()
