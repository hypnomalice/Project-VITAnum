#!/usr/bin/env python3
"""Check the native DS viewport conversion at corners, steps and divider limits."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    compiler = os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)), None)
    if not compiler: raise ValueError('Set CXX to a host C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-projection-') as directory:
        source = Path(directory)/'check.cpp'
        source.write_text('''#include <cassert>
#include <cmath>
#include "g3_projection.h"
static void check(int x,int y,int w,unsigned viewport,int sx,int sy) {
    float px,py;
    assert(Vitanum_ProjectDSVertex(x,y,w,viewport,&px,&py));
    assert(std::abs((px+1)*128-sx)<.0001f);
    assert(std::abs((1-py)*96-sy)<.0001f);
}
int main() {
    constexpr unsigned full=0xbfff0000u;
    check(0,0,4096,full,128,96);
    check(-4096,4096,4096,full,0,0);
    check(4096,-4096,4096,full,256,192);
    check(-4096,-4096,4096,full,0,192);
    check(4096,4096,4096,full,256,0);
    // The DS floors screen coordinates; a tiny leftward step leaves column
    // 128 immediately, while subpixel rightward steps remain in that column.
    check(-1,0,4096,full,127,96);
    check(31,0,4096,full,128,96);
    check(32,0,4096,full,129,96);
    check(0,1,4096,full,128,95);
    check(0,-42,4096,full,128,96);
    check(0,-43,4096,full,128,97);
    // Large odd W exercises the divider's precision reduction, including Y
    // inversion before truncation; a symmetric float divide gives 128/96.
    check(0,0,65535,full,128,96);
    check(0,0,65536,full,128,96);
    check(0,0,65537,full,128,96);
    check(-1,1,65537,full,128,96);
    check(-2,2,65537,full,127,95);
    constexpr unsigned inset=(69u<<24)|(109u<<16)|(20u<<8)|10u;
    check(0,0,4096,inset,60,147);
    check(-4096,4096,4096,inset,10,122);
    check(4096,-4096,4096,inset,110,172);
    float x,y;
    assert(!Vitanum_ProjectDSVertex(0,0,0,full,&x,&y));
    assert(!Vitanum_ProjectDSVertex(0,0,-1,full,&x,&y));
    assert(!Vitanum_ProjectDSVertex(0,0,0x1000000,full,&x,&y));
    // With W=4096, each 32 fixed-point X steps is exactly one source column.
    for(int i=-4096;i<=4096;++i) {
        assert(Vitanum_ProjectDSVertex(i,0,4096,full,&x,&y));
        assert(std::abs((x+1)*128-((i+4096)/32))<.0001f);
    }
}
''')
        binary = Path(directory)/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-I',
            str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
    print('DS projection passed: corners, inverted Y, sub-viewports, pixel steps, large-W divider and rejected W.')


if __name__ == '__main__': main()
