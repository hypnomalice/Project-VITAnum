#!/usr/bin/env python3
"""Validate the native opt-in depth sampling probe's measured output."""
import argparse
import json
from pathlib import Path


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('report',type=Path)
    args=parser.parse_args()
    cases=json.loads(args.report.read_text())['cases']
    if [c['depth'] for c in cases]!=[.25,.5,.75,1]:
        raise ValueError('Missing or unexpected native depth samples')
    for case in cases:
        rgba=case['rgba'];expected=case['depth']*255
        if case['glError'] or len(rgba)!=4 or rgba[3]!=255 or any(abs(c-expected)>1 for c in rgba[:3]):
            raise ValueError(f'Native depth texture sampling failed: {case}')
    print('Native depth texture probe passed: four sampled depth values, no GL errors. Edge rendering remains unverified.')


if __name__=='__main__':main()
