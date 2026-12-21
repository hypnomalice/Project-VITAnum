#!/usr/bin/env python3
"""Compare retained clipped polygons against a native fan-split control.

Canonical clip triangles establish unchanged source data despite regrouping.
Native alpha neighborhoods check bounded interior coverage, not retail parity.
"""
import argparse
import hashlib
import json
from pathlib import Path


def polygon_source(polygons):
    result=[]
    keys=('viewport','textureOffset','size','format','useWBuffer','disp3DCnt','polygonAttr')
    for polygon in polygons:
        state={key:polygon[key] for key in keys}
        clip=polygon['clip']
        for index in range(1,len(clip)-1):
            result.append((state,[clip[0],clip[index],clip[index+1]]))
    return result


def draw_states(folder,prefix):
    result=[]
    ignored={'draw','frame','offset','count','texture'}
    for line in (folder/(prefix+'g3-trace.jsonl')).read_text().splitlines():
        draw=json.loads(line);state={k:v for k,v in draw.items() if k not in ignored}
        if draw['useTexture']:
            raw=(folder/(prefix+f'g3-texture-{draw["texture"]}.rgba')).read_bytes()
            if len(raw)!=draw['size'][0]*draw['size'][1]*4:raise ValueError('Incomplete decoded texture')
            state['textureSha256']=hashlib.sha256(raw).hexdigest()
        # A changed vertex count may change an arena split, not draw semantics.
        if not result or state!=result[-1]:result.append(state)
    return result


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('reference',type=Path);ap.add_argument('candidate',type=Path)
    ap.add_argument('--out',type=Path,required=True);args=ap.parse_args()
    prefixes=[p.name.removesuffix('g3-polygons.jsonl') for p in sorted(args.reference.glob('*g3-polygons.jsonl'))]
    other={p.name.removesuffix('g3-polygons.jsonl') for p in args.candidate.glob('*g3-polygons.jsonl')}
    if not prefixes or set(prefixes)!=other:raise ValueError('Native geometry capture sequence differs')
    if json.loads((args.reference/'end-state.json').read_text())!=json.loads((args.candidate/'end-state.json').read_text()):
        raise ValueError('Final original field states differ')
    cases=[]
    def read(folder,prefix,name):return (folder/(prefix+name)).read_bytes()
    for prefix in prefixes:
        a=[json.loads(s) for s in read(args.reference,prefix,'g3-polygons.jsonl').splitlines()]
        b=[json.loads(s) for s in read(args.candidate,prefix,'g3-polygons.jsonl').splitlines()]
        ca,cb=polygon_source(a),polygon_source(b)
        if ca!=cb:raise ValueError(f'Original canonical clip geometry/attributes differ: {prefix}')
        if draw_states(args.reference,prefix)!=draw_states(args.candidate,prefix):
            raise ValueError(f'Original draw state/decoded texture differs: {prefix}')
        old=read(args.reference,prefix,'g3-native.rgba');new=read(args.candidate,prefix,'g3-native.rgba')
        if len(old)!=256*384*4 or len(new)!=len(old):raise ValueError('Incomplete native G3 image')
        holes=[]
        for half in range(2):
            for y in range(half*192+2,(half+1)*192-2):
                for x in range(2,254):
                    at=(y*256+x)*4
                    if new[at+3]:continue
                    if all(old[((y+dy)*256+x+dx)*4+3]==255 for dy in range(-2,3) for dx in range(-2,3)):
                        holes.append([x,y])
        if holes:raise ValueError(f'Missing candidate pixels inside prior opaque 5x5 neighborhoods: {prefix}, {holes[:10]}')
        da=read(args.reference,prefix,'g3-display.rgba');db=read(args.candidate,prefix,'g3-display.rgba')
        if len(da)!=960*544*4 or len(db)!=len(da):raise ValueError('Incomplete composed display')
        outside=0
        for y in range(544):
            regions=((0,960),) if y<2 or y>=542 else ((0,120),(840,960))
            for first,last in regions:
                begin=(y*960+first)*4;end=(y*960+last)*4
                outside+=sum(da[i:i+4]!=db[i:i+4] for i in range(begin,end,4))
        if outside:raise ValueError(f'Composed pixels outside fixed center changed: {prefix}, {outside}')
        record={'capture':prefix,'sourceTriangles':len(ca),'beforePolygons':len(a),'afterPolygons':len(b),
            'retainedBeyondQuad':sum(len(p['clip'])>4 for p in b),
            'beforeFallbacks':sum(not p['scanlines'] for p in a),'afterFallbacks':sum(not p['scanlines'] for p in b),
            'g3ChangedPixels':sum(old[i:i+4]!=new[i:i+4] for i in range(0,len(old),4)),
            'changedPixelsOutsideCenter':outside,
            'missingOpaqueInteriorPixels':0}
        cases.append(record)
    totals={key:sum(r[key] for r in cases) for key in cases[0] if key!='capture'}
    report={'scope':'Native clipped-boundary comparison; unchanged canonical source/draws/textures and bounded coverage, not retail image parity',
        'frames':len(cases),'sameOriginalInputs':True,'sameEndFieldState':True,'totals':totals,'cases':cases}
    args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='cases'}))


if __name__=='__main__':main()
