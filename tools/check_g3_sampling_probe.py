#!/usr/bin/env python3
"""Independent rational texel oracle for the asset-free native sampler probe."""
import argparse,json
from collections import Counter
from pathlib import Path

def expected_pixels():
    result=bytearray(256*384*4)
    for half in range(2):
        for index in range(24):
            left,top=index%6*40,index//6*44
            width,height=32+index%3,32+(index//3)%3
            for y in range(height):
                for x in range(width):
                    s=min(31,(32*(width-x) if index&4 else 32*x)//width)
                    t=min(31,(32*(height-y) if index&8 else 32*y)//height)
                    at=(((191 if half else 383)-top-y)*256+left+x)*4
                    result[at:at+4]=bytes((s,t,(s*37+t*19)&255,255))
    return result

def compare(raw):
    expected=expected_pixels()
    if len(raw)!=len(expected):raise ValueError('Incomplete native sampling capture')
    failures=Counter();samples=[];covered=Counter()
    for at in range(256*384):
        half='rows' if at//256>=192 else 'pixel_control'
        offset=at*4;a,b=raw[offset:offset+4],expected[offset:offset+4]
        if b[3]:covered[half]+=1
        if a!=b:
            failures[half]+=1
            if len(samples)<24:samples.append({'xy':[at%256,at//256],'mode':half,'actual':list(a),'expected':list(b)})
    return {'scope':'Procedural native row texture lookup versus rational texels and constant-pixel control, not DS hardware/motion approval',
        'pixels':256*384,'covered':dict(covered),'mismatches':dict(failures),'samples':samples}

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--out',type=Path)
    args=ap.parse_args();state=json.loads((args.data/'sampling-probe.json').read_text())
    if state['glError'] or (state['width'],state['height'],state['cases'])!=(256,384,24):raise ValueError('Sampling probe contract/GL error')
    report=compare((args.data/'sampling-probe-rgba').read_bytes());report['native_state']=state
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
    if report['mismatches']:raise ValueError('Native sampling differs; preserve the failed evidence')
if __name__=='__main__':main()
