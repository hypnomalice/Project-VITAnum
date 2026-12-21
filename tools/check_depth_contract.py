#!/usr/bin/env python3
"""Validate measured VitaGL depth preservation, not a simulated game result."""
import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="depth-contract.json produced by the opt-in native probe")
    args = parser.parse_args()
    report = json.loads(args.report.read_text(encoding="utf-8"))
    cases = report.get("cases", [])
    expected = {(False, False): 1, (True, False): 0, (True, True): 1}
    seen = set()
    for case in cases:
        key = (case["storeLoad"], case["clearAgain"])
        if key not in expected or key in seen:
            raise ValueError("Unexpected or duplicate depth-test case")
        seen.add(key)
        pixel = case["rgba"]
        channel = expected[key]
        if case["glError"] != 0 or len(pixel) != 4:
            raise ValueError(f"Native GL error or incomplete readback: {case}")
        if pixel[channel] < 180 or pixel[1 - channel] > 20 or pixel[2] > 20 or pixel[3] < 240:
            raise ValueError(f"Depth/clear contract failed for {key}: {pixel}")
    if seen != set(expected):
        raise ValueError("Missing native measurements; the depth test is incomplete")
    print("Native depth contract passed: discarded-depth canary, preserved occlusion, and explicit clear.")


if __name__ == "__main__":
    main()
