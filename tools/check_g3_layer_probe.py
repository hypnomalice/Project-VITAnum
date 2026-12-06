#!/usr/bin/env python3
"""Check the native asset-free two-layer probe, including spatial depth.

This validates the auxiliary native geometry/color/depth path, not final DS AA.
"""
import argparse
from collections import Counter
from fractions import Fraction
import json
from pathlib import Path


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--out',type=Path)
    ap.add_argument('--varying',action='store_true',help='Also require the nonconstant-W crossing probe')
    args=ap.parse_args();checked=0;failures=Counter();samples=[]
    cases=[('constant','layer-probe-'),('cleared','layer-probe-cleared-')]
    if args.varying:cases.append(('varying','layer-probe-varying-'))
    for case,prefix in cases:
        state=json.loads((args.data/(prefix+'g3-layers.json')).read_text())
        if state['glError'] or (state['width'],state['height'],state['depthScale'])!=(256,384,16777216):raise ValueError('Native layer contract/GL error')
        raw=[(args.data/(prefix+name)).read_bytes() for name in ('g3-front.rgba','g3-lower.rgba','g3-front-depth24.rgba','g3-lower-depth24.rgba')]
        if any(len(r)!=256*384*4 for r in raw):raise ValueError('Incomplete native layer probe')
        colors=[bytearray(256*384*4),bytearray(256*384*4)]
        depths=[[0xffffff]*(256*384) for _ in range(2)]
        if case=='varying':
            if state['draws']!=4 or state['pinnedTextures']!=0:raise ValueError('Unexpected varying-W geometry')
            for half in range(2):
                for py in range(8):
                    for px in range(8):
                        x,y=Fraction(2*px+1,16),Fraction(2*py+1,16)
                        inverse=((1-x)/512+(x-y)/1024+y/3584 if x>=y else
                                 x/3584+(y-x)/1024+(1-y)/512)
                        wz=int(4096/inverse);blue=0x800000
                        front,lower=((255,0,0,255),(0,0,255,255)) if wz<blue else ((0,0,255,255),(255,0,0,255))
                        fz,lz=min(wz,blue),max(wz,blue)
                        if wz==blue:lower,lz=(0,0,0,0),0xffffff
                        at=((191 if half else 383)-20-py)*256+16+px
                        for target,color,zmap,z in zip(colors,(front,lower),depths,(fz,lz)):
                            target[at*4:at*4+4]=bytes(color);zmap[at]=z
        elif case=='cleared':
            for y in range(20,28):
                for x in range(16,24):
                    at=(383-y)*256+x;colors[0][at*4:at*4+4]=bytes((0,255,0,255));depths[0][at]=0x800000
            if state['draws']!=1 or state['pinnedTextures']!=0:raise ValueError('Prior generation geometry/texture ownership survived clear')
        else:
            for half in range(2):
                for row in range(8):
                    for column in range(16):
                        kind=column%8;x=column*16;y=row*20
                        for py in range(8):
                            for px in range(8):
                                front=(255,255 if kind==2 else 0,0,255);lower=(0,255,0,255)
                                fz,lz=0x400000,0x800000
                                if kind==3 and px%4!=3:front,lower=(0,255,0,255),(0,0,255,255);fz,lz=0x800000,0xc00000
                                if kind==5:front,lower=(0,255,0,255),(0,0,255,255);fz,lz=0x800000,0xc00000
                                if kind==7:front,lower=(0,0,255,255),(0,0,0,0);fz,lz=0xc00000,0xffffff
                                at=((191 if half else 383)-y-py)*256+x+px
                                for target,color,zmap,z in zip(colors,(front,lower),depths,(fz,lz)):
                                    target[at*4:at*4+4]=bytes(color);zmap[at]=z
        for layer in range(2):
            for at in range(256*384):
                color=raw[layer][at*4:at*4+4];want=colors[layer][at*4:at*4+4]
                buffer_kind='W' if case=='varying' or at%256>=128 else 'Z'
                if any(abs(a-b)>1 for a,b in zip(color,want)):
                    failures[f'{prefix}{layer}-{buffer_kind}-color']+=1
                    if len(samples)<16:samples.append({'prefix':prefix,'layer':layer,'xy':[at%256,at//256],'color':list(color),'expected':list(want)})
                depth=raw[layer+2][at*4:at*4+4];actual=(depth[0]<<16)|(depth[1]<<8)|depth[2]
                if depth[3]!=255 or abs(actual-depths[layer][at])>1:
                    failures[f'{prefix}{layer}-{buffer_kind}-depth']+=1
                    if len(samples)<16:samples.append({'prefix':prefix,'layer':layer,'xy':[at%256,at//256],'depth':actual,'expected':depths[layer][at]})
                checked+=1
    report={'scope':'Native auxiliary opaque geometry layers; not DS depth fidelity, translucent layers or final AA resolve',
        'pixels':checked,'mismatches':dict(failures),'samples':samples,'cleared_generation_checked':True,'varying_w_checked':args.varying}
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
    if failures:raise ValueError('Native layer probe failed; preserve and inspect the mismatch report')


if __name__=='__main__':main()
