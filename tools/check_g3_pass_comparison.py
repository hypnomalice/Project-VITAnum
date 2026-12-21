#!/usr/bin/env python3
"""Compare an auxiliary G3 pass against its disabled native control run.

Exact equality proves only this bounded deterministic route is unchanged.
It does not establish retail fidelity, other scenes or untested performance.
"""
import argparse
import json
from pathlib import Path


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('reference',type=Path);ap.add_argument('candidate',type=Path)
    ap.add_argument('--display-only',action='store_true');ap.add_argument('--out',type=Path)
    args=ap.parse_args();records=[];polygons=vertices=0
    def read(folder,prefix,name):return (folder/(prefix+name)).read_bytes()
    if args.display_only:
        prefixes=[p.name.removesuffix('g3-display.rgba') for p in sorted(args.reference.glob('*g3-display.rgba'))]
        other={p.name.removesuffix('g3-display.rgba') for p in args.candidate.glob('*g3-display.rgba')}
        if set(prefixes)!=other:raise ValueError('Display capture sequence differs')
        if json.loads((args.reference/'end-state.json').read_text())!=json.loads((args.candidate/'end-state.json').read_text()):
            raise ValueError('Display-only runs finish in different field states')
    else:
        prefixes=[]
        for path in sorted(args.reference.glob('*g3-polygons.jsonl')):
            if path.read_text().strip():prefixes.append(path.name.removesuffix('g3-polygons.jsonl'))
    if not prefixes:raise ValueError('No matched native frames')
    for prefix in prefixes:
        if not args.display_only:
            a=[json.loads(s) for s in read(args.reference,prefix,'g3-polygons.jsonl').splitlines()]
            b=[json.loads(s) for s in read(args.candidate,prefix,'g3-polygons.jsonl').splitlines()]
            if a!=b:raise ValueError(f'Original polygon inputs differ: {prefix}')
            va=read(args.reference,prefix,'g3-vertices.bin');vb=read(args.candidate,prefix,'g3-vertices.bin')
            if va!=vb:raise ValueError(f'Submitted color vertices differ: {prefix}')
            polygons+=len(a);vertices+=len(va)//40
            da=[json.loads(s) for s in read(args.reference,prefix,'g3-trace.jsonl').splitlines()]
            db=[json.loads(s) for s in read(args.candidate,prefix,'g3-trace.jsonl').splitlines()]
            if len(da)!=len(db):raise ValueError(f'Draw count differs: {prefix}')
            for x,y in zip(da,db):
                if {k:v for k,v in x.items() if k!='texture'}!={k:v for k,v in y.items() if k!='texture'}:
                    raise ValueError(f'Draw state differs: {prefix} draw {x["draw"]}')
                if x['useTexture'] and read(args.reference,prefix,f'g3-texture-{x["texture"]}.rgba')!=read(args.candidate,prefix,f'g3-texture-{y["texture"]}.rgba'):
                    raise ValueError(f'Decoded texture differs: {prefix} draw {x["draw"]}')
            ca=read(args.reference,prefix,'g3-native.rgba');cb=read(args.candidate,prefix,'g3-native.rgba')
            if len(ca)!=256*384*4 or ca!=cb:raise ValueError(f'Native G3 color differs: {prefix}')
            state=json.loads(read(args.candidate,prefix,'g3-metadata.json'))
            if state['glError']:raise ValueError(f'Native metadata GL error: {prefix}')
        a=read(args.reference,prefix,'g3-display.rgba');b=read(args.candidate,prefix,'g3-display.rgba')
        if len(a)!=960*544*4 or a!=b:raise ValueError(f'Composed display differs: {prefix}')
        records.append({'capture':prefix,'color_differences':0})
    report={'scope':'Bounded native auxiliary-pass regression, not retail fidelity or performance approval',
        'display_only':args.display_only,'frames':len(records),'polygons':polygons,'vertices':vertices,
        'color_differences':0,'same_original_inputs':None if args.display_only else True,'cases':records}
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(f'Native auxiliary-pass comparison passed: {len(records)} composed screens, zero differing pixels; '+
        ('display-only capture, field end states match.' if args.display_only else f'{polygons} original polygons, exact input/draw/texture/color agreement.'))


if __name__=='__main__':main()
