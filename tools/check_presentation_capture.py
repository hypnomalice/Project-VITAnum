#!/usr/bin/env python3
"""Check full-scene scaling pairs without requiring their final colors equal.

The source G3/G2 inputs must match exactly. Differences in final color must
stay inside the fixed center; separate matched-input G2 replays establish the
intended scaling calculation. This is not retail motion or performance proof.
"""
import argparse
import json
from pathlib import Path


def lines(path):return [json.loads(row) for row in path.read_text().splitlines()]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('nearest',type=Path);parser.add_argument('area',type=Path)
    parser.add_argument('--out',type=Path,required=True);args=parser.parse_args()
    def read(folder,prefix,name):return (folder/(prefix+name)).read_bytes()
    def nonempty(folder):return {p.name.removesuffix('g3-polygons.jsonl') for p in folder.glob('*g3-polygons.jsonl') if p.stat().st_size}
    prefixes=sorted(nonempty(args.nearest))
    if not prefixes or set(prefixes)!=nonempty(args.area):raise ValueError('Geometry frame sequences differ or are empty')
    if json.loads((args.nearest/'end-state.json').read_text())!=json.loads((args.area/'end-state.json').read_text()):
        raise ValueError('Field end states differ')
    records=[];polygons=vertices=0
    for prefix in prefixes:
        a=lines(args.nearest/(prefix+'g3-polygons.jsonl'));b=lines(args.area/(prefix+'g3-polygons.jsonl'))
        if a!=b:raise ValueError(f'Original polygon inputs differ: {prefix}')
        va=read(args.nearest,prefix,'g3-vertices.bin');vb=read(args.area,prefix,'g3-vertices.bin')
        if va!=vb:raise ValueError(f'Submitted vertices differ: {prefix}')
        polygons+=len(a);vertices+=len(va)//40
        da=lines(args.nearest/(prefix+'g3-trace.jsonl'));db=lines(args.area/(prefix+'g3-trace.jsonl'))
        if len(da)!=len(db):raise ValueError(f'Draw counts differ: {prefix}')
        for x,y in zip(da,db):
            if {k:v for k,v in x.items() if k!='texture'}!={k:v for k,v in y.items() if k!='texture'}:
                raise ValueError(f'Draw state differs: {prefix} draw {x["draw"]}')
            if x['useTexture'] and read(args.nearest,prefix,f'g3-texture-{x["texture"]}.rgba')!=read(args.area,prefix,f'g3-texture-{y["texture"]}.rgba'):
                raise ValueError(f'Decoded texture differs: {prefix}')
        ca=read(args.nearest,prefix,'g3-native.rgba');cb=read(args.area,prefix,'g3-native.rgba')
        if len(ca)!=256*384*4 or ca!=cb:raise ValueError(f'Native G3 color differs: {prefix}')
        fa=read(args.nearest,prefix,'g3-display.rgba');fb=read(args.area,prefix,'g3-display.rgba')
        if len(fa)!=960*544*4 or len(fb)!=len(fa):raise ValueError('Invalid display size')
        changed=outside=0
        for y in range(544):
            row=y*960*4
            for x in range(960):
                at=row+x*4
                if fa[at:at+4]==fb[at:at+4]:continue
                changed+=1;outside+=not (120<=x<840 and 2<=y<542)
        if outside:raise ValueError(f'Presentation changed pixels outside the fixed center: {prefix}')
        records.append({'capture':prefix,'changed_display_pixels':changed,'outside_center':outside})
    traces=sorted(p.name for p in args.nearest.glob('trace-*-main.json'))
    if not traces or set(traces)!={p.name for p in args.area.glob('trace-*-main.json')}:raise ValueError('G2 trace sequences differ or are empty')
    for name in traces:
        a=json.loads((args.nearest/name).read_text());b=json.loads((args.area/name).read_text())
        if a.get('glError') or b.get('glError'):raise ValueError(f'Native G2 GL error: {name}')
        if {k:v for k,v in a.items() if k!='run'}!={k:v for k,v in b.items() if k!='run'}:
            raise ValueError(f'Original G2 registers differ: {name}')
        prefix=name.removesuffix('main.json')
        for path in args.nearest.glob(prefix+'*.rgba'):
            if path.name.endswith('display.rgba'):continue
            if path.read_bytes()!=(args.area/path.name).read_bytes():raise ValueError(f'Original G2 source differs: {path.name}')
    report={'scope':'Bounded full-scene native scaling comparison; not retail motion or performance approval',
        'frames':len(records),'polygons':polygons,'vertices':vertices,'g2_input_frames':len(traces),
        'same_original_inputs':True,'same_native_g3_color':True,'same_field_end_state':True,
        'changes_outside_center':0,'cases':records}
    args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(f'Presentation pair passed: {len(records)} G3 frames / {polygons} polygons / {len(traces)} G2 input frames; exact source agreement, matching field end state, all color changes inside fixed center.')


if __name__=='__main__':main()
