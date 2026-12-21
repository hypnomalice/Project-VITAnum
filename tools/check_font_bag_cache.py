"""Check real font access functions and exact completed-frame cache behavior."""
from pathlib import Path
import re,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]

def function(source,name):
    match=re.search(r'(?m)^(?:static )?(?:void|u32|u8|s32) '+name+r'\([^;]*?\)\n\{',source)
    if not match:raise ValueError('Function missing: '+name)
    begin=match.start();pos=source.index('{',match.start());depth=1;end=pos+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[begin:end]+'\n'

prefix=r'''
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint16_t charcode_t;typedef int BOOL;
enum HeapID { HEAP_ID_SYSTEM=0 };
#define CHAR_QUESTION 2
typedef struct { unsigned char data[4096]; } NARC;
typedef struct { u8 gfx[128],width,height; } TextGlyph;
static int reads,liveCache,liveHeap,failCache;
void *cacheAlloc(size_t size) { if(failCache)return NULL;void *p=malloc(size);assert(p);++liveCache;return p; }
void cacheFree(void *p) { if(p){assert(liveCache>0);--liveCache;free(p);} }
void *Heap_Alloc(unsigned heap,size_t size) { (void)heap;void *p=malloc(size);assert(p);++liveHeap;return p; }
void Heap_Free(void *p) { assert(p && liveHeap>0);--liveHeap;free(p); }
static void NARC_ReadFromMember(NARC *n,u32 member,u32 off,u32 size,void *out) {
    (void)member;assert(off+size<=sizeof(n->data));++reads;memcpy(out,n->data+off,size);
}

'''

font_test=r'''
static u8 Width(const FontManager *m,u32 c) { (void)m;return (u8)(1+c%11); }
int main(void) {
    NARC n;for(unsigned i=0;i<sizeof(n.data);++i)n.data[i]=(u8)(i*37+11);
    for(int shape=0;shape<4;++shape) {
        FontManager f={0};f.narc=&n;f.header.size=16;f.header.numGlyphs=8;f.header.maxHeight=16;
        f.glyphShape=shape;f.glyphSize=16u*(shape==0?1:shape==3?4:2);f.glyphWidthFunc=Width;
        reads=0;FontManager_LoadGlyphs(&f,GLYPH_ACCESS_MODE_LAZY,HEAP_ID_SYSTEM);
#ifdef SDK_BUILD_VITA
        assert(reads==1 && liveCache==1 && liveHeap==0);
#else
        assert(reads==0 && liveCache==0 && liveHeap==0);
#endif
        for(int shade=0;shade<2;++shade) for(unsigned ch=1;ch<=8;++ch) {
            TextGlyph a,b;memset(&a,0xA5,sizeof(a));memset(&b,0xA5,sizeof(b));Text_GenerateFontHalfRowLookupTable(shade?12:1,shade?3:15,shade?4:2);
            int old=reads;FontManager_TryLoadGlyph(&f,ch,&a);
#ifdef SDK_BUILD_VITA
            assert(reads==old); /* Warm glyph requests never read the archive. */
#else
            assert(reads==old+1); /* Negative control retains per-glyph reads. */
#endif
            DecompressGlyph_FromNARC(&f,ch-1,&b);assert(!memcmp(&a,&b,sizeof(a)));
        }
        const unsigned invalid[]={0,9,65535};
        for(unsigned i=0;i<3;++i) {
            TextGlyph a,b;memset(&a,0,sizeof(a));memset(&b,0,sizeof(b));
            FontManager_TryLoadGlyph(&f,invalid[i],&a);
            DecompressGlyph_FromNARC(&f,CHAR_QUESTION-1,&b);assert(!memcmp(&a,&b,sizeof(a)));
        }
        FontManager_SwitchGlyphAccessMode(&f,GLYPH_ACCESS_MODE_IMMEDIATE,HEAP_ID_SYSTEM);
        assert(liveCache==0 && liveHeap==1);
        FontManager_SwitchGlyphAccessMode(&f,GLYPH_ACCESS_MODE_LAZY,HEAP_ID_SYSTEM);
        assert(liveHeap==0);FontManager_FreeGlyphs(&f);assert(!liveHeap && !liveCache);
        failCache=1;FontManager_LoadGlyphs(&f,GLYPH_ACCESS_MODE_LAZY,HEAP_ID_SYSTEM);
        TextGlyph a,b;memset(&a,0,sizeof(a));memset(&b,0,sizeof(b));int old=reads;
        FontManager_TryLoadGlyph(&f,2,&a);assert(reads==old+1);
        DecompressGlyph_FromNARC(&f,1,&b);assert(!memcmp(&a,&b,sizeof(a)));
        FontManager_FreeGlyphs(&f);assert(!liveCache && !liveHeap);failCache=0;
        f.header.numGlyphs=UINT32_MAX;f.glyphSize=64;
        FontManager_LoadGlyphs(&f,GLYPH_ACCESS_MODE_LAZY,HEAP_ID_SYSTEM);
        assert(!liveCache && !liveHeap);FontManager_FreeGlyphs(&f);
    }
#ifdef SDK_BUILD_VITA
    puts("Native font cache: all four glyph shapes match original archive output under changing colors; warm reads eliminated; mode switches, allocation failure and oversized-font fallback pass.");
#else
    puts("Negative control: original lazy path still requires an archive read for every glyph.");
#endif
}
'''

