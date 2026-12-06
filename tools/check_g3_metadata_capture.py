#!/usr/bin/env python3
"""Validate native metadata transport against original captured polygons.

Rebuilds the actual row helper from source. It checks all metadata placement
descriptors regardless of immediate/deferred draw ordering, plus bit-exact
XYZW/UV/alpha alignment with the submitted color stream. It does not prove
hardware visibility/depth fidelity or the unfinished outline/AA resolve.
"""
import argparse
from collections import Counter
import ctypes as c
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
from g3_polygon_trace import boundary_vertices

ROOT=Path(__file__).resolve().parents[1]


def descriptors(raw):
    return Counter((round((v[0]+1)*128),round((1-v[1])*96),round(v[6]*255),
        round(v[7]*512),round(v[8]*512),round(v[9]*31)) for v in struct.iter_unpack('<10f',raw))


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('data',type=Path);ap.add_argument('--out',type=Path)
    args=ap.parse_args()
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    vertex=re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;',header)
    if not vertex:raise ValueError('Review original vertex ABI')
    source='typedef float GLfloat;\n'+vertex[0]+r'''
#include <cstring>
#include "g3_scanline_vertices.h"
extern "C" int build(const G3SIM_Vertex_t *input,unsigned count,unsigned disp,unsigned attr,
    unsigned format,G3SIM_Vertex_t *dest) {
    std::vector<G3SIM_Vertex_t> color,metadata;
    if(!Vitanum_BuildScanlineVertices(input,count,disp,attr,format,color,&metadata))return -1;
    if(metadata.size()>192*6)return -2;
    std::memcpy(dest,metadata.data(),metadata.size()*sizeof(*dest));return metadata.size();
}
'''
    records=[];polygons=vertices=0
    with tempfile.TemporaryDirectory(prefix='vitanum-metadata-capture-') as directory:
        temp=Path(directory);(temp/'check.cpp').write_text(source);lib=temp/'check.so'
        subprocess.run([compiler,'-std=c++17','-O2','-shared','-fPIC','-Wall','-Wextra','-Werror',
            '-I',str(ROOT/'runtime/platform'),str(temp/'check.cpp'),'-o',str(lib)],check=True)
        dll=c.CDLL(str(lib));build=dll.build
        build.argtypes=[c.c_void_p,c.c_uint,c.c_uint,c.c_uint,c.c_uint,c.c_void_p];build.restype=c.c_int
        dest=c.create_string_buffer(192*6*40)
        for path in sorted(args.data.glob('*g3-polygons.jsonl')):
            polys=[json.loads(s) for s in path.read_text().splitlines()]
            if not polys:continue
            prefix=path.name.removesuffix('g3-polygons.jsonl')
            metadata=(args.data/(prefix+'g3-metadata-vertices.bin')).read_bytes()
            color=(args.data/(prefix+'g3-vertices.bin')).read_bytes()
            if len(metadata)!=len(color) or len(color)%40:raise ValueError(f'Bad parallel length: {prefix}')
            for offset in range(0,len(color),40):
                if color[offset:offset+24]!=metadata[offset:offset+24] or color[offset+36:offset+40]!=metadata[offset+36:offset+40]:
                    raise ValueError(f'Position/UV/alpha stream lost alignment: {prefix} vertex {offset//40}')
            expected=Counter()
            for poly in polys:
                host=poly['host'];count=len(poly['clip'])
                original=boundary_vertices(poly)
                packed=struct.pack('<'+'f'*(count*10),*[value for v in original for value in v])
                result=build(c.c_char_p(packed),count,poly['disp3DCnt'],poly['polygonAttr'],poly['format'],dest)
                if poly['scanlines']:
                    if result!=poly['submittedVertices']:raise ValueError(f'Scanline submission changed: {prefix}')
                    expected.update(descriptors(dest.raw[:result*40]))
                else:
                    if result>=0:raise ValueError(f'Native/helper fallback disagrees: {prefix}')
                    attr=poly['polygonAttr'];code=((attr>>24)&63)+(128 if attr&0x8000 else 0)
                    for v in host:expected[(round((v[0]+1)*128),round((1-v[1])*96),code,-1,512,round(v[9]*31))]+=1
            actual=descriptors(metadata)
            if actual!=expected:
                raise ValueError(f'Metadata placement differs from source polygons: {prefix}; extra={list((actual-expected).items())[:4]}; missing={list((expected-actual).items())[:4]}')
            record={'capture':prefix,'polygons':len(polys),'vertices':len(color)//40}
            records.append(record);polygons+=len(polys);vertices+=len(color)//40
    if not records:raise ValueError('No native metadata captures')
    report={'scope':'Native metadata transport/placement, not hardware rasterizer parity or outline/AA approval',
        'frames':len(records),'polygons':polygons,'vertices':vertices,'stream_misalignment':0,'placement_mismatches':0,'cases':records}
    if args.out:args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(f'Native metadata transport passed: {len(records)} frames, {polygons} polygons, {vertices} parallel vertices; exact position/UV/alpha alignment and source ID/edge placement.')


if __name__=='__main__':main()
