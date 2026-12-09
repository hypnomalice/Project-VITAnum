from pathlib import Path
import re,tempfile,subprocess,json
R=Path(__file__).resolve().parents[1];report=R/'local-data/test-results'
report.mkdir(parents=True,exist_ok=True)
def fun(src,name):
 m=re.search(r'(?m)^(?:extern "C" )?(?:static )?[^\n;]+\b'+name+r'\([^;]*?\)\s*\{',src);assert m,name
 end=src.index('{',m.start())+1;depth=1
 while depth:depth+=(src[end]=='{')-(src[end]=='}');end+=1
 return src[m.start():end].replace('extern "C" ','')+'\n'
import importlib.util
spec=importlib.util.spec_from_file_location('sync',R/'engine/tools/scripts/sync_libntr_patch.py');helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
base=(R/'engine/subprojects/libntr/libraries/sim/src/sim_g2.cpp').read_bytes().replace(b'\r\n',b'\n');original,updated,section=helper.sections((R/'patches/libntr/vita-poketch-raster.patch').read_bytes())['libraries/sim/src/sim_g2.cpp'];assert helper.blob_hash(base)==original
g2=helper.apply_section(base,section);assert helper.blob_hash(g2)==updated;g2=g2.decode();front=(R/'runtime/platform/vita_frontend.inc').read_text();cache=(R/'runtime/platform/poketch_raster_cache.inc').read_text()
code=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>
typedef uint8_t u8;typedef uint32_t u32;
typedef struct {u32 values[62];} RasterRegisters;
static RasterRegisters rasterLines[192],rasterSaved,live;
static bool rasterActive,sPresentationRasterPrepared;
static int prepares,writes,allocations,allocCalls,failAt;
static void WriteRasterRegisters(RasterRegisters r){live=r;++writes;}
static void G2SIM_BeginRaster(void){++prepares;rasterActive=true;}
static void G2SIM_EndRaster(void){rasterActive=false;}
static void *testMalloc(size_t n){++allocCalls;if(failAt==allocCalls)return NULL;++allocations;return malloc(n);}
static void testFree(void*p){if(p){--allocations;free(p);}}
#define malloc testMalloc
#define free testFree
static u8 s_HW_DB_BG_VRAM[0x20000],s_HW_DB_OBJ_VRAM[0x20000],s_HW_DB_OAM[0x400],s_HW_DB_BG_PLTT[512],s_HW_DB_OBJ_PLTT[512];
static u8 s_SIM_DBG_BGSenable[4]={1,1,1,1},s_SIM_DBG_OAMSenable=1;
static u32 s_reg_GX_POWCNT,s_reg_GXS_DB_MASTER_BRIGHT;
'''+fun(g2,'G2SIM_ReuseRaster')+fun(g2,'G2SIM_SubRasterStateBytes')+fun(g2,'G2SIM_CopySubRasterState')+fun(front,'BeginPresentationRaster')+cache.replace('extern "C" ','')+r'''
static void dirty(u8*p){*p^=1;assert(!ReusePoketchRaster());assert(ReusePoketchRaster());}
static void releaseCache(void){testFree(sPoketchCurrentInputs);testFree(sPoketchPreviousInputs);sPoketchCurrentInputs=sPoketchPreviousInputs=NULL;sPoketchInputsValid=false;}
int main(void){for(int failure=1;failure<=2;++failure){allocCalls=0;failAt=failure;assert(!ReusePoketchRaster());assert(!allocations&&!sPoketchCurrentInputs&&!sPoketchPreviousInputs);}failAt=0;
assert(G2SIM_SubRasterStateBytes()==193*31*4);u32*p=testMalloc(G2SIM_SubRasterStateBytes()+8);p[193*31]=0xaabbccdd;
for(unsigned l=0;l<192;++l)for(unsigned r=0;r<62;++r)rasterLines[l].values[r]=l*100+r;
for(unsigned r=0;r<62;++r)rasterSaved.values[r]=r+1000;G2SIM_CopySubRasterState(p);
assert(p[0]==1001&&p[1]==1032&&p[30]==1061&&p[31]==1&&p[193*31-1]==19161&&p[193*31]==0xaabbccdd);testFree(p);
assert(!ReusePoketchRaster());for(unsigned i=0;i<100;++i)assert(ReusePoketchRaster());
dirty(s_HW_DB_BG_VRAM);dirty(s_HW_DB_BG_VRAM+0x1ffff);dirty(s_HW_DB_OBJ_VRAM);dirty(s_HW_DB_OBJ_VRAM+0x1ffff);dirty(s_HW_DB_OAM+1023);dirty(s_HW_DB_BG_PLTT+511);dirty(s_HW_DB_OBJ_PLTT+511);
dirty((u8*)&rasterSaved.values[1]);dirty((u8*)&rasterSaved.values[61]);dirty((u8*)&rasterLines[0].values[32]);dirty((u8*)&rasterLines[191].values[61]);dirty((u8*)&rasterLines[99].values[42]);dirty((u8*)&s_reg_GXS_DB_MASTER_BRIGHT);dirty((u8*)&s_reg_GX_POWCNT);dirty(s_SIM_DBG_BGSenable+3);dirty(&s_SIM_DBG_OAMSenable);
/* Main-only scanline changes cannot suppress or advance watch app state. */
rasterSaved.values[0]^=1;rasterLines[100].values[20]^=1;assert(ReusePoketchRaster());sPoketchInputsValid=false;assert(!ReusePoketchRaster());
sPresentationRasterPrepared=false;BeginPresentationRaster();assert(prepares==1&&rasterActive);G2SIM_EndRaster();live.values[1]=0;BeginPresentationRaster();assert(prepares==1&&rasterActive&&writes==1&&live.values[1]==rasterSaved.values[1]);G2SIM_EndRaster();sPresentationRasterPrepared=false;BeginPresentationRaster();assert(prepares==2);G2SIM_EndRaster();releaseCache();assert(!allocations);
puts("Exact watch cache passes: full Sub VRAM/OAM/palette limits, all 193 Sub raster records, affine/window/blend changes, brightness/display selection/debug controls, normal Main changes, forced invalidation and allocation failure. Main and watch prepare HBlank once per presentation frame; reactivation restores saved registers without rerunning callbacks.");return 0;}
'''
with tempfile.TemporaryDirectory(prefix='vitanum-watch-cache-') as td:
 p=Path(td);(p/'check.c').write_text(code);subprocess.run(['cc','-std=gnu11','-O1','-Wall','-Wextra','-Wno-misleading-indentation','-Werror','-fsanitize=address,undefined',str(p/'check.c'),'-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],check=True)
assert '    ++sRenderFrame;\n    sPresentationRasterPrepared=false;' in front
overlay=(R/'runtime/platform/vita_poketch_overlay.inc').read_text();assert 'ReusePoketchRaster()' in overlay and 'G2SIM_RenderPoketchRGBA' in overlay and 'BeginPresentationRaster();' in overlay and 'sPoketchInputsValid=false' in overlay
for forbidden in ['fopen(','Sprite_UpdateAnim','glReadPixels','sNativeSceneFramebuffer']:assert forbidden not in cache,forbidden
(report/'watch-cache-tests.json').write_text(json.dumps({'exact_native_sub_raster_and_memory_inputs':True,'all_memory_limits_and_dirty_regions':True,'no_app_clock_throttling':True,'one_hblank_pass':True,'allocation_failure_fallback':True,'asan_ubsan':True,'physical_performance_pending':True},indent=2)+'\n')
