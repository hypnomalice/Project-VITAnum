#!/usr/bin/env python3
"""Cross-compile the Vita Pokemon record layout and its odd-slot nickname copy.

Checks the retail byte layout, unchanged party/PC/daycare layout and a negative control
which restores the unsafe vectorized nickname copy. No ROM or save input.
"""
import argparse,json,re,shlex,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'build-runtime');p.add_argument('--out',type=Path);p.add_argument('--compiled',action='store_true',help='Also inspect the built game getter and setter');a=p.parse_args()
 commands=json.loads((a.build_dir/'compile_commands.json').read_text());entry=next(e for e in commands if e['file'].endswith('/src/pokemon.c'))
 original=shlex.split(entry['command']);args=[];i=0
 while i<len(original):
  arg=original[i]
  if arg=='-o':i+=2;continue
  if arg=='-c':i+=1;continue
  if arg=='-include' and 'cmake_pch' in original[i+1]:i+=2;continue
  if arg==entry['file']:i+=1;continue
  args.append(arg);i+=1
 header=(ROOT/'engine/include/struct_defs/pokemon.h').read_text()
 assert '#pragma pack(push, 4)' not in header, 'Keep the existing save-record ABI'
 results={}
 with tempfile.TemporaryDirectory(prefix='vitanum-mon-layout-') as td:
  temp=Path(td)
  for name,text in [('fixed',header),('negative_control',header)]:
   h=temp/(name+'.h');h.write_text(text)
   c=temp/(name+'.c');asm=temp/(name+'.s')
   c.write_text('#include "pch/global_pch.h"\n#include "'+str(h)+'"\n#include "pc_boxes.h"\n#include "struct_defs/daycare.h"\n'+'''
const unsigned vitanum_record_layout[] = {
 sizeof(Pokemon), sizeof(BoxPokemon), sizeof(PokemonDataBlockC),
 offsetof(Pokemon,party), offsetof(BoxPokemon,dataBlocks),
 offsetof(PokemonDataBlockC,nickname), offsetof(PokemonDataBlockC,ribbonsDS2),
 __alignof__(BoxPokemon), __alignof__(PokemonDataBlockC),
 sizeof(PCBoxes), offsetof(PCBoxes,boxMons), sizeof(DaycareMon), sizeof(Daycare)
};
void vitanum_nickname_copy(PokemonDataBlockC *source, charcode_t *dest) {
 for (unsigned i=0;i<MON_NAME_LEN;++i) dest[i]=((const VOLATILE charcode_t *)source->nickname)[i];
 dest[MON_NAME_LEN]=CHAR_EOS;
}
'''.replace('CHAR_EOS','0xffff').replace('((const VOLATILE charcode_t *)source->nickname)[i]', '((const volatile charcode_t *)source->nickname)[i]' if name=='fixed' else 'source->nickname[i]'))
   r=subprocess.run(args+['-S',str(c),'-o',str(asm)],cwd=entry['directory'],capture_output=True,text=True)
   if r.returncode:raise RuntimeError(r.stderr)
   code=asm.read_text();table=code.split('vitanum_record_layout:',1)[1]
   values=[int(x,0) for x in re.findall(r'\.word\s+(-?0x[0-9a-f]+|-?\d+)',table)][:13]
   aligned8=bool(re.search(r'vld1\.64[^\n]*:64',code))
   results[name]={'layout':values,'requires_eight_byte_vector_load':aligned8}
 assert results['fixed']['layout']==[236,136,32,136,8,0,24,8,8,74192,8,240,488],results
 assert results['negative_control']['layout']==results['fixed']['layout'],results
 assert not results['fixed']['requires_eight_byte_vector_load'],results
 assert results['negative_control']['requires_eight_byte_vector_load'],results
 if a.compiled:
  obj=Path(original[original.index('-o')+1]);obj=obj if obj.is_absolute() else Path(entry['directory'])/obj
  tool=Path(original[0]).with_name('arm-vita-eabi-objdump')
  compiled={}
  for function in ('BoxPokemon_GetDataInternal','BoxPokemon_SetDataInternal'):
   code=subprocess.check_output([str(tool),'-d','--disassemble='+function,str(obj)],text=True)
   assert '<'+function+'>' in code, 'Compiled function unavailable: '+function
   unsafe=[line for line in code.splitlines() if re.search(r'v(?:ld|st)1[^\n]*:64',line)]
   assert not unsafe, (function,unsafe)
   compiled[function]={'unsafe_eight_byte_vector_accesses':unsafe}
  results['compiled_game']=compiled
 if a.out:a.out.write_text(json.dumps(results,indent=2)+'\n')
 print(json.dumps(results));print('Party, PC and daycare layouts preserved; nickname copy uses safe halfword reads.')
if __name__=='__main__':main()
