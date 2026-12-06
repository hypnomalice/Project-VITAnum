#!/usr/bin/env python3
"""Execute actual native layer queue/clear and generated cache eviction logic."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from check_g3_scanline_vertices import function

ROOT=Path(__file__).resolve().parents[1]


def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    layers=(ROOT/'runtime/platform/vita_g3_layers.inc').read_text()
    meta=(ROOT/'runtime/platform/vita_g3_metadata.inc').read_text()
    handler=(ROOT/'engine/subprojects/libntr/include/simulator/g3_handler.h').read_text()
    header=(ROOT/'engine/subprojects/libntr/include/simulator/g3_draw.h').read_text()
    definitions=''
    for text,name in ((header,'G3SIM_Vertex_t'),(handler,'G3SIM_PolygonAttr_t'),(handler,'G3SIM_TexImageParam_t')):
        match=re.search(r'typedef struct\s*\{[^}]+\}\s*'+name+r';',text)
        if not match:raise ValueError('Review vertex/state ABI '+name)
        definitions+=match[0]+'\n'
    with tempfile.TemporaryDirectory(prefix='vitanum-layer-lifetime-') as directory:
        temp=Path(directory);generated=temp/'draw.cpp'
        subprocess.run([sys.executable,str(ROOT/'tools/generate_g3_trace_build.py'),str(generated)],check=True)
        source=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>
using GLuint=unsigned;using GLint=int;using GLfloat=float;
using u32=uint32_t;using u64=uint64_t;using u8=uint8_t;
#define getbit(x,n) (((x)>>(n))&1)
'''+definitions+function(meta,'struct G3MetadataDraw')+';\n'
        source+=layers[layers.index('struct G3LayerDraw'):layers.index('static GLuint sG3LayerProgram')]
        source+=r'''
static bool enabled=true,sG3LayerDirty=false,sG3LayerValid=false;
static unsigned sG3LayerGeneration;
static bool G3LayersEnabled(){return enabled;}
static unsigned s_reg_G3X_DISP3DCNT,s_reg_G3X_FOG_COLOR,s_reg_G3X_FOG_OFFSET,s_reg_G3X_FOG_TABLE_0[8];
static float (*CameraDistance_AdjustFogDepth)(float)=nullptr;
static void Vitanum_Fatal(const char *message){throw std::runtime_error(message);}
struct CachedTexture {GLuint id;size_t bytes;u64 lastFrame;};
struct CachedChecksum {std::vector<u8> content;u32 crc;u64 lastFrame;};
static std::unordered_map<int,CachedTexture> sTextureCache;
static std::unordered_map<const u8 *,CachedChecksum> sChecksumCache;
static size_t sTextureCacheBytes,sChecksumCacheBytes;
static u64 sTextureCacheFrame;
static constexpr size_t TEXTURE_CACHE_BUDGET=150,CHECKSUM_CACHE_BUDGET=400;
static std::vector<GLuint> deleted;
static void glDeleteTextures(int count,const GLuint *ids){assert(count==1);deleted.push_back(*ids);}
'''
        for signature in ('static bool G3LayersPinsTexture(', 'static void ClearG3Layers(', 'static void QueueG3LayerDraw('):
            source+=function(layers,signature)+'\n'
        source+=function(generated.read_text(),'static void TrimTextureCache()')
        source+=r'''
static void cache(GLuint id,size_t bytes,u64 frame){sTextureCache[id]={id,bytes,frame};sTextureCacheBytes+=bytes;}
int main(){
    G3MetadataDraw draw{};draw.count=3;draw.texture=1;draw.attr.fogEnable=true;
    G3SIM_Vertex_t geometry[3]{};geometry[0].x=.25;geometry[0].a=1;
    s_reg_G3X_DISP3DCNT=128;s_reg_G3X_FOG_COLOR=31;s_reg_G3X_FOG_TABLE_0[0]=0x40404040;
    QueueG3LayerDraw(draw,geometry);
    assert(sG3LayerDirty && sG3LayerDraws.size()==1 && sG3LayerVertices.size()==3 && G3LayersPinsTexture(1));
    assert(sG3LayerDraws[0].fog && sG3LayerDraws[0].fogColor[0]==31.0f/32);
    const auto saved=sG3LayerDraws[0];geometry[0].x=.75;s_reg_G3X_FOG_COLOR=0;
    assert(sG3LayerVertices[0].x==.25 && !std::memcmp(&saved,&sG3LayerDraws[0],sizeof(saved)));
    // A second refresh without a game clear appends; it must not lose the first.
    draw.texture=2;QueueG3LayerDraw(draw,geometry);
    assert(sG3LayerDraws.size()==2 && sG3LayerDraws[1].source.first==3 && sG3LayerVertices.size()==6);
    assert(G3LayersPinsTexture(1) && G3LayersPinsTexture(2));
    cache(1,100,0);cache(2,100,1);cache(3,100,2);TrimTextureCache();
    assert(deleted==std::vector<GLuint>{3} && sTextureCacheBytes==200); // All remaining entries are pinned.
    unsigned generation=sG3LayerGeneration;sG3LayerValid=true;ClearG3Layers();
    assert(!sG3LayerValid && !sG3LayerDirty && sG3LayerGeneration==generation+1);
    assert(sG3LayerVertices.empty() && sG3LayerDraws.empty() && sG3LayerTextures.empty());
    TrimTextureCache();assert(deleted==std::vector<GLuint>({3,1}) && sTextureCacheBytes==100);
    // Disabled auxiliary collection must not alter normal lifetime behavior.
    enabled=false;QueueG3LayerDraw(draw,nullptr);assert(sG3LayerDraws.empty());
    sG3LayerTextures.insert(2);cache(4,100,3);TrimTextureCache();
    assert(deleted==std::vector<GLuint>({3,1,2}) && sTextureCacheBytes==100);
    enabled=true;bool failed=false;try{QueueG3LayerDraw(draw,nullptr);}catch(const std::runtime_error&){failed=true;}
    assert(failed);
    std::cout<<"Layer lifetime passed: immutable vertices/fog, retained draw history, pinned eviction, all-pinned budget exit, generation clear and disabled control.\n";
}
'''
        cpp=temp/'check.cpp';cpp.write_text(source);binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror',str(cpp),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)


if __name__=='__main__':main()
