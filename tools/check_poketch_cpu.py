from pathlib import Path
import re,subprocess,tempfile,json,importlib.util
R=Path(__file__).resolve().parents[1];out=R/'local-data/test-results'
out.mkdir(parents=True,exist_ok=True)
spec=importlib.util.spec_from_file_location('sync',R/'engine/tools/scripts/sync_libntr_patch.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
base=(R/'engine/subprojects/libntr/libraries/sim/src/sim_g2.cpp').read_bytes().replace(b'\r\n',b'\n');a,b,part=m.sections((R/'patches/libntr/vita-poketch-raster.patch').read_bytes())['libraries/sim/src/sim_g2.cpp'];assert m.blob_hash(base)==a
effective=m.apply_section(base,part);assert m.blob_hash(effective)==b;src=effective.decode();core=src[src.index('#ifdef SDK_BUILD_VITA\n/* The native Pok'):].replace('#ifdef SDK_BUILD_VITA','').replace('#endif','').replace('extern "C" ','')
assert not re.search(r'\bgl[A-Z]|glTex|DrawEngine',core)
code=r'''
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>
#include <math.h>
typedef uint32_t u32;typedef uint16_t u16;typedef uint8_t u8;
typedef struct {u32 values[62];} RasterRegisters;static RasterRegisters rasterLines[192];
static u32 s_reg_GXS_DB_DISPCNT,s_reg_GX_POWCNT=0x8000,s_reg_G2S_DB_BG0CNT,s_reg_G2S_DB_BG1CNT,s_reg_G2S_DB_BG2CNT,s_reg_G2S_DB_BG3CNT,s_reg_G2S_DB_BLDCNT,s_reg_G2S_DB_BLDALPHA,s_reg_G2S_DB_BLDY,s_reg_GXS_DB_MASTER_BRIGHT;
static u16 s_HW_DB_OAM[512],s_HW_DB_OBJ_PLTT[256],s_HW_DB_BG_PLTT[256];static u8 s_SIM_DBG_BGSenable[4]={1,1,1,1},s_SIM_DBG_OAMSenable=1;
static u32 OBJLine[2][256];static u8 OBJWindow[2][256];static u32 bgspace[4][256*384],fixtures[4][256],objects[4][256];static u8 *bgsTexTable[4];static u8 masks[256];static unsigned bgCalls,objCalls;
static void G2SIM_ApplyRasterLine(unsigned y){(void)y;}
static void DrawBGLine_Text(unsigned y,unsigned b,unsigned mosaic,unsigned sub){assert(sub==1&&!mosaic);++bgCalls;memcpy(bgspace[b]+(191-y)*256,fixtures[b],256*4);}
static void G2SIM_DrawOBJ(unsigned y,unsigned sub,int priority){assert(sub==1&&y<64);++objCalls;memcpy(OBJLine[1],objects[priority>>10],256*4);}
static u8 G2SIM_WindowMask(unsigned x,unsigned y,unsigned sub,bool obj){(void)y;(void)obj;assert(sub==1);return masks[x]&((s_reg_GXS_DB_DISPCNT>>8)|32);}
'''+core+r'''
static u32 rng=7;static u32 next(void){rng=rng*1664525u+1013904223u;return rng;}
static u32 reference(unsigned x,unsigned y){if(s_reg_GXS_DB_DISPCNT&0x80)return 0xffffffffu;
 unsigned cols[6],ids[6],rank[6],n=0,mask=masks[x]&((s_reg_GXS_DB_DISPCNT>>8)|32),pri[4]={s_reg_G2S_DB_BG0CNT,s_reg_G2S_DB_BG1CNT,s_reg_G2S_DB_BG2CNT,s_reg_G2S_DB_BG3CNT};
 cols[n]=PoketchRGB(s_HW_DB_BG_PLTT[0]);ids[n]=5;rank[n++]=100;
 for(unsigned i=0;i<4;++i)if((mask&(1u<<i))&&(fixtures[i][x]>>24)){cols[n]=fixtures[i][x];ids[n]=i;rank[n++]=(pri[i]&3)*8+i+1;}
 if(y<64&&(mask&16))for(unsigned i=0;i<4;++i){u32 v=objects[i][x];bool bmp=v&0x40000000;if(bmp?!(v&0x8000):!(v&255))continue;unsigned alpha=bmp?(v>>24)&31:v&0x80000000?254:255;cols[n]=(PoketchRGB(bmp?v&0x7fff:s_HW_DB_OBJ_PLTT[v&255])&0xffffff)|(alpha<<24);ids[n]=4;rank[n++]=i*8;break;}
 for(unsigned i=0;i<n;++i)for(unsigned j=i+1;j<n;++j)if(rank[j]<rank[i]){unsigned t=rank[i];rank[i]=rank[j];rank[j]=t;t=cols[i];cols[i]=cols[j];cols[j]=t;t=ids[i];ids[i]=ids[j];ids[j]=t;}
 if(n==1){cols[1]=cols[0];ids[1]=5;}unsigned ctrl=s_reg_G2S_DB_BLDCNT,mode=(ctrl>>6)&3,a=cols[0]>>24,first=ids[0],second=ids[1];bool special=first==4&&a!=255;bool blend=(mask&32)&&(ctrl&(256u<<second))&&(special||(mode==1&&(ctrl&(1u<<first))));
 double eva=fmin(16,s_reg_G2S_DB_BLDALPHA&31)/16.,evb=fmin(16,(s_reg_G2S_DB_BLDALPHA>>8)&31)/16.;if(special&&a<=16){eva=a/16.;evb=1-eva;}double bright=fmin(16,s_reg_G2S_DB_BLDY&31)/16.,master=fmin(16,s_reg_GXS_DB_MASTER_BRIGHT&31)/16.;unsigned mm=(s_reg_GXS_DB_MASTER_BRIGHT>>14)&3,result=0xff000000u;
 for(unsigned shift=0;shift<24;shift+=8){double f=(cols[0]>>shift)&255,b=(cols[1]>>shift)&255;if(blend)f=fmin(255,f*eva+b*evb);else if((mask&32)&&(ctrl&(1u<<first))){if(mode==2)f+=(255-f)*bright;else if(mode==3)f*=1-bright;}if(mm==1)f+=(255-f)*master;else if(mm==2)f*=1-master;result|=(unsigned)lround(f)<<shift;}return result;
}
int main(void){static u32 result[256*192+1];for(unsigned b=0;b<4;++b)bgsTexTable[b]=(u8*)bgspace[b];for(unsigned i=0;i<128;++i)s_HW_DB_OAM[i*4]=0x200;for(unsigned i=0;i<4;++i){s_HW_DB_OAM[i*4]=0;s_HW_DB_OAM[i*4+1]=3u<<14;s_HW_DB_OAM[i*4+2]=i<<10;}
 for(unsigned i=0;i<256;++i)s_HW_DB_OBJ_PLTT[i]=next()&32767;
 assert(!G2SIM_RenderPoketchRGBA(NULL));rasterLines[120].values[1]=1;assert(!G2SIM_RenderPoketchRGBA(result)&&!bgCalls);rasterLines[120].values[1]=0;
 for(unsigned trial=0;trial<100;++trial){s_reg_GXS_DB_DISPCNT=0x1f00|(trial==99?0x80:0);s_reg_G2S_DB_BG0CNT=next()&3;s_reg_G2S_DB_BG1CNT=next()&3;s_reg_G2S_DB_BG2CNT=next()&3;s_reg_G2S_DB_BG3CNT=next()&3;s_reg_G2S_DB_BLDCNT=next()&0x3fff;s_reg_G2S_DB_BLDALPHA=next()&0x1f1f;s_reg_G2S_DB_BLDY=next()&31;s_reg_GXS_DB_MASTER_BRIGHT=(next()&0xc000)|(next()&31);s_HW_DB_BG_PLTT[0]=next()&32767;
  for(unsigned x=0;x<256;++x){masks[x]=next()&63;for(unsigned b=0;b<4;++b){fixtures[b][x]=(next()&3)?0xff000000u|(next()&0xffffff):0;unsigned mode=next()%5;objects[b][x]=mode==0?0:mode==1?(next()&255)|0x80000000:mode==2?(next()&32767)|0x8000|0x40000000|((1+next()%16)<<24):next()&255;}}
  result[256*192]=0x12345678;assert(G2SIM_RenderPoketchRGBA(result)&&result[256*192]==0x12345678);
  for(unsigned y=0;y<192;++y)for(unsigned x=0;x<256;++x){u32 a=result[y*256+x],b=reference(x,y);assert((a>>24)==255);for(unsigned sh=0;sh<24;sh+=8)assert(abs((int)((a>>sh)&255)-(int)((b>>sh)&255))<=2);}
 }assert(bgCalls==100*192*4&&objCalls==100*64*4);puts("Native CPU watch: 4.9 million pixels match independent sorted-layer/effect reference within 2 RGB levels; OBJ/bitmap alpha, all blend/brightness modes, window masks, tie priorities, forced blank, guards and output bounds pass. No GL/shared world textures in the entry path.");return 0;}
'''
with tempfile.TemporaryDirectory(prefix='vitanum-watch-cpu-') as td:
 p=Path(td);(p/'check.c').write_text(code);subprocess.run(['cc','-std=gnu11','-O1','-Wall','-Wextra','-Wno-misleading-indentation','-Werror','-fsanitize=address,undefined',str(p/'check.c'),'-lm','-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],check=True)
(out/'watch-cpu-tests.json').write_text(json.dumps({'native_original_scanline_routines':True,'independent_priority_and_effect_reference_pixels':4915200,'maximum_rgb_tolerance':2,'no_gl_in_native_cpu_entry':True,'world_texture_rings_untouched':True,'mode_guard_and_output_bounds':True,'asan_ubsan':True,'hardware_fps_pending':True},indent=2)+'\n')
