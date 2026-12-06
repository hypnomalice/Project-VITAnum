#!/usr/bin/env python3
"""Check QA-only RNG seeding and the actual original new-save exit hook."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def main():
    compiler=os.environ.get('CXX') or next((shutil.which(x) for x in ('c++','g++','clang++','clang++-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CXX to a host C++ compiler')
    spec=importlib.util.spec_from_file_location('sync_patch',ROOT/'engine/tools/scripts/sync_libntr_patch.py')
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    patch=helper.sections((ROOT/'patches/engine-vita-first-run.patch').read_bytes())['src/game_start.c']
    original=subprocess.check_output(['git','-C',str(ROOT/'engine'),'show','HEAD:src/game_start.c']).replace(b'\r\n',b'\n')
    applied=helper.apply_section(original,patch[2])
    assert helper.blob_hash(original).startswith(patch[0]) and helper.blob_hash(applied).startswith(patch[1])
    current=(ROOT/'engine/src/game_start.c').read_text()
    assert applied.decode()==current
    signature='static int GameStartNewSave_Exit(ApplicationManager *appMan, int *state)\n{'
    begin=current.index(signature);end=current.index('\n}',begin)+2;hook=current[begin:end]
    source=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
typedef std::uint32_t u32;
static int qa,fatals,lcCalls,mtCalls,heaps,queues;
static u32 lcSeed,mtSeed;
int Vitanum_QAEnabled(){return qa;}
void Vitanum_Log(const char*){}
void Vitanum_Fatal(const char*){++fatals;}
void LCRNG_SetSeed(u32 seed){lcSeed=seed;++lcCalls;}
void MTRNG_SetSeed(u32 seed){mtSeed=seed;++mtCalls;}
#include "dev_replay.inc"
struct ApplicationManager {};
static int gFieldSystemNewGameTemplate;
#define TRUE 1
#define HEAP_ID_GAME_START 1
#define FS_OVERLAY_ID_NONE -1
static void Heap_Destroy(int){++heaps;}
static void EnqueueApplication(int,const int*){++queues;}
'''+hook+r'''
static void reset(){sReplayConfigured=-1;sReplayTick=-1;sReplayStepCount=0;lcCalls=mtCalls=heaps=queues=fatals=0;}
static void exit_hook(){assert(GameStartNewSave_Exit(nullptr,nullptr)==1);assert(heaps==1 && queues==1);}
int main(){
    qa=1;reset();std::remove("movement-replay.txt");Vitanum_StartDevReplay();exit_hook();assert(!lcCalls && !mtCalls);
    FILE *file=std::fopen("movement-replay.txt","w");assert(file);std::fputs("2 0\n3 20\n1 0\n",file);std::fclose(file);
    reset();qa=0;Vitanum_StartDevReplay();assert(sReplayTick==0);exit_hook();assert(!lcCalls && !mtCalls);
    reset();qa=1;assert(Vitanum_DevReplayEnabled());exit_hook();assert(!lcCalls && !mtCalls);
    reset();qa=1;Vitanum_StartDevReplay();exit_hook();
#ifdef SDK_BUILD_VITA
    assert(lcCalls==1 && mtCalls==1 && lcSeed==0x56495441u && mtSeed==lcSeed);
    file=std::fopen("movement-replay-seed.json","r");assert(file);char receipt[256]={};assert(std::fread(receipt,1,255,file));std::fclose(file);
    assert(std::strstr(receipt,"new-save-exit"));
#else
    assert(!lcCalls && !mtCalls);
#endif
    assert(Vitanum_ReplayButtons(1)==0);assert(Vitanum_ReplayButtons(1)==0);
    for(int i=0;i<3;++i)assert(Vitanum_ReplayButtons(1)==0x20);
    assert(Vitanum_ReplayButtons(1)==0);assert(Vitanum_ReplayButtons(1)==1);
    reset();file=std::fopen("movement-replay.txt","w");std::fputs("1 1000\n",file);std::fclose(file);
    assert(!Vitanum_DevReplayEnabled() && fatals==1);
}
'''
    with tempfile.TemporaryDirectory(prefix='vitanum-replay-seed-') as directory:
        temp=Path(directory);code=temp/'check.cpp';code.write_text(source)
        for vita in (False,True):
            binary=temp/('vita' if vita else 'desktop')
            subprocess.run([compiler,'-std=c++17','-O2','-Wall','-Wextra','-Werror','-Wno-unused-parameter',
                *(['-DSDK_BUILD_VITA'] if vita else []),'-I',str(ROOT/'runtime/platform'),str(code),'-o',str(binary)],check=True)
            subprocess.run([str(binary)],cwd=temp,check=True)
    print('Replay checks passed: pristine engine patch applies exactly; original new-save exit preserves normal/unarmed/desktop RNG, seeds both generators only in armed Vita QA, and retains replay button timing.')


if __name__=='__main__':main()
