#!/usr/bin/env python3
"""Execute actual native resolve guards without a GL context."""
import os,shutil,subprocess,tempfile
from pathlib import Path
from check_g3_scanline_vertices import function
ROOT=Path(__file__).resolve().parents[1]
def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','clang++-18','g++') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX')
    actual=function((ROOT/'runtime/platform/vita_g3_resolve.inc').read_text(),'static void RenderG3Resolve()')
    code=r'''
#include <cassert>
#include <vector>
using GLuint=unsigned;
static bool enabled=true,sG3ResolveValid=true,sG3ResolveFogUnavailable;
static unsigned sG3ResolveGeneration,sG3ResolvePasses,sG3LayerGeneration=1;
struct Draw {bool fog;};static std::vector<Draw> sG3LayerDraws={{false}};
static bool sG3LayerValid=true;static GLuint sG3EdgeTexture=13,sG3LayerTexture[2]={11,12};
static GLuint sG3ResolveFramebuffer,sG3ResolveTexture;
static struct {bool aa;} sG3LastEdgeParameters={true};
static unsigned calls;
struct G3PostState {G3PostState(unsigned units){assert(units==5);}};
static bool G3ResolveEnabled(){return enabled;}
static void InitializeG3Resolve(){}
static void MakeG3PostTarget(GLuint *f,GLuint *t){*f=14;*t=15;}
static void DrawG3Resolve(GLuint target,const GLuint (&sources)[5],bool aa,bool coverage,bool fog){
    assert(target==14 && sources[0]==11 && sources[1]==12 && sources[2]==13 && !sources[3] && !sources[4]);
    assert(aa && !coverage && !fog);++calls;
}
'''+actual+r'''
int main(){
    RenderG3Resolve();assert(sG3ResolveValid && !sG3ResolveFogUnavailable && sG3ResolveGeneration==1 && sG3ResolvePasses==1 && calls==1);
    ++sG3LayerGeneration;sG3LayerDraws[0].fog=true;RenderG3Resolve();
    assert(!sG3ResolveValid && sG3ResolveFogUnavailable && sG3ResolveGeneration==2 && sG3ResolvePasses==1 && calls==1);
    sG3LayerDraws[0].fog=false;sG3LayerValid=false;RenderG3Resolve();assert(!sG3ResolveValid && !sG3ResolveFogUnavailable && calls==1);
    sG3LayerValid=true;sG3EdgeTexture=0;RenderG3Resolve();assert(!sG3ResolveValid && calls==1);
    sG3EdgeTexture=13;enabled=false;RenderG3Resolve();assert(!sG3ResolveValid && calls==1);
    enabled=true;RenderG3Resolve();assert(sG3ResolveValid && calls==2 && sG3ResolvePasses==2);
}
'''
    with tempfile.TemporaryDirectory(prefix='vitanum-resolve-guards-') as directory:
        temp=Path(directory);source=temp/'check.cpp';source.write_text(code);binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2',str(source),'-o',str(binary)],check=True);subprocess.run([str(binary)],check=True)
    print('Actual resolve guards passed: disabled/missing layers/edges do not draw; fogged history declines instead of emitting unfogged edges; valid return advances generation/pass.')
if __name__=='__main__':main()
