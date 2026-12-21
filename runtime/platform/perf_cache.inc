#include <stdlib.h>
/* Cache only immutable ROM text and decoded graphics. Native windows/palettes,
 * sprites, callbacks and animation clocks remain live. Failure retains loaders. */
typedef struct {int bank,id;unsigned used,len;charcode_t *chars;} PerfTextEntry;
static PerfTextEntry sPerfTexts[32];static unsigned sPerfTextTick;
static String *perfMessage(int bank,int id,int heap){
 unsigned oldest=0;for(unsigned i=0;i<32;++i){PerfTextEntry *e=&sPerfTexts[i];
  if(e->chars&&e->bank==bank&&e->id==id){String *s=String_Init(e->len+1,heap);if(s){String_CopyChars(s,e->chars);e->used=++sPerfTextTick;}return s;}
  if(sPerfTexts[i].used<sPerfTexts[oldest].used)oldest=i;
 }
 MessageLoader *loader=MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND,NARC_INDEX_MSGDATA__PL_MSG,bank,heap);
 if(!loader)return NULL;String *s=MessageLoader_GetNewString(loader,id);MessageLoader_Free(loader);
 if(s){unsigned n=String_Length(s);if(n<=511){charcode_t *copy=malloc((n+1)*sizeof(charcode_t));if(copy){memcpy(copy,String_GetData(s),n*sizeof(charcode_t));copy[n]=CHAR_EOS;PerfTextEntry *e=&sPerfTexts[oldest];free(e->chars);*e=(PerfTextEntry){bank,id,++sPerfTextTick,n,copy};}}}return s;
}
typedef struct {const u8 *data;u32 size;void *temporary;} PerfGraphic;
typedef struct {int narc,member,palette,compressed;u8 *data;u32 size;unsigned used;} PerfGraphicEntry;
static PerfGraphicEntry sPerfGraphics[24];static unsigned sPerfGraphicTick;static u32 sPerfGraphicBytes;
static PerfGraphic perfGraphic(int narc,int member,int palette,int compressed,int heap){
 unsigned oldest=0;for(unsigned i=0;i<24;++i){PerfGraphicEntry *e=&sPerfGraphics[i];
  if(e->data&&e->narc==narc&&e->member==member&&e->palette==palette&&e->compressed==compressed){e->used=++sPerfGraphicTick;return (PerfGraphic){e->data,e->size,NULL};}
  if(sPerfGraphics[i].used<sPerfGraphics[oldest].used)oldest=i;
 }
 void *allocation=NULL;const u8 *data=NULL;u32 size=0;
 if(palette){NNSG2dPaletteData *p=NULL;allocation=Graphics_GetPlttData(narc,member,&p,heap);if(p){data=p->pRawData;size=p->szByte;}}
 else{NNSG2dCharacterData *p=NULL;allocation=Graphics_GetCharData(narc,member,compressed,&p,heap);if(p){data=p->pRawData;size=p->szByte;}}
 PerfGraphicEntry *e=&sPerfGraphics[oldest];
 if(data&&size&&size<=256u*1024u&&sPerfGraphicBytes-e->size+size<=1024u*1024u){u8 *copy=malloc(size);if(copy){memcpy(copy,data,size);free(e->data);sPerfGraphicBytes=sPerfGraphicBytes-e->size+size;*e=(PerfGraphicEntry){narc,member,palette,compressed,copy,size,++sPerfGraphicTick};if(allocation)Heap_Free(allocation);return (PerfGraphic){copy,size,NULL};}}
 return (PerfGraphic){data,size,allocation};
}
static void perfGraphicRelease(PerfGraphic g){if(g.temporary)Heap_Free(g.temporary);}
