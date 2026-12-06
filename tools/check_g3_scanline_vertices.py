#!/usr/bin/env python3
"""Check emitted scanline geometry/sampling and actual generated arena flushing.

The sampling oracle is the GPU perspective contract, not DS integer-factor
hardware parity. The separate hardware-span check covers edge interpolation.
"""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def function(source,signature):
    start=source.index(signature);brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[start:end]


SOURCE=r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "g3_scanline_vertices.h"
static G3SIM_Vertex_t vertex(float x,float y,float w,float s,float t,float z=.25f) {
    return {x/128-1,1-y/96,z,w,s,t,s,t,1,1};
}
static double area(const G3SIM_Vertex_t &a,const G3SIM_Vertex_t &b,const G3SIM_Vertex_t &c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
static void check_samples() {
    for(unsigned reverse=0;reverse<2;++reverse)for(int width:{32,33})for(bool tilted:{false,true}) {
        G3SIM_Vertex_t q[]={vertex(10,20,32,0,0),vertex(10+width,20,tilted?64:32,1,0),
            vertex(10+width,52,tilted?64:32,1,1),vertex(10,52,32,0,1)};
        if(reverse)std::reverse(q,q+4);
        std::vector<G3SIM_Vertex_t> rows;
        std::vector<G3SIM_Vertex_t> metadata;
        unsigned attr=(31u<<16)|(40u<<24)|0x8000;
        assert(Vitanum_BuildScanlineVertices(q,4,0x3039,attr,3,rows,&metadata));
        assert(rows.size()==32*6);
        assert(metadata.size()==rows.size());
        for(int y=0;y<32;++y) {
            auto *v=rows.data()+y*6;
            for(int i=0;i<6;++i) {
                const auto &m=metadata[y*6+i];
                assert(std::memcmp(&m,&v[i],6*sizeof(float))==0 && m.a==v[i].a);
                assert(std::abs(m.r*255-(40+128+(y==0 || y==31?64:0)))<.001);
                assert(m.g*512==11 && m.b*512==10+width-1);
            }
            assert(area(v[0],v[1],v[2])*area(q[0],q[1],q[2])>0);
            // Sample the emitted triangles exactly as smooth GPU varyings are
            // evaluated at a fragment center, independently of the row helper.
            for(int x=0;x<width;++x) {
                double px=(10+x+.5)/128-1,py=1-(20+y+.5)/96;
                const G3SIM_Vertex_t *tri=nullptr;double weights[3]={};
                for(int offset:{0,3}) {
                    auto *t=v+offset;double a=area(t[0],t[1],t[2]);
                    double b=((px-t[0].x)*(t[2].y-t[0].y)-(py-t[0].y)*(t[2].x-t[0].x))/a;
                    double c=((t[1].x-t[0].x)*(py-t[0].y)-(t[1].y-t[0].y)*(px-t[0].x))/a;
                    if(std::min({1-b-c,b,c})>=-1e-5){tri=t;weights[0]=1-b-c;weights[1]=b;weights[2]=c;break;}
                }
                assert(tri);double inv=0,s=0,t=0,z=0;
                for(int i=0;i<3;++i){inv+=weights[i]/tri[i].w;s+=weights[i]*tri[i].s/tri[i].w;
                    t+=weights[i]*tri[i].t/tri[i].w;z+=weights[i]*tri[i].z;}
                double u=double(x)/width,expected=tilted?(u/64)/((1-u)/32+u/64):u;
                assert(std::abs(s/inv-expected)<2e-5);
                assert(std::abs(t/inv-double(y)/32)<2e-5);assert(std::abs(z-.25)<1e-6);
            }
        }
        q[0].w=-1;assert(!Vitanum_BuildScanlineVertices(q,4,0x3039,31u<<16,3,rows));assert(rows.empty());
        q[0].w=32;q[0].x+=.1f/128;
        assert(!Vitanum_BuildScanlineVertices(q,4,0x3039,31u<<16,3,rows));
    }
}
static G3SIM_Vertex_t s_G3DrawVerts[G3_DRAW_MAX_VERTS];
static VitanumG3MetadataStream metadataStream;
static void Vitanum_AppendG3Metadata(unsigned index) {metadataStream.append(index);}
static unsigned s_G3DrawCurVertIdx,checked,flushes;
#define SIM_assert assert
static void G3SIM_FlushArray() {
    assert(s_G3DrawCurVertIdx%3==0);
    for(unsigned i=0;i<s_G3DrawCurVertIdx;++i){assert(metadataStream.data()[i].r==checked);assert(s_G3DrawVerts[i].x==checked++);}
    assert(metadataStream.defer(s_G3DrawCurVertIdx,0));
    for(unsigned i=0;i<s_G3DrawCurVertIdx;++i)assert(metadataStream.deferredData(0)[i].r==s_G3DrawVerts[i].x);
    assert(!metadataStream.defer(s_G3DrawCurVertIdx,0));metadataStream.clearDeferred();
    s_G3DrawCurVertIdx=0;++flushes;
}
'''


def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    vertex=re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;',header)
    maximum=re.search(r'#define G3_DRAW_MAX_VERTS \d+',header)
    if not vertex or not maximum:raise ValueError('Review original vertex ABI/capacity')
    with tempfile.TemporaryDirectory(prefix='vitanum-scanline-vertices-') as directory:
        temp=Path(directory);generated=temp/'draw.cpp'
        subprocess.run([sys.executable,str(ROOT/'tools/generate_g3_trace_build.py'),str(generated)],check=True)
        add=function(generated.read_text(),'void G3SIM_AddVtx(G3SIM_Vertex_t * vtx)')
        source=temp/'check.cpp'
        source.write_text('typedef float GLfloat;\n'+maximum[0]+'\n'+vertex[0]+'\n'+SOURCE+add+r'''
int main() {
    check_samples();
    constexpr unsigned count=G3_DRAW_MAX_VERTS*5+3;
    for(unsigned i=0;i<count;++i){G3SIM_Vertex_t v{};v.x=float(i);v.r=float(i);metadataStream.set(v);G3SIM_AddVtx(&v);}
    G3SIM_FlushArray();assert(checked==count);assert(flushes>5);
}
''')
        binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror',
            '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('Scanline vertex checks passed: pixel-center UV/depth, perspective W, both windings, '+
        'invalid inputs, and lossless bounded triangle-batch flushing.')


if __name__=='__main__':main()
