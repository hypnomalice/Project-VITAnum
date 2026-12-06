#!/usr/bin/env python3
"""Validate the vendored DS edge interpolator against published hardware data.

Extract nds-interp/data/data.7z from StrikerX3/nds-interp revision
e3acde4c35ac53e628a2548238870a287409733e outside Git and pass its directory.
Only the four fingerprinted wireframe-capture files are accepted. No download,
emulator or physical device is used by this check. Filled polygons are separate.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
HASHES={
    'TL.bin':'941243ae9194d2c5a10ad73d9cdffecee05154a1d755877eaa6e4d997c3ed066',
    'TR.bin':'726558453f02ccd9daeed9ad6c6fe11f77c80873e02d8ad090c970bee4ac87e2',
    'BL.bin':'d486d05b605ef095b262f6fd05c78c00e536c3f4993b226fc267cf969653135a',
    'BR.bin':'b7f315b0f73b38c9cf4d05afdc4c179a831d26bbf0b4f89d73a0e9c147e7ac6b',
}

SOURCE=r'''
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "third_party/nds_interp/slope.h"
struct Span { unsigned char exists,start,end; };
static unsigned read(std::ifstream &in,unsigned count=1) {
    unsigned value=0;
    for(unsigned i=0;i<count;++i) {
        int c=in.get();if(c<0)throw std::runtime_error("Truncated hardware capture");
        value|=unsigned(c)<<(i*8);
    }
    return value;
}
static unsigned index(unsigned x,unsigned y,unsigned row) { return (y*257+x)*192+row; }
int main(int argc,char **argv) {
    try {
        if(argc!=5)throw std::runtime_error("Supply the four captures");
        std::uint64_t slopes=0,spans=0,mismatches=0;
        for(unsigned type=0;type<4;++type) {
            std::ifstream in(argv[type+1],std::ios::binary);
            if(!in)throw std::runtime_error("Cannot open hardware capture");
            if(read(in)!=type || read(in,2)!=0 || read(in,2)!=256 || read(in)!=0 || read(in)!=192)
                throw std::runtime_error("Unexpected capture header");
            std::vector<Span> data(257*193*192);
            unsigned previousX=0,previousY=0;
            auto readSpans=[&]() {
                unsigned first=(type&2)?std::min(previousY,191u):0;
                unsigned last=(type&2)?191:std::min(previousY,191u);
                for(unsigned row=first;row<=last;++row) {
                    auto &s=data[index(previousX,previousY,row)];
                    s.exists=read(in);s.start=read(in);s.end=read(in);
                    if(s.exists>1)throw std::runtime_error("Invalid span validity");
                }
            };
            // Capture reads lag rendering by one frame, including an initial
            // duplicate (0,0). Mirror the documented stream, not file size guesses.
            for(unsigned y=0;y<=192;++y)for(unsigned x=0;x<=256;++x) {
                if(read(in)!=(previousX&255) || read(in)!=(previousY&255))
                    throw std::runtime_error("Unexpected delayed capture coordinates");
                readSpans();previousX=x;previousY=y;
            }
            readSpans();
            if(in.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Extra capture bytes");
            for(int y=0;y<=192;++y)for(int x=0;x<=256;++x) {
                int x0=(type&1)?256:0,y0=(type&2)?192:0,x1=x,y1=y;
                if(y1<y0){std::swap(x0,x1);std::swap(y0,y1);}
                if(y0==y1)++y1;
                Slope slope;slope.Setup(x0,y0,x1,y1);++slopes;
                for(int row=y0;row<y1 && row<192;++row) {
                    int start=slope.XStart(row),end=slope.XEnd(row);
                    if(slope.IsNegative())std::swap(start,end);
                    if(start>=256)continue;
                    const auto &s=data[index(x,y,row)];++spans;
                    if(!s.exists || start!=s.start || end!=s.end) {
                        if(++mismatches<=4)std::cerr<<"Mismatch type="<<type<<" endpoint="<<x<<","<<y
                            <<" row="<<row<<" expected "<<int(s.start)<<".."<<int(s.end)
                            <<" got "<<start<<".."<<end<<"\n";
                    }
                }
            }
        }
        std::cout<<"{\"slopes\":"<<slopes<<",\"spans\":"<<spans
            <<",\"mismatches\":"<<mismatches<<"}\n";
        return mismatches?1:0;
    } catch(const std::exception &e) { std::cerr<<e.what()<<"\n";return 2; }
}
'''


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--data',type=Path,required=True)
    ap.add_argument('--out',type=Path)
    args=ap.parse_args()
    for name,digest in HASHES.items():
        with (args.data/name).open('rb') as stream:
            if hashlib.file_digest(stream,'sha256').hexdigest()!=digest:
                raise ValueError('Unexpected hardware capture: '+name)
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in
        ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++17 compiler')
    with tempfile.TemporaryDirectory(prefix='vitanum-ds-slopes-') as directory:
        temp=Path(directory);source=temp/'check.cpp';source.write_text(SOURCE)
        binary=temp/'check'
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror',
            '-I',str(ROOT/'runtime/platform'),str(source),'-o',str(binary)],check=True)
        result=subprocess.run([str(binary),*[str((args.data/name).resolve()) for name in HASHES]],
            check=True,capture_output=True,text=True)
        report=json.loads(result.stdout)
    report.update(source_revision='e3acde4c35ac53e628a2548238870a287409733e',
        data_sha256=HASHES,scope='wireframe edge spans only; filled polygons and textures unverified')
    if args.out:
        args.out.parent.mkdir(parents=True,exist_ok=True)
        args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
