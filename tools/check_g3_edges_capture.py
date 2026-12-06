#!/usr/bin/env python3
"""Check native edge output against the actual CPU rules and captured depth.

Agreement validates this stage's inputs/rules, not DS hardware depth fidelity
or the unfinished AA, fog and underlying-layer resolve.
"""
import argparse
import ctypes as c
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include "g3_edge_rules.h"
extern "C" void evaluate(const unsigned char *meta,const std::uint32_t *depth,
    const std::uint16_t *palette,unsigned rearId,unsigned rearDepth,unsigned enabled,unsigned aa,unsigned char *output) {
    std::uint16_t colors[8];for(unsigned i=0;i<8;++i)colors[i]=palette[i];
    for(int y=0;y<384;++y)for(int x=0;x<256;++x) {
        unsigned at=y*256+x;
        VitanumDSEdgePixel pixel={depth[at],meta[at*4],meta[at*4+1]!=0 && meta[at*4+3]!=0};
        VitanumDSEdgePixel neighbors[4];
        const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};int lowY=(y/192)*192;
        for(unsigned n=0;n<4;++n) {
            int nx=x+dx[n],ny=y+dy[n];
            if(nx<0 || nx>=256 || ny<lowY || ny>=lowY+192)neighbors[n]={rearDepth,std::uint8_t(rearId),false};
            else {unsigned other=ny*256+nx;neighbors[n]={depth[other],meta[other*4],false};}
        }
        auto result=Vitanum_DSEdgeMark(pixel,neighbors,colors,{0,0,0,31},31,enabled!=0,aa!=0);
        output[at*4]=result.marked?result.color.r:0;
        output[at*4+1]=result.marked?result.color.g:0;
        output[at*4+2]=result.marked?result.color.b:0;
        output[at*4+3]=result.marked?result.coverage:0;
    }
}
'''


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path)
    ap.add_argument('--prefix',default='');ap.add_argument('--metadata',help='Shared metadata filename for synthetic probes')
    ap.add_argument('--probe',action='store_true',help='Also check the known 64-ID spatial depth/metadata pattern')
    ap.add_argument('--out',type=Path);args=ap.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9_-]*',args.prefix):raise ValueError('Invalid capture prefix')
    def read(name):return (args.data/(args.prefix+name)).read_bytes()
    parameters=json.loads(read('g3-edges.json'))
    if (parameters['width'],parameters['height'],parameters['halfHeight'])!=(256,384,192):raise ValueError('Unexpected edge target dimensions')
    if parameters['depthScale']!=16777216 or parameters['glError']:raise ValueError('Native edge depth contract/GL error failed')
    meta=(args.data/args.metadata).read_bytes() if args.metadata else read('g3-metadata.rgba')
    state_path=args.data/(args.prefix+'g3-metadata.json')
    if state_path.is_file() and json.loads(state_path.read_text())['glError']:
        raise ValueError('Native metadata/copy stage reported a GL error')
    depth=read('g3-depth24.rgba');native=read('g3-edges.rgba')
    if any(len(raw)!=256*384*4 for raw in (meta,depth,native)):raise ValueError('Incomplete native edge input/output')
    values=[(depth[i]<<16)|(depth[i+1]<<8)|depth[i+2] for i in range(0,len(depth),4)]
    if any(value!=255 for value in depth[3::4]):raise ValueError('Incomplete native depth packing')
    if args.probe:
        for y in range(384):
            for x in range(256):
                at=y*256+x;id_=((y//24)%8)*8+x//32
                wanted=bytes((id_,255 if id_%5!=2 else 0,0,255))
                if meta[at*4:at*4+4]!=wanted:raise ValueError(f'Native synthetic metadata layout differs at {x},{y}')
                variant=(id_//2+(x%32)//16)%3 if parameters.get('probePattern',1)==2 else id_%3
                expected=(1+variant)*0x400000
                if values[at]!=expected:raise ValueError(f'Native synthetic depth layout differs at {x},{y}: {values[at]:06x} vs {expected:06x}')
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-edge-capture-') as directory:
        temp=Path(directory);(temp/'check.cpp').write_text(SOURCE);library=temp/'check.so'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
            '-I',str(ROOT/'runtime/platform'),str(temp/'check.cpp'),'-o',str(library)],check=True)
        dll=c.CDLL(str(library));evaluate=dll.evaluate
        evaluate.argtypes=[c.c_void_p,c.c_void_p,c.c_void_p,c.c_uint,c.c_uint,c.c_uint,c.c_uint,c.c_void_p]
        output=c.create_string_buffer(len(native));palette=(c.c_uint16*8)(*parameters['palette'])
        evaluate(c.c_char_p(meta),(c.c_uint32*len(values))(*values),palette,parameters['rearId'],parameters['rearDepth'],
            parameters['enabled'],parameters['aa'],output)
        expected=output.raw
    differences=[i//4 for i in range(0,len(native),4) if native[i:i+4]!=expected[i:i+4]]
    report={'scope':'Native edge stage vs CPU rules using the captured native depth grid; not hardware image parity or full AA/fog resolve',
        'prefix':args.prefix,'pixels':256*384,'marked_pixels':sum(value!=0 for value in native[3::4]),
        'mismatches':len(differences),'samples_xy':[[at%256,at//256] for at in differences[:12]],'probe_pattern_checked':args.probe}
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    if differences:raise ValueError(f'Native edge evaluation differs: {report}')
    print(f'Native edge capture passed: {report["marked_pixels"]} marked pixels, {report["pixels"]} exact rule/color/coverage matches'+
        ('; all spatial IDs/depths match the known probe.' if args.probe else '.'))


if __name__=='__main__':main()
