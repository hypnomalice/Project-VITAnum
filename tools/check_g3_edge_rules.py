#!/usr/bin/env python3
"""Check the reference edge/AA stages; this is not native renderer approval."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include <cassert>
#include <cstdio>
#include "g3_edge_rules.h"
int main() {
    std::uint16_t palette[8]={0,1,31,31<<5,31<<10,0x7fff,0x421,0x2108};
    VitanumDSColor original={12,34,56,27};
    unsigned cases=0;
    // Every ID group, cardinal direction and front/equal/behind comparison.
    for(unsigned id=0;id<64;++id)for(unsigned side=0;side<4;++side)
    for(int dz=-1;dz<=1;++dz)for(bool same:{false,true})
    for(bool possible:{false,true})for(bool enabled:{false,true})for(bool aa:{false,true}) {
        VitanumDSEdgePixel pixel={100,std::uint8_t(id),possible};
        VitanumDSEdgePixel neighbors[4]={{99,std::uint8_t(id),false},
            {99,std::uint8_t(id),false},{99,std::uint8_t(id),false},{99,std::uint8_t(id),false}};
        neighbors[side]={unsigned(100+dz),std::uint8_t(same?id:(id+1)%64),false};
        auto result=Vitanum_DSEdgeMark(pixel,neighbors,palette,original,29,enabled,aa);
        bool marked=enabled && possible && !same && dz>0;
        assert(result.marked==marked);assert(result.color.a==27);
        assert(result.coverage==(marked && aa?16:29));
        if(marked) {
            unsigned rgb=palette[id/8];
            const unsigned values[]={result.color.r,result.color.g,result.color.b};
            for(unsigned c=0;c<3;++c) {
                unsigned v=(rgb>>(5*c))&31;
                assert(values[c]==(v?2*v+1:0));
            }
        } else assert(result.color.r==12 && result.color.g==34 && result.color.b==56);
        ++cases;
    }
    // Rear plane supplies ID and the expanded 24-bit depth, including borders.
    auto rear=Vitanum_DSRearPlane(40u<<24,0x7fff);
    assert(rear.depth==0xffffff && rear.opaqueId==40 && !rear.possibleEdge);
    assert(Vitanum_DSRearPlane(0,0).depth==511);
    VitanumDSEdgePixel neighbors[4]={rear,rear,rear,rear};
    auto border=Vitanum_DSEdgeMark({100,32,true},neighbors,palette,original,31,true,true);
    assert(border.marked && border.coverage==16);
    // Exercise all alpha/coverage combinations; RGB with transparent lower
    // pixels must stay top RGB while alpha still resolves with coverage.
    for(unsigned a=0;a<32;++a)for(unsigned b=0;b<32;++b)for(unsigned c=0;c<32;++c) {
        VitanumDSColor top={63,0,33,std::uint8_t(a)},lower={0,63,17,std::uint8_t(b)};
        auto result=Vitanum_DSResolveAA(top,lower,c);
        if(c==0)assert(result.r==0 && result.g==63 && result.b==17 && result.a==b);
        else if(c==31)assert(result.r==63 && result.g==0 && result.b==33 && result.a==a);
        else {
            assert(result.a==(a*(c+1)+b*(31-c))/32);
            assert(result.r==(b?63*(c+1)/32:63));
            assert(result.g==(b?63*(31-c)/32:0));
            assert(result.b==(b?(33*(c+1)+17*(31-c))/32:33));
        }
        ++cases;
    }
    auto resolved=Vitanum_DSResolveAA({63,0,0,31},{0,63,0,31},16);
    assert(resolved.r==33 && resolved.g==29 && resolved.a==31);
    std::printf("Reference edge/AA rules passed: %u cases. Native integration and hardware image parity remain open.\n",cases);
}
'''


def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-edge-rules-') as directory:
        temp=Path(directory);source=temp/'check.cpp';source.write_text('#include <initializer_list>\n'+SOURCE)
        executable=temp/('check.exe' if os.name=='nt' else 'check')
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror',
            '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(executable)],check=True)
        subprocess.run([str(executable)],check=True)


if __name__=='__main__':main()
