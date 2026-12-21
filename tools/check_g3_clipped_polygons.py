#!/usr/bin/env python3
"""Execute the generated clipping/submission path against the original split.

Checks the unchanged normal path byte-for-byte, preserved clipped boundaries,
and the absence of artificial triangle edges in supported DS row polygons.
This is a pipeline check, not independent DS hardware image validation.
"""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from check_g3_scanline_vertices import function

ROOT = Path(__file__).resolve().parents[1]

PREFIX = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>
using fx32=int32_t;using s32=int32_t;using s64=int64_t;
using u32=uint32_t;using u8=uint8_t;using GLfloat=float;
#define TRUE 1
#define FALSE 0
#define SIM_assert assert
#define SIM_assert_always() assert(false)
#define FX_FX32_TO_F32(v) (float(v)/4096.0f)
'''

HARNESS = r'''
#include "g3_projection.h"
#include "g3_scanline_vertices.h"
static bool rows=false;
static unsigned sVitanumDSViewport=0xbfff0000u;
static unsigned sVitanumRawPolygonAttr=(31u<<16)|(8u<<24);
static unsigned s_reg_G3X_DISP3DCNT=0x3039;
static unsigned s_SIM_useWBuffer=0;
static struct { unsigned textureFormat=3; } s_texImageParam;
static bool Vitanum_DSScanlinesEnabled(){return rows;}
static bool Vitanum_UseDSPixelProjection(){return rows;}
static bool Vitanum_G3MetadataEnabled(){return true;}
struct Trace {
    std::vector<G3SIM_FxVtx_t> clip;
    std::vector<G3SIM_Vertex_t> host;
    unsigned submitted,rasterized;
};
static std::vector<Trace> traces;
static std::vector<G3SIM_Vertex_t> output,metadata;
static G3SIM_Vertex_t pending;
static void G3SIM_AddVtx(G3SIM_Vertex_t *v){output.push_back(*v);metadata.push_back(pending);}
static void Vitanum_G3SetVertexMetadata(const G3SIM_Vertex_t *v){pending=*v;}
static void Vitanum_G3TracePolygon(const G3SIM_FxVtx_t *clip,unsigned count,
    const G3SIM_Vertex_t *host,unsigned hostCount,unsigned,unsigned,unsigned submitted,unsigned rasterized) {
    traces.push_back({{clip,clip+count},{host,host+hostCount},submitted,rasterized});
}
static void clear(){traces.clear();output.clear();metadata.clear();}
static std::vector<G3SIM_FxVtx_t> flatten(const std::vector<Trace> &source) {
    std::vector<G3SIM_FxVtx_t> result;
    for(const auto &trace:source)for(unsigned i=1;i+1<trace.clip.size();++i)
        for(auto index:{0u,i,i+1})result.push_back(trace.clip[index]);
    return result;
}
static G3SIM_FxVtx_t vertex(int x,int y,int w=12288) {
    // Exact screen-to-clip coordinates with independently varying attributes.
    G3SIM_FxVtx_t v{};v.x=(x-128)*(w/128);v.y=(96-y)*(w/96);v.w=w;
    v.s=x/256.0f;v.t=y/192.0f;v.r=.75;v.g=.5;v.b=.25;v.a=1;return v;
}
static unsigned edgePixels(const std::vector<G3SIM_Vertex_t> &vertices,
    const std::vector<G3SIM_Vertex_t> &info) {
    assert(vertices.size()==info.size() && vertices.size()%6==0);
    unsigned result=0;
    for(unsigned i=0;i<vertices.size();i+=6) {
        int first=int(std::lround((vertices[i].x+1)*128));
        int last=int(std::lround((vertices[i+1].x+1)*128))-1;
        auto code=unsigned(std::lround(info[i].r*255));
        int left=int(std::lround(info[i].g*512)),right=int(std::lround(info[i].b*512));
        for(int x=first;x<=last;++x)result+=(code&64) || x<left || x>=right;
    }
    return result;
}
'''

SUFFIX = r'''
int main() {
    std::mt19937 random(0x434c4950);unsigned normalCases=0,clippedCases=0,largePolygons=0;
    for(unsigned mode=0;mode<2;++mode)for(unsigned count:{3u,4u})for(unsigned test=0;test<1500;++test) {
        s_SIM_useWBuffer=mode;rows=false;
        // Ordered convex input, including near/far and screen clipping.
        int x=int(random()%500)-120,y=int(random()%350)-80;
        int width=1+random()%320,height=1+random()%240;
        G3SIM_FxVtx_t quad[]={vertex(x,y),vertex(x+width,y),vertex(x+width,y+height),vertex(x,y+height)};
        for(unsigned i=0;i<count;++i){quad[i].w+=int(random()%800);quad[i].z=int(random()%32000)-16000;}
        auto before=std::vector<G3SIM_FxVtx_t>(quad,quad+count);
        clear();original::G3SIM_SubmitPolygon(quad,count);auto expected=output;
        clear();candidate::G3SIM_SubmitPolygon(quad,count);
        assert(output.size()==expected.size());
        assert(output.empty() || !std::memcmp(output.data(),expected.data(),output.size()*sizeof(output[0])));
        assert(!std::memcmp(before.data(),quad,count*sizeof(quad[0])));++normalCases;
    }
    s_SIM_useWBuffer=0;
    for(unsigned reverse=0;reverse<2;++reverse)for(int shift=-48;shift<=48;shift+=3) {
        G3SIM_FxVtx_t quad[]={vertex(-64+shift,96),vertex(128+shift,-96),
            vertex(320+shift,96),vertex(128+shift,240)};
        if(reverse)std::reverse(quad,quad+4);
        rows=false;clear();original::G3SIM_SubmitPolygon(quad,4);auto oldOutput=output;
        // Original submission has no trace hook. Obtain its actual clipped fan
        // through the disabled generated branch, already checked byte-for-byte.
        clear();candidate::G3SIM_SubmitPolygon(quad,4);auto fan=traces;auto expected=flatten(fan);
        assert(output.size()==oldOutput.size());
        rows=true;clear();candidate::G3SIM_SubmitPolygon(quad,4);
        assert(traces.size()==1 && traces[0].clip.size()>4 && traces[0].rasterized==1);
        auto actual=flatten(traces);
        assert(actual.size()==expected.size());
        assert(!std::memcmp(actual.data(),expected.data(),actual.size()*sizeof(actual[0])));
        assert(!output.empty());
        const unsigned wholeEdges=edgePixels(output,metadata);unsigned splitEdges=0;
        for(const auto &triangle:fan){clear();candidate::SubmitClippedPolygon(triangle.clip.data(),3);splitEdges+=edgePixels(output,metadata);}
        assert(splitEdges>wholeEdges);++clippedCases;++largePolygons;
    }
    // A clipped result with four vertices must also remain one row polygon.
    G3SIM_FxVtx_t corner[]={vertex(-64,48),vertex(64,48),vertex(64,144),vertex(-64,144)};
    rows=true;clear();candidate::G3SIM_SubmitPolygon(corner,4);
    assert(traces.size()==1 && traces[0].clip.size()==4 && traces[0].rasterized==1);
    std::cout<<normalCases<<" byte-identical normal submissions; "<<clippedCases
        <<" preserved convex clipped boundaries; "<<largePolygons<<" larger-than-quad row polygons; no artificial fan edges.\n";
}
'''


def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    handler=(ROOT/'engine/subprojects/libntr/libraries/sim/src/g3_handler.cpp').read_text()
    draw_header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    handler_header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_handler.h').read_text()
    vertex=re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;',draw_header)
    clip=re.search(r'typedef struct \{\s*union \{.*?\} G3SIM_FxVtx_t;',handler_header,re.S)
    if not vertex or not clip:raise ValueError('Review original vertex definitions')
    # Restrict the second match to the nearest typedef containing the union.
    definitions=vertex[0]+'\n'+clip[0]+'\n'
    signatures=('static void SubmitClippedPolygon(', 'static s64 ClipDistance(', 'void G3SIM_SubmitPolygon(')
    with tempfile.TemporaryDirectory(prefix='vitanum-clipped-polygons-') as directory:
        temp=Path(directory);generated=temp/'handler.cpp'
        subprocess.run([sys.executable,str(ROOT/'tools/generate_g3_handler_build.py'),str(generated)],check=True)
        candidate=generated.read_text()
        source=PREFIX+definitions+HARNESS
        for name,text in (('original',handler),('candidate',candidate)):
            source+='\nnamespace '+name+' {\n'+'\n'.join(function(text,s) for s in signatures)+'\n}\n'
        path=temp/'check.cpp';path.write_text(source+SUFFIX);binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Wno-unused-variable',
            '-I',str(ROOT/'runtime/platform'),str(path),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)


if __name__=='__main__':main()
