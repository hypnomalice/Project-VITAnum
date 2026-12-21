#!/usr/bin/env python3
"""Compile the native asset comparison and reject same-size corruption too."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory(prefix='vitanum-asset-cache-') as tmp:
        tmp=Path(tmp);generated=tmp/'import.cpp'
        subprocess.run([sys.executable,str(ROOT/'tools/generate_asset_cache_build.py'),str(generated)],check=True)
        text=generated.read_text();begin=text.index('static bool Vitanum_ExistingAssetsMatch(')
        end=text.index('\nvoid extract(',begin);helper=text[begin:end]
        source='''#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
using SDL_RWops=FILE;
static FILE *SDL_RWFromFile(const char *p,const char *mode) { return fopen(p,mode); }
static int SDL_RWclose(FILE *f) { return fclose(f); }
static long SDL_RWsize(FILE *f) { long at=ftell(f);fseek(f,0,SEEK_END);long size=ftell(f);fseek(f,at,SEEK_SET);return size; }
static size_t SDL_RWread(FILE *f,void *p,size_t a,size_t b) { return fread(p,a,b,f); }
using File=std::unique_ptr<FILE,int(*)(FILE*)>;
struct Asset { fs::path path;uint32_t start,size; };
static std::atomic<bool> cancel{false};
static void fail(const char *message) { throw std::runtime_error(message); }
static void read(FILE *rom,uint64_t at,void *p,size_t count) {
 if(fseek(rom,at,SEEK_SET)!=0 || fread(p,1,count,rom)!=count)fail("Truncated test input");
}
'''+helper+'''
static void writeFile(const char *path,const unsigned char *data,size_t size) {
 File f(fopen(path,"wb"),fclose);if(!f || fwrite(data,1,size,f.get())!=size)fail("Test setup failed");
}
int main() {
 std::vector<unsigned char> original(70000);
 for(unsigned i=0;i<original.size();++i)original[i]=(i*37+17)&255;
 writeFile("source.bin",original.data(),original.size());
 File rom(fopen("source.bin","rb"),fclose);
 fs::create_directory("assets");
 std::vector<Asset> assets={{"large.bin",13,65000},{"small.bin",65100,73},{"empty.bin",0,0}};
 auto matches=[&]() { return Vitanum_ExistingAssetsMatch(rom.get(),"assets",assets); };
 if(matches())return 1;
 writeFile("assets/large.bin",original.data()+13,65000);
 writeFile("assets/small.bin",original.data()+65100,73);
 writeFile("assets/empty.bin",original.data(),0);
 if(!matches())return 2;
 auto changed=original;changed[65103]^=1;
 writeFile("assets/small.bin",changed.data()+65100,73);
 if(matches())return 3; // Same size, wrong content must invalidate.
 writeFile("assets/small.bin",original.data()+65100,72);
 if(matches())return 4;
 writeFile("assets/small.bin",original.data()+65100,74);
 if(matches())return 5;
 writeFile("assets/small.bin",original.data()+65100,73);
 if(!matches())return 6;
 cancel=true;
 try { matches();return 7; } catch(const std::runtime_error &) {}
 cancel=false;
 fs::remove("assets/empty.bin");
 if(matches())return 8;
 std::puts("Verified asset reuse: matching, multi-chunk, same-size corruption, truncation, extra bytes, empty/missing file and cancellation checks passed.");
}
'''
        cpp=tmp/'check.cpp';cpp.write_text(source);binary=tmp/'check'
        compiler=os.environ.get('CXX') or shutil.which('c++') or shutil.which('clang++-18')
        subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror',str(cpp),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],cwd=tmp,check=True)


if __name__=='__main__':main()
