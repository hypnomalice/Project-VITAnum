"""Compile/use the exact-area reference shared by offline presentation checks."""
import ctypes as c
import os
from pathlib import Path
import shutil
import subprocess

ROOT=Path(__file__).resolve().parents[1]


def compile_reference(directory):
    source=Path(directory)/'model.cpp';library=Path(directory)/'model.so'
    source.write_text(r'''
#include "presentation_sampling.h"
extern "C" void sample(unsigned sw,unsigned sh,unsigned dw,unsigned dh,const unsigned char *input,unsigned char *output) {
    for(unsigned y=0;y<dh;++y)for(unsigned x=0;x<dw;++x) {
        VitanumPresentationAxis ax,ay;
        Vitanum_PresentationAxis(sw,dw,x,&ax);Vitanum_PresentationAxis(sh,dh,y,&ay);
        for(unsigned channel=0;channel<4;++channel)output[(y*dw+x)*4+channel]=Vitanum_PresentationChannel(ax,ay,
            input[(ay.first*sw+ax.first)*4+channel],input[(ay.first*sw+ax.second)*4+channel],
            input[(ay.second*sw+ax.first)*4+channel],input[(ay.second*sw+ax.second)*4+channel]);
    }
}
''')
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++ compiler')
    subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(library)],check=True)
    dll=c.CDLL(str(library));dll.sample.argtypes=[c.c_uint]*4+[c.c_void_p]*2
    return dll


def area_upscale(library,source,sw,sh,dw,dh):
    if not (0<sw<=dw<=4096 and 0<sh<=dh<=4096) or len(source)!=sw*sh*4:
        raise ValueError('Expected exact RGBA source and supported upscaling dimensions')
    result=(c.c_ubyte*(dw*dh*4))()
    library.sample(sw,sh,dw,dh,c.c_char_p(source),result)
    return bytes(result)