cache_test=r'''
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
static int live,fail;
static void *Allocate(size_t n){if(fail)return NULL;void *p=malloc(n);assert(p);++live;return p;}
static void Release(void *p){if(p){--live;free(p);}}
#define VITANUM_UI_ALLOC Allocate
#define VITANUM_UI_FREE Release
#include "ui_pulse_cache.h"
int main(void) {
    VitanumUiPulseCache c={0};const size_t bytes=480u*272u*4u;
    unsigned char *src=malloc(bytes),*out=malloc(bytes);assert(src && out);
    struct {unsigned owner,pocket,page,focus,quantity;uint16_t error[256];} key={1,2,3,4,5,{0}};
    for(unsigned phase=0;phase<3;++phase) {
        assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),phase,out,bytes));
        for(size_t i=0;i<bytes;++i)src[i]=(unsigned char)(i*17+phase*53);
        VitanumUiPulse_Store(&c,&key,sizeof(key),phase,src,bytes);
    }
    assert(live==3);
    const unsigned phases[]={0,1,2,1,0,1,2,1};
    for(unsigned step=0;step<sizeof(phases)/sizeof(*phases);++step) {
        unsigned phase=phases[step];assert(VitanumUiPulse_Get(&c,&key,sizeof(key),phase,out,bytes));
        for(size_t i=0;i<bytes;++i)assert(out[i]==(unsigned char)(i*17+phase*53));
    }
    key.quantity++;assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),0,out,bytes) && c.valid==0);
    VitanumUiPulse_Store(&c,&key,sizeof(key),0,src,bytes);assert(c.valid==1);
    key.error[250]=123;assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),0,out,bytes) && !c.valid);
    assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),3,out,bytes));
    unsigned char oversized[1025]={0};assert(!VitanumUiPulse_Get(&c,oversized,sizeof(oversized),0,out,bytes));
    assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),0,out,bytes-4));assert(live==0);
    VitanumUiPulse_Release(&c);VitanumUiPulse_Release(&c);assert(live==0);
    fail=1;assert(!VitanumUiPulse_Get(&c,&key,sizeof(key),0,out,bytes));
    VitanumUiPulse_Store(&c,&key,sizeof(key),0,src,bytes);assert(!live && !c.valid);
    fail=0;VitanumUiPulse_Store(&c,&key,sizeof(key),0,src,bytes);
    assert(VitanumUiPulse_Get(&c,&key,sizeof(key),0,out,bytes) && !memcmp(src,out,bytes));
    VitanumUiPulse_Release(&c);assert(!live);free(src);free(out);
    puts("Bag frame cache: pixel-exact complete 480x272 frames across pulse cycles, quantity/error invalidation, bounds, resize, allocation fallback and release pass.");
}
'''

def main():
    original=(ROOT/'engine/src/font_manager.c').read_text()
    text=(ROOT/'engine/src/text.c').read_text()
    decompressor='static u16 sFontHalfRowLookupTable[256],sBgColor,sFgColor,sShadowColor;\n'+function(text,'Text_GenerateFontHalfRowLookupTable')+function(text,'Text_DecompressGlyph')
    header=(ROOT/'engine/include/font_manager.h').read_text()
    types=header[header.index('enum GlyphShape'):header.index('FontManager *FontManager_New')]
    names=['FontManager_LoadGlyphs','FontManager_LoadGlyphImmediate','FontManager_LoadGlyphLazy',
        'FontManager_FreeGlyphs','FontManager_FreeGlyphImmediate','FontManager_FreeGlyphLazy',
        'DecompressGlyph_FromRAM','DecompressGlyph_FromNARC','FontManager_TryLoadGlyph','FontManager_SwitchGlyphAccessMode']
    bodies=[function(original,n) for n in names]
    prototypes='\n'.join(b[:b.index('\n{')]+';' for b in bodies)
    tables='''
static void (*const sLoadGlyphFuncs[])(FontManager *,u32)={FontManager_LoadGlyphImmediate,FontManager_LoadGlyphLazy};
static void (*const sFreeGlyphFuncs[])(FontManager *)={FontManager_FreeGlyphImmediate,FontManager_FreeGlyphLazy};
'''
    with tempfile.TemporaryDirectory(prefix='vitanum-cache-regression-') as td:
        td=Path(td)
        source=prefix+decompressor+types+prototypes+tables+'\n#define malloc cacheAlloc\n#define free cacheFree\n'+''.join(bodies)+'\n#undef malloc\n#undef free\n'+font_test
        (td/'font.c').write_text(source)
        for native in (False,True):
            target=td/('native' if native else 'negative')
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-Wno-switch','-Wno-discarded-qualifiers','-Wno-sign-compare',*(['-DSDK_BUILD_VITA'] if native else []),str(td/'font.c'),'-o',str(target)],check=True)
            subprocess.run([str(target)],check=True)
        (td/'cache.c').write_text(cache_test)
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'runtime/platform'),str(td/'cache.c'),'-o',str(td/'cache')],check=True)
        subprocess.run([str(td/'cache')],check=True)
    bag=(ROOT/'runtime/platform/battle_submenu_view.inc').read_text()
    use=bag[bag.index('void Vitanum_UpdateBattleBagWidescreen'):]
    assert 'Item_LoadName(' not in use and 'Item_LoadDescription(' not in use
    assert 'sBagLastSig' not in use
    assert use.count('subFinishBagFrame(')==2
    assert 'visualKey.errorText' in use and 'visualKey.quantity' in use and 'visualKey.pages' in use
    print('Bag USE_ITEM uses the existing text caches; frame keys include quantities, pages and live error content; both original pixel-renderer exits publish their frames.')

if __name__=='__main__':main()
