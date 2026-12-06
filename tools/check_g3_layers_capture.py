#!/usr/bin/env python3
"""Compare native opaque geometry layers with software replay of their inputs.

The synthetic native W canary passes. This scene verifier still explicitly
requires Z-only captures; it does not turn that limitation into a full-renderer pass.
"""
import argparse
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import struct

from replay_g3_capture import main as replay


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('data',type=Path);ap.add_argument('--out',type=Path,required=True)
    ap.add_argument('--prefix',action='append',required=True)
    ap.add_argument('--native-front-depth',action='store_true',help='Cross-GPU diagnostic only: substitute native stored depth into software rasterization')
    args=ap.parse_args();cases=[]
    for prefix in args.prefix:
        def path(name):return args.data/(prefix+name)
        state=json.loads(path('g3-layers.json').read_text())
        if state['glError'] or (state['width'],state['height'],state['depthScale'])!=(256,384,16777216):raise ValueError('Native layer contract/GL error')
        draws=[json.loads(line) for line in path('g3-trace.jsonl').read_text().splitlines()]
        if not draws or any(d['useWBuffer'] for d in draws):raise ValueError('This captured-scene check requires Z-only inputs; W scenes remain unverified')
        if state['draws']!=len(draws) or state['vertices']!=sum(d['count'] for d in draws):raise ValueError('Unexpected retained generation; capture its prior geometry too')
        clear=json.loads(path('g3-state.json').read_text())
        if clear['clearColor']&0x1fffff or clear['clearDepth']!=0x7fff:raise ValueError('Replay must first support this nontransparent/nonmax rear plane')
        dest=args.out/prefix.rstrip('-');dest.mkdir(parents=True,exist_ok=False)
        depth=path('g3-front-depth24.rgba').read_bytes()
        if len(depth)!=256*384*4 or any(v!=255 for v in depth[3::4]):raise ValueError('Incomplete native front depth')
        values=[((depth[i]<<16)|(depth[i+1]<<8)|depth[i+2])/16777216 for i in range(0,len(depth),4)]
        front_depth=dest/'native-front-depth.f32';front_depth.write_bytes(struct.pack('<'+'f'*len(values),*values))
        record={'capture':prefix,'layers':[]}
        for name in ('front','lower'):
            arguments=[str(args.data),'--prefix',prefix,'--adapted','--fixed-z','--opaque-layer',name,'--out',str(dest/name)]
            if name=='lower':arguments+=['--front-depth',str(front_depth if args.native_front_depth else dest/'front/opaque-depth.f32')]
            with redirect_stdout(io.StringIO()):replay(arguments)
            actual=path(f'g3-{name}.rgba').read_bytes();expected=(dest/name/'reference.rgba').read_bytes()
            if len(actual)!=len(expected):raise ValueError('Incomplete native layer color')
            bad=[at//4 for at in range(0,len(actual),4) if max(abs(actual[at+c]-expected[at+c]) for c in range(4))>2]
            record['layers'].append({'name':name,'pixels':len(actual)//4,'mismatches':len(bad),'samples':[
                {'xy':[at%256,at//256],'native':list(actual[at*4:at*4+4]),'reference':list(expected[at*4:at*4+4])} for at in bad[:12]]})
        cases.append(record)
    result={'scope':'Z-only native opaque geometry layers versus replay of captured inputs, not DS hardware parity, W, translucency or final AA',
        'depth_storage':'float32','cross_gpu_front_depth':args.native_front_depth,
        'frames':len(cases),'pixels':sum(layer['pixels'] for case in cases for layer in case['layers']),
        'mismatches':sum(layer['mismatches'] for case in cases for layer in case['layers']),'cases':cases}
    (args.out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='cases'}))
    if result['mismatches']:raise ValueError('Native opaque layer differs; preserve and inspect results')


if __name__=='__main__':main()
