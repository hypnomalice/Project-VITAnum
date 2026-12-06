#!/usr/bin/env python3
"""Check prototype DS polygon spans, optionally against exact private captures.

The capture check compares geometry coverage only. It does not shade textures,
perform depth tests, blend, mark edges, or prove retail visual fidelity.
"""
import argparse
import ctypes as c
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include "g3_projection.h"
#include "g3_scanlines.h"
extern "C" void check_shapes() {
    VitanumDSScanlines raster;VitanumDSSpan span;
    VitanumDSPoint rect[]={{0,0},{10,0},{10,10},{0,10}};
    for(unsigned reverse=0;reverse<2;++reverse) {
        assert(raster.setup(rect,4));assert(raster.begin()==0 && raster.end()==10);
        for(int y=0;y<10;++y)for(bool all:{false,true}) {
            assert(raster.span(y,all,&span));assert(span.first==0 && span.last==9);
            assert(span.interpolationFirst==0 && span.interpolationEnd==10);
            assert(span.leftEdgeEnd==1 && span.rightEdgeFirst==9);
            for(int x=-1;x<=10;++x)
                assert(span.possibleEdge(x)==(x>=0 && x<10 && (y==0 || y==9 || x==0 || x==9)));
        }
        std::reverse(rect,rect+4);
    }
    unsigned char mask[100]={};
    VitanumDSPoint triangles[2][3]={{{0,0},{10,0},{10,10}},{{0,0},{10,10},{0,10}}};
    for(auto &tri:triangles) {
        assert(raster.setup(tri,3));
        for(int y=raster.begin();y<raster.end();++y)if(raster.span(y,false,&span))
            for(int x=span.first;x<=span.last;++x){assert(x<10);++mask[y*10+x];}
    }
    for(auto value:mask)assert(value==1);
    VitanumDSPoint clipped[]={{0,180},{40,205},{80,205}};
    assert(raster.setup(clipped,3));assert(raster.end()==192);
    assert(raster.span(191,false,&span));
    Slope edge;edge.Setup(0,180,40,205);
    assert(span.first==edge.XEnd(191)+1); // Screen clip is not the polygon's flat bottom.
    assert(!span.rowEdge); // Nor is clipping a new horizontal outline.
    assert(!span.possibleEdge(span.first-1) && !span.possibleEdge(span.last+1));
    VitanumDSPoint bad[]={{0,0},{10,10},{0,10},{10,0}};
    assert(!raster.setup(bad,4));assert(!raster.span(0,true,&span));
    VitanumDSPoint dot[]={{1,1},{1,1},{1,1}};
    assert(!raster.setup(dot,3));assert(!raster.setup(nullptr,3));
    rect[0].x=-1;assert(!raster.setup(rect,4));
}
extern "C" int cover(const std::int32_t *clip,unsigned count,unsigned viewport,
    int allEdges,unsigned char *mask) {
    if(count>16)return 0;
    VitanumDSPoint points[16];
    for(unsigned i=0;i<count;++i) {
        float x,y;
        if(!Vitanum_ProjectDSVertex(clip[i*4],clip[i*4+1],clip[i*4+3],viewport,&x,&y))return 0;
        points[i]={int(std::lround((x+1)*128)),int(std::lround((1-y)*96))};
    }
    VitanumDSScanlines raster;if(!raster.setup(points,count))return 0;
    for(int y=raster.begin();y<raster.end();++y) {
        VitanumDSSpan span;if(!raster.span(y,allEdges!=0,&span))continue;
        for(int x=span.first;x<=span.last;++x)mask[y*256+x]=1;
    }
    return 1;
}
'''


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--capture',type=Path)
    ap.add_argument('--baseline',type=Path)
    ap.add_argument('--all-edges',action='store_true',help='Explicit diagnostic coverage mode when older traces lack original flags')
    ap.add_argument('--out',type=Path)
    args=ap.parse_args()
    if bool(args.capture)!=bool(args.baseline):raise ValueError('Supply both capture and baseline directories')
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    report={'scope':'prototype geometry coverage only; textures/depth/AA/edge color unverified','cases':[]}
    with tempfile.TemporaryDirectory(prefix='vitanum-ds-scanlines-') as directory:
        temp=Path(directory);source=temp/'helper.cpp';source.write_text(SOURCE)
        library=temp/'helper.so'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
            '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(library)],check=True)
        dll=c.CDLL(str(library));dll.check_shapes()
        function=dll.cover;function.argtypes=[c.c_void_p,c.c_uint,c.c_uint,c.c_int,c.c_void_p];function.restype=c.c_int
        if args.capture:
            for path in sorted(args.capture.glob('*g3-polygons.jsonl')):
                polys=[json.loads(s) for s in path.read_text().splitlines()]
                if not polys:continue
                prefix=path.name.removesuffix('g3-polygons.jsonl')
                draws=[json.loads(s) for s in (args.capture/(prefix+'g3-trace.jsonl')).read_text().splitlines()]
                states={(d['cullEnabled'],d['cullFace'],d['frontFace']) for d in draws}
                if len(states)!=1:raise ValueError('Mixed culling needs per-polygon draw association')
                enabled,culled,frontFace=states.pop()
                mask=c.create_string_buffer(256*192);accepted=skipped=0
                for poly in polys:
                    clip=poly['clip']
                    points=[(v[0]/v[3],-v[1]/v[3]) for v in clip]
                    area=sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(points,points[1:]+points[:1]))
                    front=area>0 if frontFace==2304 else area<0
                    if enabled and (culled==1032 or (culled==1028 and front) or (culled==1029 and not front)):continue
                    if 'disp3DCnt' in poly:
                        alpha=(poly['polygonAttr']>>16)&31
                        translucent=alpha<31 or poly['format'] in (1,6)
                        allEdges=bool(poly['disp3DCnt']&48 or (translucent and poly['disp3DCnt']&8) or not alpha)
                    elif args.all_edges:allEdges=True
                    else:raise ValueError('Original fill flags missing; opt into diagnostic all-edges explicitly')
                    packed=(c.c_int32*(4*len(clip)))(*[n for v in clip for n in v[:4]])
                    if function(packed,len(clip),poly['viewport'],int(allEdges),mask):accepted+=1
                    else:skipped+=1
                base=(args.baseline/(prefix+'g3-native.rgba')).read_bytes()
                current=(args.capture/(prefix+'g3-native.rgba')).read_bytes()
                if len(base)!=256*384*4 or len(current)!=len(base):raise ValueError('Bad native readback length')
                inside=[(x,y) for y in range(8,184) for x in range(8,248)
                    if all(base[((383-y-dy)*256+x+dx)*4+3]>240 for dy in range(-2,3) for dx in range(-2,3))]
                gaps=[(x,y) for x,y in inside if current[((383-y)*256+x)*4+3]<32]
                remaining=[(x,y) for x,y in gaps if not mask.raw[y*256+x]]
                report['cases'].append({'capture':prefix,'accepted_polygons':accepted,'unsupported_polygons':skipped,
                    'native_grid_gaps':len(gaps),'not_covered_by_prototype':len(remaining),'sample_remaining':remaining[:8]})
    report['native_grid_gaps']=sum(r['native_grid_gaps'] for r in report['cases'])
    report['not_covered_by_prototype']=sum(r['not_covered_by_prototype'] for r in report['cases'])
    if args.out:
        args.out.parent.mkdir(parents=True,exist_ok=True);args.out.write_text(json.dumps(report,indent=2)+'\n')
    print('Synthetic span checks passed. '+json.dumps({k:v for k,v in report.items() if k!='cases'}))


if __name__=='__main__':main()
