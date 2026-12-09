"""Exercise actual item-parameter cache and native attribute getters."""
from pathlib import Path
import re,subprocess,tempfile,struct,json
from check_font_bag_cache import function
ROOT=Path(__file__).resolve().parents[1]
prefix=r'''
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <stdatomic.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;
typedef int8_t s8;typedef int32_t s32;
#define ALIGN_4 __attribute__((aligned(4)))
enum HeapID { HEAP_ID_SYSTEM=0 };
enum { FALSE=0,TRUE=1,ITEM_NONE=0,NUM_ITEMS=5,NARC_INDEX_ITEMTOOL__ITEMDATA__PL_ITEM_DATA=0,FS_SEEK_SET=0 };
'''
mock=r'''
typedef struct {u16 dataID;} ItemArchiveIDs;
static const ItemArchiveIDs sItemArchiveIDs[]={{0},{1},{2},{2},{4},{3}};
typedef struct {unsigned char bytes[1024];u32 pos,len;} FSFile;
typedef struct {FSFile file;u32 fatbStart,fimgStart;u16 numFiles;} NARC;
static NARC fixture;
static ItemData original[5];
static int opens,closes,reads,fallbacks,live,failAlloc,shortRead;
static void *NativeAlloc(size_t bytes){if(failAlloc)return NULL;void *p=malloc(bytes);assert(p);++live;return p;}
static void NativeFree(void *p){if(p){assert(live>0);--live;free(p);}}
static NARC *NARC_ctor(unsigned id,unsigned heap){(void)id;(void)heap;++opens;return &fixture;}
static void NARC_dtor(NARC *p){assert(p==&fixture);++closes;}
static u32 FS_GetLength(FSFile *f){return f->len;}
static int FS_SeekFile(FSFile *f,u32 off,int whence){assert(whence==FS_SEEK_SET);if(off>f->len)return 0;f->pos=off;return 1;}
static s32 FS_ReadFile(FSFile *f,void *out,u32 bytes){
    ++reads;if(f->pos+bytes>f->len)return -1;
    u32 count=(shortRead==reads)?bytes-1:bytes;memcpy(out,f->bytes+f->pos,count);f->pos+=count;return count;
}
static void *Item_Load(u16 item,int type,unsigned heap){
    (void)type;(void)heap;++fallbacks;u16 index=item<=NUM_ITEMS?item:ITEM_NONE;
    ItemData *p=malloc(sizeof(*p));assert(p);*p=original[sItemArchiveIDs[index].dataID];return p;
}
static void Heap_FreeExplicit(unsigned heap,void *p){(void)heap;free(p);}
'''
test=r'''
static void reset(void){
    if(sVitaItemParamCache)NativeFree(sVitaItemParamCache);
    sVitaItemParamCache=NULL;sVitaItemParamCount=0;atomic_store(&sVitaItemParamState,0);
    assert(!live);memset(&fixture,0,sizeof(fixture));fixture.fatbStart=16;fixture.fimgStart=128;fixture.numFiles=5;
    fixture.file.len=136+sizeof(original);opens=closes=reads=fallbacks=failAlloc=shortRead=0;
    for(unsigned i=0;i<5;++i){
        unsigned char *b=(unsigned char *)&original[i];for(unsigned j=0;j<sizeof(ItemData);++j)b[j]=(unsigned char)(i*47+j*13);
        u32 span[2]={i*sizeof(ItemData),i*sizeof(ItemData)+offsetof(ItemData,partyUseParam)+sizeof(ItemPartyParam)};
        memcpy(fixture.file.bytes+28+i*8,span,sizeof(span));memcpy(fixture.file.bytes+136+i*sizeof(ItemData),&original[i],sizeof(ItemData));
    }
}
int main(void){
    assert(sizeof(ItemData)==36);assert(offsetof(ItemData,partyUseParam)+sizeof(ItemPartyParam)==34);
    reset();
    for(unsigned id=0;id<=NUM_ITEMS+1;++id)for(int param=0;param<=ITEM_PARAM_FRIENDSHIP_HIGH;++param){
        unsigned index=id<=NUM_ITEMS?id:ITEM_NONE;
        assert(Item_LoadParam(id,param,HEAP_ID_SYSTEM)==Item_Get(&original[sItemArchiveIDs[index].dataID],param));
    }
    assert(Item_LoadParam(UINT16_MAX,ITEM_PARAM_PRICE,0)==Item_Get(&original[0],ITEM_PARAM_PRICE));
    assert(opens==1 && closes==1 && reads==2 && fallbacks==0 && live==1);
    for(int i=0;i<10000;++i)(void)Item_LoadParam(i%6,ITEM_PARAM_FIELD_POCKET,0);
    assert(opens==1 && reads==2 && !fallbacks);
    ItemData *copy=Item_Load(1,0,0);copy->price^=65535;Heap_FreeExplicit(0,copy);
    assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price);
    reset();failAlloc=1;assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price);
    assert(atomic_load(&sVitaItemParamState)==3 && !live && fallbacks==1);
    (void)Item_LoadParam(2,ITEM_PARAM_PRICE,0);assert(opens==1 && fallbacks==2);
    reset();u32 bad=4;memcpy(fixture.file.bytes+28,&bad,4);
    assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price && !live && fallbacks==1);
    reset();shortRead=2;assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price && !live && fallbacks==1);
    reset();fixture.file.len=10;assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price && !live && fallbacks==1);
    reset();atomic_store(&sVitaItemParamState,1);assert(Item_LoadParam(1,ITEM_PARAM_PRICE,0)==original[1].price);
    assert(!opens && fallbacks==1 && !live); /* Concurrent initialization never spins/waits. */
    reset();
    puts("Item cache: every native attribute matches the original getter, aliases/invalid IDs normalize, 10,000 warm queries need no I/O; allocation failure, layout/bounds/short reads and in-progress initialization fall back safely.");
}
'''
def main():
    source=(ROOT/'engine/src/item.c').read_text()
    header=(ROOT/'engine/include/item.h').read_text()
    types=header[header.index('typedef struct ItemPartyParam'):header.index('enum ItemFileType')]
    params=header[header.index('enum ItemDataParam'):];params=params[:params.index('\n};')+3]
    get=function(source,'Item_Get');party=function(source,'ItemPartyParam_Get')
    helper=function(source,'VitaItem_InitParamCache');load=function(source,'Item_LoadParam')
    variables=source[source.index('static ItemData *sVitaItemParamCache;'):source.index('static void VitaItem_InitParamCache')]
    declarations='s32 Item_Get(ItemData *,enum ItemDataParam);\nstatic s32 ItemPartyParam_Get(ItemPartyParam *,enum ItemDataParam);\n'
    c=prefix+types+params+mock+declarations+party+get+variables+'\n#define malloc NativeAlloc\n#define free NativeFree\n'+helper+'\n#undef malloc\n#undef free\n'+load+test
    with tempfile.TemporaryDirectory(prefix='vitanum-item-cache-') as td:
        p=Path(td);(p/'check.c').write_text(c)
        subprocess.run(['cc','-std=c11','-DSDK_BUILD_VITA','-O2','-Wall','-Wextra','-Werror','-Wno-switch','-Wno-sign-compare',str(p/'check.c'),'-o',str(p/'check')],check=True)
        subprocess.run([str(p/'check')],check=True)
    archive=ROOT/'local-data/vita3k-swap-20261208/pref/ux0/data/VITAnum/assets/itemtool/itemdata/pl_item_data.narc'
    if archive.exists():
        b=archive.read_bytes();offset=16;chunks={}
        while offset<len(b):
            magic,size=struct.unpack_from('<4sI',b,offset);assert size>=8;chunks[magic]=offset;offset+=size
        fat=chunks[b'BTAF'];count=struct.unpack_from('<H',b,fat+8)[0];data=chunks[b'GMIF']+8
        assert data+count*36<=len(b)
        for i in range(count):
            start,end=struct.unpack_from('<II',b,fat+12+8*i);assert start==i*36 and start+34<=end<=(i+1)*36
        print('Supported local archive confirms validated layout:',count,'records,',count*36,'bytes, 34-byte payload and 36-byte stride.')

if __name__=='__main__':main()
