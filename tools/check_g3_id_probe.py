#!/usr/bin/env python3
"""Check native translucent-ID sequences against an independent pixel model.

The receipt contains actual submitted commands. This tests overlap rejection,
not DS hardware rasterization, sorting, fog, or full-game correctness.
"""
import argparse
import json
from collections import Counter
from pathlib import Path


def texture_alpha(kind, x):
    return (0, 128, 255, 64)[x % 4] if kind == 1 else (0 if x % 2 else 255) if kind == 2 else 0 if kind else 255


def expected(commands):
    pixels = {}
    for command in commands:
        c = command
        for y in range(8):
            for x in range(8):
                key = (c['x'] + x, (191 if c['half'] else 383) - c['y'] - y)
                color, depth, last = pixels.get(key, ([0., 0., 0., 0.], 1., 64))
                ta = texture_alpha(c['texture'], x) / 255
                alpha = c['alpha5'] / 31 * (1 if c['decal'] else ta)
                if alpha <= 0:
                    continue
                z = (c['z'] + 1) / 2
                if z >= depth or (alpha < .99999 and last == c['id']):
                    continue
                rgb = [channel * (1 - ta) + ta for channel in c['rgb']] if c['decal'] else c['rgb']
                color = [rgb[i] * alpha + color[i] * (1 - alpha) for i in range(3)] + [alpha + color[3] * (1 - alpha)]
                # A duplicate primitive sees the ID written by its predecessor.
                pixels[key] = (color, z if alpha >= .99999 or c['depthWrite'] else depth, 64 if alpha >= .99999 else c['id'])
    raw = bytearray(256 * 384 * 4)
    for (x, y), (color, _, _) in pixels.items():
        raw[(y * 256 + x) * 4:(y * 256 + x + 1) * 4] = bytes(min(255, max(0, round(v * 255))) for v in color)
    return raw


def compare(raw, wanted):
    if len(raw) != len(wanted):
        raise ValueError('Incomplete native probe capture')
    failures = Counter()
    examples = []
    for pixel in range(256 * 384):
        at = pixel * 4
        if max(abs(raw[at + i] - wanted[at + i]) for i in range(4)) > 2:
            failures['W' if pixel // 256 < 192 else 'Z'] += 1
            if len(examples) < 20:
                examples.append({'xy': [pixel % 256, pixel // 256], 'actual': list(raw[at:at+4]), 'expected': list(wanted[at:at+4])})
    return {'pixels': 256 * 384, 'mismatches': dict(failures), 'examples': examples}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('data', type=Path)
    ap.add_argument('--out', type=Path)
    args = ap.parse_args()
    state = json.loads((args.data / 'id-probe.json').read_text())
    if state['glError'] or (state['width'], state['height'], state['kinds'], state['rows']) != (256, 384, 16, 8):
        raise ValueError('Native ID probe contract or GL error')
    commands = [json.loads(line) for line in (args.data / 'id-probe-commands.jsonl').read_text().splitlines()]
    cases = {(c['half'], c['kind'], c['row']) for c in commands if c['kind'] < 16}
    if len(cases) != 256 or not {0, 63}.issubset({c['id'] for c in commands}):
        raise ValueError('Incomplete directed command coverage')
    reports = []
    for suffix, cleared in (('', False), ('cleared-', True)):
        subset = [c for c in commands if (c['kind'] == 99) == cleared]
        report = compare((args.data / f'id-probe-{suffix}rgba').read_bytes(), expected(subset))
        report['cleared'] = cleared
        reports.append(report)
    result = {'scope': 'Native Z/W last-translucent-ID overlap/clear contract; not retail rendering or full-game approval', 'native': state, 'cases': reports}
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))
    if any(r['mismatches'] for r in reports):
        raise ValueError('Native polygon IDs differ; retain failed evidence, including negative controls')


if __name__ == '__main__':
    main()
