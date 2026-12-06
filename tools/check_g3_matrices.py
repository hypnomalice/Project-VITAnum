#!/usr/bin/env python3
"""Check actual generated native matrix commands against integer DS equations."""
import ctypes as c
import os
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def function(source,name):
    start=source.index(name)
    start=source.rfind('\n',0,start)+1
    brace=source.index('{',start);depth=1;end=brace+1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[start:end]+'\n'


def wrap(value):
    value &= 0xffffffff
    return value if value<0x80000000 else value-0x100000000


def multiply(left,right):
    return [wrap(sum(left[row*4+k]*right[k*4+col] for k in range(4))>>12)
            for row in range(4) for col in range(4)]


def main():
    with tempfile.TemporaryDirectory(prefix='vitanum-matrices-') as tmp:
        tmp=Path(tmp);generated=tmp/'generated.cpp'
        subprocess.run([sys.executable,str(ROOT/'tools/generate_g3_handler_build.py'),str(generated)],check=True)
        source=generated.read_text();decls='''
#include <cstdint>
#include <cstring>
using fx32=std::int32_t;
using GXMtxMode=int;
enum { GX_MTXMODE_PROJECTION, GX_MTXMODE_POSITION, GX_MTXMODE_POSITION_VECTOR, GX_MTXMODE_TEXTURE };
constexpr int FX32_ONE=4096;
struct G3SIM_Matrix_t { fx32 nums[4][4]; };
'''
        for rows,cols in ((3,3),(4,3),(4,4)):
            fields=';'.join('fx32 _'+str(i)+str(j) for i in range(rows) for j in range(cols))+';'
            decls+=f'struct MtxFx{rows}{cols} {{ union {{ fx32 m[{rows}][{cols}]; struct {{ {fields} }}; }}; }};\n'
        decls+='''
static G3SIM_Matrix_t currentPositionMatrix,currentProjectionMatrix,currentVectorMatrix,currentTextureMatrix,currentClipMatrix;
static G3SIM_Matrix_t G3SIM_IdentityMatrix={{{4096,0,0,0},{0,4096,0,0},{0,0,4096,0},{0,0,0,4096}}};
static int s_curMtxMode;
static fx32 s_reg_G3X_CLIPMTX_RESULT_0[16];
static bool hardware=true;
static bool Vitanum_UseHardwareMatrices() { return hardware; }
static fx32 FX_Mul(fx32 a,fx32 b) { return fx32((std::int64_t(a)*b+2048)>>12); }
#include "g3_matrix.h"
'''
        for name in ('getCurrentMatrix()', 'calculateClipMatrix()', 'calculateVtxFx(',
                     'G3SIM_MtxMult33(', 'G3SIM_MtxMult43(', 'G3SIM_MtxMult44(',
                     'G3SIM_MtxScale(', 'G3SIM_MtxTranslate('):
            decls+=function(source,name)
        decls+='''
extern "C" void setup(const fx32 *p,const fx32 *proj,const fx32 *v,const fx32 *t,int mode,int enabled) {
 memcpy(&currentPositionMatrix,p,64);memcpy(&currentProjectionMatrix,proj,64);
 memcpy(&currentVectorMatrix,v,64);memcpy(&currentTextureMatrix,t,64);s_curMtxMode=mode;hardware=enabled;
 calculateClipMatrix();
}
extern "C" void command(int op,fx32 *data) {
 switch(op) { case 0:G3SIM_MtxMult33((MtxFx33*)data);break;case 1:G3SIM_MtxMult43((MtxFx43*)data);break;
 case 2:G3SIM_MtxMult44((MtxFx44*)data);break;case 3:G3SIM_MtxScale(data);break;case 4:G3SIM_MtxTranslate(data);break; }
}
extern "C" void get(int matrix,fx32 *out) {
 const void *values[]={&currentProjectionMatrix,&currentPositionMatrix,&currentVectorMatrix,&currentTextureMatrix,&currentClipMatrix};
 memcpy(out,values[matrix],64);
}
extern "C" void vertex(fx32 *v) { calculateVtxFx(v,v+1,v+2,v+3); }
'''
        cpp=tmp/'check.cpp';cpp.write_text(decls);library=tmp/'check.so'
        compiler=os.environ.get('CXX') or shutil.which('c++') or shutil.which('clang++-18')
        subprocess.run([compiler,'-std=c++17','-O2','-shared','-fPIC','-I',str(ROOT/'runtime/platform'),str(cpp),'-o',str(library)],check=True)
        dll=c.CDLL(str(library));ptr=c.POINTER(c.c_int32)
        dll.setup.argtypes=[ptr,ptr,ptr,ptr,c.c_int,c.c_int];dll.command.argtypes=[c.c_int,ptr]
        dll.get.argtypes=[c.c_int,ptr];dll.vertex.argtypes=[ptr]
        def arr(values):return (c.c_int32*len(values))(*values)
        def get(index):
            out=arr([0]*16);dll.get(index,out);return list(out)
        rng=random.Random(0x474d4154);identity=[4096 if i//4==i%4 else 0 for i in range(16)]
        checks=0;baseline_failures=0
        for mode in range(4):
            for op in range(5):
                for case in range(100):
                    # Separate scale/translation state exposes position/vector mixing.
                    matrices=[[rng.randrange(-32768,32769) for _ in range(16)] for _ in range(4)]
                    if case==0:matrices=[identity.copy() for _ in range(4)]
                    rows,cols=((3,3),(4,3),(4,4),(3,1),(3,1))[op]
                    data=[rng.randrange(-8192,8193) for _ in range(rows*cols)]
                    m=identity.copy()
                    if op<3:
                        for r in range(rows):
                            for col in range(cols):m[r*4+col]=data[r*cols+col]
                    elif op==3:
                        for r in range(3):m[r*4+r]=data[r]
                    else:m[12:15]=data
                    # Public mode order is projection/position/vector/texture.
                    expected=[x.copy() for x in matrices]
                    expected[mode]=multiply(m,expected[mode])
                    if mode==2:
                        expected[1]=multiply(m,expected[1])
                        if op==3:expected[2]=matrices[2].copy()
                    dll.setup(arr(matrices[1]),arr(matrices[0]),arr(matrices[2]),arr(matrices[3]),mode,1)
                    dll.command(op,arr(data))
                    for index in range(4):
                        if get(index)!=expected[index]:raise ValueError(f'mode {mode} command {op} matrix {index} differs')
                    clip=multiply(expected[1],expected[0])
                    # Texture commands deliberately leave the clip matrix unchanged.
                    if get(4)!=clip:raise ValueError('Clip matrix differs')
                    point=[rng.randrange(-32768,32768) for _ in range(3)]+[4096]
                    want=[wrap(sum(point[k]*clip[k*4+i] for k in range(4))>>12) for i in range(4)]
                    v=arr(point);dll.vertex(v)
                    if list(v)!=want:raise ValueError('Shared vertex transform differs')
                    # The old implementation must fail these same command cases;
                    # otherwise this test has not demonstrated the correction.
                    dll.setup(arr(matrices[1]),arr(matrices[0]),arr(matrices[2]),arr(matrices[3]),mode,0)
                    dll.command(op,arr(data))
                    baseline_failures+=any(get(i)!=expected[i] for i in range(4))
                    checks+=1
        if baseline_failures==0:raise ValueError('Legacy negative control did not fail')
        print(f'{checks} generated native command/vertex cases passed; legacy commands differ in {baseline_failures} cases.')


if __name__=='__main__':main()
