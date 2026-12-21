#!/usr/bin/env python3
"""Check the integer attribute reference with independent rational arithmetic.

These are contract/model checks, not new DS hardware captures. The model is
not connected to the native playtest or used to claim a motion fix.
"""
import ctypes as c
from fractions import Fraction
import os
from pathlib import Path
import random
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
SOURCE=r'''
#include "g3_attribute_interpolation.h"
extern "C" int sample(unsigned axis,unsigned span,unsigned position,unsigned wa,unsigned wb,int a,int b,
    int *value,unsigned *factor,unsigned *total,unsigned *reduced) {
    if(axis>1)return 0;
    VitanumDSAttributeWeight weight{};
    if(!Vitanum_AttributeWeight(axis?VitanumDSAttributeAxis::Y:VitanumDSAttributeAxis::X,
        span,position,wa,wb,&weight))return 0;
    *value=Vitanum_InterpolateAttribute(a,b,weight);*factor=weight.towardEnd;
    *total=weight.total;*reduced=weight.reducedPrecision;return 1;
}
extern "C" int normalize(const unsigned *input,unsigned count,unsigned short *output,int *shift) {
    return Vitanum_NormalizeAttributeW(input,count,output,shift);
}
extern "C" int texel(int value){return Vitanum_AttributeTexel(value);}
'''


def compile_model(directory):
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    temp=Path(directory);source=temp/'model.cpp';source.write_text(SOURCE);library=temp/'model.so'
    subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(library)],check=True)
    dll=c.CDLL(str(library));dll.sample.restype=c.c_int
    dll.sample.argtypes=[c.c_uint]*5+[c.c_int]*2+[c.c_void_p]*4
    dll.normalize.argtypes=[c.c_void_p,c.c_uint,c.c_void_p,c.c_void_p];dll.normalize.restype=c.c_int
    dll.texel.argtypes=[c.c_int];dll.texel.restype=c.c_int
    return dll


def evaluate(dll,axis,span,position,wa,wb,a,b):
    value=c.c_int();factor=c.c_uint();total=c.c_uint();reduced=c.c_uint()
    ok=dll.sample(axis,span,position,wa,wb,a,b,c.byref(value),c.byref(factor),c.byref(total),c.byref(reduced))
    return None if not ok else (value.value,factor.value,total.value,bool(reduced.value))


def oracle(axis,span,position,wa,wb,a,b):
    if not span:return a,0,1,False
    linear=wa==wb and (wa%128 in ((0,1) if axis else (0,)))
    if linear:weight=Fraction(position,span);factor,total=position,span
    else:
        precision=512 if axis else 256
        first=wa//2 if axis else wa;last=wb//2 if axis else wb
        biased=first+(1 if axis and wa%2 and not wb%2 else 0)
        denominator=position*biased+(span-position)*last
        fraction=Fraction(position*first,denominator) if denominator else Fraction(0)
        factor=(fraction*precision).__floor__();total=precision;weight=Fraction(factor,total)
    value=(Fraction(a)*(1-weight)+Fraction(b)*weight).__floor__()
    return value,factor,total,not linear


def main():
    randomizer=random.Random(0x56495441);cases=0
    with tempfile.TemporaryDirectory(prefix='vitanum-attribute-model-') as directory:
        dll=compile_model(directory)
        for _ in range(24000):
            axis=randomizer.randrange(2);span=randomizer.randrange(1,257 if axis else 513)
            position=randomizer.randrange(min(255,span)+1)
            wa=randomizer.randrange(65536);wb=wa if cases%3 else randomizer.randrange(65536)
            a=randomizer.randrange(-32768,32768);b=randomizer.randrange(-32768,32768)
            arguments=(axis,span,position,wa,wb,a,b)
            got=evaluate(dll,*arguments);expected=oracle(*arguments)
            if got!=expected:raise AssertionError((arguments,got,expected))
            cases+=1
        for axis in (0,1):
            for w in (0,1,2,127,128,129,10218,65534,65535):
                for span in (1,2,32,33,34,191,255):
                    for position in range(span+1):
                        for a,b in ((0,512),(512,0),(-512,0),(0,-512),(-32768,32767)):
                            args=(axis,span,position,w,w,a,b)
                            assert evaluate(dll,*args)==oracle(*args);cases+=1
        for value in range(-65536,65537):
            expected=((value+32768)%65536-32768)//16
            assert dll.texel(value)==expected
        for _ in range(2000):
            values=[randomizer.randrange(1,0x80000000) for _ in range(randomizer.randrange(1,17))]
            packed=(c.c_uint*len(values))(*values);out=(c.c_ushort*len(values))();shift=c.c_int()
            assert dll.normalize(packed,len(values),out,c.byref(shift))
            bits=((max(values).bit_length()+3)//4)*4;expectedShift=bits-16
            expected=[v>>expectedShift if expectedShift>=0 else v<<-expectedShift for v in values]
            assert shift.value==expectedShift and list(out)==expected
        for args in ((2,1,0,1,1,0,1),(0,513,0,1,1,0,1),(1,257,0,1,1,0,1),
                     (0,34,35,1,1,0,1),(0,512,256,1,1,0,1),(0,34,1,65536,1,0,1)):
            assert evaluate(dll,*args) is None
        assert evaluate(dll,0,0,0,1,1,-4,3)==(-4,0,1,False)
        # A real distinction from ideal floating interpolation: mirrored UVs
        # can select a different texel. Ascending full-power-of-two ranges can
        # instead cancel the nested floors, so numeric factor changes alone
        # are insufficient evidence of a visible fix.
        mirrored=evaluate(dll,0,34,16,10218,10218,512,0)
        assert mirrored[0]//16==17
        assert (Fraction(512)*(1-Fraction(16,34))).__floor__()//16==16
        for span in (33,34):
            for position in range(span):
                sample=evaluate(dll,0,span,position,10218,10218,0,512)
                assert sample[0]//16==(Fraction(512)*Fraction(position,span)).__floor__()//16
    print(f'Attribute reference passed {cases} rational cases, 131073 signed-address cases and 2000 W-normalization cases. Hardware attribute parity and native integration remain open.')


if __name__=='__main__':main()
