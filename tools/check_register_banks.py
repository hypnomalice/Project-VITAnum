#!/usr/bin/env python3
"""Exercise actual SDK G3 table copies/fills against native alias definitions."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from generate_register_banks import ROOT, bank_definitions, layout


def extract(source,name):
    start=source.index('void '+name+' (');begin=source.index('{',start);end=begin+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]


def main():
    compiler=os.environ.get('CC') or next((shutil.which(x) for x in
        ('cc','gcc','clang','clang-18') if shutil.which(x)),None)
    if not compiler:raise ValueError('Set CC to a GNU-compatible host C compiler')
    original,entries=layout()
    sdk=(ROOT/'engine/subprojects/libntr/libraries/gx/src/g3x.c').read_text()
    declarations='\n'.join('extern '+kind+' '+name+';' for kind,size,name,bank,offset in entries)
    prefix='#include <stdint.h>\n#include <string.h>\n#include <assert.h>\n#include <stdio.h>\n'
    prefix+='typedef volatile uint16_t REGType16v;typedef volatile uint32_t REGType32v;typedef uint16_t GXRgb;typedef uint32_t u32;\n'
    storage=prefix+declarations+bank_definitions(entries)
    body=prefix+declarations+r'''
int GXi_DmaId;
volatile uint32_t reg_G3_SHININESS;
#define SDK_VERSION_MAJOR 4
#define GX_DMA_NOT_USE -1
#define SDK_NULL_ASSERT assert
#define REG_EDGE_COLOR_0_L_ADDR (&s_reg_G3X_EDGE_COLOR_0_L)
#define REG_FOG_TABLE_0_ADDR (&s_reg_G3X_FOG_TABLE_0)
#define REG_TOON_TABLE_0_L_ADDR (&s_reg_G3X_TOON_TABLE_0_L)
static void MI_CpuCopy16(const void *s,void *d,unsigned n){memcpy(d,s,n);}
static void MI_Copy32B(const void *s,void *d){memcpy(d,s,32);}
static void MI_CpuFill32(void *d,u32 v,unsigned n){for(unsigned i=0;i<n/4;++i)((volatile u32 *)d)[i]=v;}
static void MI_DmaFill32(int channel,void *d,u32 v,unsigned n){(void)channel;MI_CpuFill32(d,v,n);}
static void MI_DmaFill32Async(int channel,void *d,u32 v,unsigned n,void *callback,void *arg){
    (void)callback;(void)arg;MI_DmaFill32(channel,d,v,n);
}
'''
    for name in ('G3X_SetEdgeColorTable','G3X_SetFogTable','G3X_SetToonTable','G3X_InitTable'):
        body+=extract(sdk,name)+'\n'
    body+='int main(void) {\nGXRgb edges[8],toon[32];u32 fog[8];\n'
    body+='for(unsigned i=0;i<8;++i){edges[i]=0x100+i*0x123;fog[i]=0x12345678+i*0x01020304;}\n'
    body+='for(unsigned i=0;i<32;++i)toon[i]=0x321+i*0x101;\n'
    body+='G3X_SetEdgeColorTable(edges);G3X_SetFogTable(fog);G3X_SetToonTable(toon);\n'
    for kind,size,name,bank,offset in entries:
        array='edges' if 'EDGE_COLOR' in name else ('fog' if 'FOG_TABLE' in name else 'toon')
        byteoffset=offset-(32 if array=='toon' else 0)
        body+=f'assert({name}==*({"uint16_t" if size==2 else "uint32_t"} *)((unsigned char *){array}+{byteoffset}));\n'
    # Write through every halfword alias and read through its word alias.
    for kind,size,name,bank,offset in entries:
        if not name.endswith('_L'):continue
        word=name[:-2];high=word+'_H'
        body+=f'{name}=0x1357;{high}=0x2468;assert({word}==0x24681357);\n'
        body+=f'{word}=0xabcd7654;assert({name}==0x7654 && {high}==0xabcd);\n'
    body+='for(int mode=-1;mode<1;++mode){\nG3X_SetEdgeColorTable(edges);G3X_SetFogTable(fog);G3X_SetToonTable(toon);GXi_DmaId=mode;G3X_InitTable();\n'
    for kind,size,name,bank,offset in entries:body+=f'assert({name}==0);\n'
    body+='}\nputs("Native register banks passed: original SDK table copies and CPU/DMA initialization; 84 word/halfword aliases.");\n}\n'
    with tempfile.TemporaryDirectory(prefix='vitanum-register-banks-') as directory:
        temp=Path(directory);(temp/'storage.c').write_text(storage);(temp/'check.c').write_text(body)
        executable=temp/('check.exe' if os.name=='nt' else 'check')
        subprocess.run([compiler,'-std=c11','-O2','-fno-strict-aliasing','-Wall','-Wextra','-Werror',
            str(temp/'storage.c'),str(temp/'check.c'),'-o',str(executable)],check=True)
        subprocess.run([str(executable)],check=True)


if __name__=='__main__':main()
