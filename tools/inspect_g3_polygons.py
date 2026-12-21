#!/usr/bin/env python3
"""Inspect private exact-polygon traces without changing game geometry.

The projected vertices precede batching and coverage adaptation. This reports
flat-quad dimensions/phase and validates source attributes and trace counts;
it does not establish retail hardware parity or diagnose motion by itself.
"""
import argparse
import json
import math
from pathlib import Path
from g3_polygon_trace import triangle_order


def inspect(path):
    prefix=path.name.removesuffix('g3-polygons.jsonl')
    draws=[json.loads(line) for line in
        (path.parent/(prefix+'g3-trace.jsonl')).read_text().splitlines()]
    polygons=[json.loads(line) for line in path.read_text().splitlines()]
    # Presentation runs at twice the game update rate; a valid capture window
    # also contains refreshes with no geometry. Do not reuse an older readback.
    if not polygons and not draws:
        return None
    if not polygons or not draws:
        raise ValueError('An exact capture must contain polygons and draws')
    expected=sum(d['count'] for d in draws)
    actual=sum(p.get('submittedVertices',len(p['host'])) for p in polygons)
    if expected!=actual:
        raise ValueError(f'{path}: polygon/draw vertex counts differ: {actual}/{expected}')
    frames={p['frame'] for p in polygons}|{d['frame'] for d in draws}
    if len(frames)!=1:
        raise ValueError('Mixed frames in one capture')
    quads=[]
    for index,p in enumerate(polygons):
        if p['polygon']!=index:
            raise ValueError('Unexpected polygon sequence or vertex count')
        source=p['clip']
        order=triangle_order(len(source))
        if len(p['host'])!=len(order):
            raise ValueError('Unexpected polygon triangulation')
        for v,i in zip(p['host'],order):
            if len(v)!=10 or len(source[i])!=10 or not all(map(math.isfinite,v)):
                raise ValueError('Invalid vertex data')
            if not all(type(n) is int and -(2**31)<=n<2**31 for n in source[i][:4]):
                raise ValueError('Clip positions are not exact fx32 values')
            if v[4:]!=source[i][4:]:
                raise ValueError('Projection changed source texture/color attributes')
            if abs(v[3]-source[i][3]/4096)>max(1e-6,abs(v[3])*1e-7):
                raise ValueError('Unexpected clip W conversion')
        if len(source)!=4 or len({v[3] for v in source})!=1:
            continue
        xs=[(v[0]+1)*128 for v in p['host']]
        ys=[(1-v[1])*96 for v in p['host']]
        width,height=max(xs)-min(xs),max(ys)-min(ys)
        if not (0<width<=40 and 0<height<=40):
            continue
        quads.append({'polygon':index,'texture_offset':p['textureOffset'],
            'size':p['size'],'format':p['format'],
            'bounds':[min(xs),min(ys),max(xs),max(ys)],
            'dimensions':[width,height],
            'phase':[min(xs)%1,min(ys)%1],
            'clip_w':source[0][3]})
    return {'capture':str(path),'frame':frames.pop(),'polygons':len(polygons),
        'draws':len(draws),'vertices':actual,
        'viewports':sorted({p['viewport'] for p in polygons}),'small_flat_quads':quads}


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('captures',type=Path,nargs='+')
    ap.add_argument('--out',type=Path,required=True)
    args=ap.parse_args()
    files=[]
    for path in args.captures:
        files.extend(sorted(path.glob('*g3-polygons.jsonl')) if path.is_dir() else [path])
    if not files:
        raise ValueError('No exact polygon traces found')
    results=[result for path in files if (result:=inspect(path)) is not None]
    if not results:
        raise ValueError('No capture frame contains geometry')
    args.out.parent.mkdir(parents=True,exist_ok=True)
    args.out.write_text(json.dumps(results,indent=2)+'\n')
    print(f'Validated {len(results)} frames, {sum(r["polygons"] for r in results)} polygons; '+
        f'{sum(len(r["small_flat_quads"]) for r in results)} small flat quads. '+
        'These are renderer diagnostics, not a motion-fix result.')


if __name__=='__main__':
    main()
