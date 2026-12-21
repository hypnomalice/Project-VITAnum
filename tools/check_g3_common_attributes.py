#!/usr/bin/env python3
"""Check the common-attribute fast path against the prior full expression."""
import os,re,shutil,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "g3_scanline_vertices.h"
static bool baseline(const G3SIM_Vertex_t &a,const G3SIM_Vertex_t &b,double t,G3SIM_Vertex_t *out){
    double inv=(1-t)/a.w+t/b.w;if(!(inv>0) || !std::isfinite(inv))return false;
    *out=a;out->w=float(1/inv);out->z=float((1-t)*a.z+t*b.z);
    const float aa[]={a.s,a.t,a.r,a.g,a.b,a.a},bb[]={b.s,b.t,b.r,b.g,b.b,b.a};
    float v[6];for(unsigned i=0;i<6;++i)v[i]=float(((1-t)*aa[i]/a.w+t*bb[i]/b.w)/inv);
    out->s=v[0];out->t=v[1];out->r=v[2];out->g=v[3];out->b=v[4];out->a=v[5];return true;
}
int main(){
    std::uint32_t rng=0x56495441;auto next=[&](){rng=rng*1664525+1013904223;return rng;};
    const double weights[]={-.5,-.00001,0,.125,.5,.99999,1,1.5,10000};
    for(unsigned n=0;n<200000;++n){
        G3SIM_Vertex_t a{},b{},old{},now{};float *av=&a.s,*bv=&b.s;
        a.w=std::ldexp(float((next()&65535)+1)/256,int(next()%24)-8);b.w=n&1?a.w:std::ldexp(float((next()&65535)+1)/256,int(next()%24)-8);
        a.z=float(int(next()%65536)-32768)/32768;b.z=float(int(next()%65536)-32768)/32768;
        for(unsigned i=0;i<6;++i){av[i]=float(int(next()%65536)-32768)/256;bv[i]=(next()&3)?av[i]:float(int(next()%65536)-32768)/256;}
        if(n%3==0)av[3]=bv[3]=1;if(n%5==0)av[0]=bv[0]=0;
        if(n%7==0){av[1]=-0.0f;bv[1]=0.0f;}if(n%11==0)av[2]=bv[2]=-0.0f;
        if(n%13==0)av[4]=bv[4]=std::ldexp(1.0f,-140);
        double t=weights[n%9];bool was=baseline(a,b,t,&old),is=Vitanum_ScanlineMix(a,b,t,&now);
        assert(was==is);if(was)assert(std::memcmp(&old,&now,sizeof(old))==0);
    }
}
'''
def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','clang++-18','g++') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX')
    header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text();vertex=re.search(r'typedef struct\s*\{[^}]+\}\s*G3SIM_Vertex_t;',header)[0]
    with tempfile.TemporaryDirectory(prefix='vitanum-common-attrs-') as directory:
        temp=Path(directory);source=temp/'check.cpp';source.write_text('using GLfloat=float;\n'+vertex+'\n'+SOURCE);binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True);subprocess.run([str(binary)],check=True)
    print('Common-attribute optimization passed 200,000 byte-exact comparisons, including changing W, extrapolation, signed zero and subnormal controls.')
if __name__=='__main__':main()
