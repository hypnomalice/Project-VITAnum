#!/usr/bin/env python3
"""Give native G3 lookup registers their real contiguous, aliased storage."""
import argparse
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
SDK=ROOT/'engine/subprojects/libntr/include'
DECL=re.compile(r'^(REGType(16|32)v) (s_reg_G3X_(?:EDGE_COLOR|FOG_TABLE|TOON_TABLE)_\d+(?:_[LH])?);[ \t]*$',re.M)


def layout():
    original=(SDK/'simulator/simvariables.h').read_text()
    hardware=(SDK/'nitro/hw/ARM9/ioreg_G3X.h').read_text()
    entries=[]
    for match in DECL.finditer(original):
        kind,bits,name=match.group(1,2,3)
        macro=name.replace('s_reg_G3X_','REG_')+'_OFFSET'
        offset=re.findall(r'^#define '+macro+r'\s+(0x[0-9a-fA-F]+)\s*$',hardware,re.M)
        if len(offset)!=1:raise ValueError(f'Review the hardware register offset: {name}')
        address=int(offset[0],16)
        bank,base=('sVitanumG3EdgeTable',0x330) if 'EDGE_COLOR' in name else ('sVitanumG3FogToonTables',0x360)
        if not base<=address<base+(16 if base==0x330 else 96):
            raise ValueError(f'Register falls outside its lookup bank: {name}')
        entries.append((kind,int(bits)//8,name,bank,address-base))
    if len(entries)!=84 or len({e[2] for e in entries})!=84:
        raise ValueError('Review the original 84 edge/fog/toon register declarations')
    return original,entries


def bank_definitions(entries):
    text='\n/* Fog (32 bytes) is immediately followed by toon (64 bytes).\n * G3X_InitTable intentionally fills both with one 96-byte transfer. */\n'
    text+='volatile unsigned int sVitanumG3EdgeTable[4] __attribute__((aligned(4)));\n'
    text+='volatile unsigned int sVitanumG3FogToonTables[24] __attribute__((aligned(4)));\n'
    for kind,size,name,bank,offset in entries:
        text+=f'__asm__(".global {name}\\n.set {name}, {bank}+{offset}\\n.type {name}, %object\\n.size {name}, {size}\\n");\n'
    return text


def generate():
    original,entries=layout()
    declarations=DECL.sub(lambda m:'extern '+m.group(0).rstrip(),original)
    return '// Generated from pinned portable variables and original hardware offsets.\n'+declarations+bank_definitions(entries)


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('output',type=Path)
    args=ap.parse_args();content=generate();args.output.parent.mkdir(parents=True,exist_ok=True)
    if not args.output.is_file() or args.output.read_text()!=content:args.output.write_text(content)


if __name__=='__main__':main()
