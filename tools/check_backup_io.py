#!/usr/bin/env python3
"""Exercise the actual native save backend and patched SDK inline wrappers.

Runs in a disposable directory; no ROM, assets or player save is accessed.
Fault injection covers short writes, flush and close failures, including the
result observed from inside the original completion callback.
"""
import ctypes as c
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from apply_sdk_patches import apply_sdk_patches

ROOT=Path(__file__).resolve().parents[1]
SIZE=512*1024


def function(source,name):
    start=source.index('  SDK_INLINE BOOL '+name+'(')
    brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[start:end]


def sdk_function(source,signature):
    start=source.index(signature);start=source.rfind('\n',0,start)+1
    brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[start:end]


def main():
    previous=os.getcwd()
    with tempfile.TemporaryDirectory(prefix='vitanum-backup-') as tmp:
        tmp=Path(tmp);patched=apply_sdk_patches(tmp/'sdk')
        stub='''#pragma once
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
typedef int BOOL;
typedef void (*MIDmaCallback)(void *);
typedef enum { CARD_RESULT_SUCCESS=0,CARD_RESULT_FAILURE,CARD_RESULT_INVALID_PARAM,CARD_RESULT_UNSUPPORTED,CARD_RESULT_TIMEOUT,CARD_RESULT_ERROR,CARD_RESULT_NO_RESPONSE,CARD_RESULT_CANCELED } CARDResult;
#define TRUE 1
#define FALSE 0
#define SDK_INLINE static inline
#define SDK_BUILD_VITA 1
#define SDK_VERSION_MAJOR 4
#define SDK_PORT 1
BOOL Vitanum_CardRead(u32,void *,u32,MIDmaCallback,void *);
BOOL Vitanum_CardWrite(u32,const void *,u32,BOOL,MIDmaCallback,void *);
BOOL Vitanum_CardVerify(u32,const void *,u32,MIDmaCallback,void *);
BOOL Vitanum_CardErase(u32,u32,MIDmaCallback,void *);
'''
        (tmp/'nitro.h').write_text(stub)
        wrappers=(patched['include/nitro/card/backup.h']).read_text()
        source='''#include "nitro.h"
#include <errno.h>
#include <stdlib.h>
typedef int CARDiOwner;
typedef int CARDTargetMode;
typedef int OSIntrMode;
enum { CARD_TARGET_NONE=-1, OS_LOCK_ID_ERROR=-1 };
typedef struct { CARDResult result; } Command;
typedef struct { Command *cmd; int lock_owner,lock_target,lock_ref; void *lock_queue; } CARDiCommon;
static Command card_command;
static CARDiCommon cardi_common={.cmd=&card_command};
static int fault;
static OSIntrMode OS_DisableInterrupts(void) { return 0; }
static void OS_RestoreInterrupts(OSIntrMode value) { (void)value; }
static void OS_WakeupThread(void *value) { (void)value; }
static void OS_Panic(const char *message,...) { (void)message;abort(); }
'''
        common=patched['libraries/card/src/card_common.c'].read_text()
        source+=sdk_function(common,'void CARDi_VitanumBackupComplete(')+'\n'
        source+=sdk_function(common,'void CARDi_UnlockResource (')+'\n'
        for name in ('CARDi_ReadBackup','CARDi_WriteBackup','CARDi_WriteAndVerifyBackup','CARDi_VerifyBackup'):
            source+=function(wrappers,name)+'\n'
        source+='''
void prepare_operation(void) { cardi_common.lock_owner=123;cardi_common.lock_target=2;cardi_common.lock_ref=1; }
int result_code(void) { return cardi_common.cmd->result; }
int unlock_result(void) { CARDi_UnlockResource(123,2);return cardi_common.cmd->result; }
void fail_operation(int value) { fault=value; }
int test_flush(FILE *file) { if (fault==1) {errno=ENOSPC;return EOF;}return fflush(file); }
int test_close(FILE *file) { int value=fclose(file);return fault==2 ? EOF : value; }
size_t test_write(const void *data,size_t a,size_t b,FILE *file) {
 if(fault==3) {errno=ENOSPC;return 0;}return fwrite(data,a,b,file);
}
int read_backup(u32 address,void *data,u32 size,MIDmaCallback callback,void *arg) { return CARDi_ReadBackup(address,data,size,callback,arg,1); }
int write_backup(u32 address,void *data,u32 size,MIDmaCallback callback,void *arg) { return CARDi_WriteAndVerifyBackup(address,data,size,callback,arg,1); }
int verify_backup(u32 address,void *data,u32 size,MIDmaCallback callback,void *arg) { return CARDi_VerifyBackup(address,data,size,callback,arg,1); }
'''
        (tmp/'shim.c').write_text(source)
        compiler=os.environ.get('CC') or shutil.which('cc') or shutil.which('clang-18')
        subprocess.run([compiler,'-std=c11','-D_POSIX_C_SOURCE=200809L','-O2','-Wall','-Wextra','-Werror',
            '-Dfwrite=test_write','-Dfflush=test_flush','-Dfclose=test_close','-fPIC','-I',str(tmp),
            '-c',str(ROOT/'runtime/platform/card_backup.c'),'-o',str(tmp/'backup.o')],check=True)
        library=tmp/'backup.so'
        subprocess.run([compiler,'-std=c11','-O2','-shared','-fPIC','-I',str(tmp),str(tmp/'shim.c'),str(tmp/'backup.o'),'-o',str(library)],check=True)
        dll=c.CDLL(str(library));cbtype=c.CFUNCTYPE(None,c.c_void_p);events=[]
        callback=cbtype(lambda arg:events.append((dll.result_code(),arg)))
        for name in ('read_backup','write_backup','verify_backup'):
            getattr(dll,name).argtypes=[c.c_uint32,c.c_void_p,c.c_uint32,cbtype,c.c_void_p]
        dll.Vitanum_CardErase.argtypes=[c.c_uint32,c.c_uint32,cbtype,c.c_void_p]
        dll.fail_operation.argtypes=[c.c_int]
        os.chdir(tmp);save=tmp/'save.bin';checks=0
        def operation(name,address,data,size,success):
            nonlocal checks
            dll.prepare_operation()
            events.clear();result=getattr(dll,name)(address,data,size,callback,c.c_void_p(123))
            if bool(result)!=success or len(events)!=1 or events[0][1]!=123 or (events[0][0]==0)!=success:
                raise ValueError(f'{name}: return {result}, callbacks {events}, expected success={success}')
            if dll.unlock_result()!=events[0][0]:raise ValueError('SDK unlock erased the completion error')
            checks+=1
        out=c.create_string_buffer(32)
        operation('read_backup',SIZE-32,out,32,True)
        assert out.raw==b'\xff'*32 and not save.exists()
        # Existing 128 KiB legacy files retain all bytes; missing flash is erased.
        legacy=b'Existing bank\x00'+bytes(range(256))*511
        save.write_bytes(legacy)
        operation('read_backup',len(legacy)-16,out,32,True)
        assert out.raw==legacy[-16:]+b'\xff'*16 and save.read_bytes()==legacy
        payload=c.create_string_buffer(b'New alternating bank\x00\xfe\xff',25)
        operation('write_backup',0x40000,payload,25,True)
        actual=save.read_bytes();assert len(actual)==SIZE and actual[:len(legacy)]==legacy
        assert actual[0x40000:0x40019]==payload.raw
        assert actual[len(legacy):0x40000]==b'\xff'*(0x40000-len(legacy))
        operation('verify_backup',0x40000,payload,25,True)
        payload[0]=b'X';operation('verify_backup',0x40000,payload,25,False)
        before=save.read_bytes()
        for address,size in ((SIZE+1,1),(SIZE,1),(0xffffffff,32)):
            operation('write_backup',address,payload,size,False)
            operation('read_backup',address,out,size,False)
            assert save.read_bytes()==before
        operation('write_backup',0,None,4,False)
        operation('write_backup',SIZE,None,0,True)
        assert save.read_bytes()==before
        events.clear();assert dll.Vitanum_CardErase(0x40000,25,callback,None)
        assert events==[(0,None)] and save.read_bytes()[0x40000:0x40019]==b'\xff'*25
        for fault in (1,2,3):
            dll.fail_operation(fault);operation('write_backup',0x40000,payload,25,False)
            dll.fail_operation(0)
        # A non-file path must complete with an error, not dereference a null FILE.
        save.rename(tmp/'preserved.bin');save.mkdir()
        operation('read_backup',0,out,32,False)
        operation('write_backup',0,payload,25,False)
        save.rmdir()
        operation('write_backup',7,payload,25,True)
        assert save.stat().st_size==SIZE and save.read_bytes()[:7]==b'\xff'*7
        os.chdir(previous)
        print(f'{checks} native backup/wrapper checks passed, including callbacks and injected I/O failures.')


if __name__=='__main__':main()
