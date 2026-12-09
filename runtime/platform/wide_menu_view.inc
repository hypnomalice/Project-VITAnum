/* Native window/sprite presentation only. Original applications own all state,
 * legal actions, animation clocks, moves, ribbons, filters and save data. */
#include "wide_menu.h"
#include "applications/pokemon_summary_screen/main.h"
#include "applications/pokedex/pokedex_graphics.h"
#include "applications/pokedex/pokedex_sort.h"
static VitanumWideMenu sWideMenu;
static uint32_t *sWidePixels,*sWideBackground,*sWidePrevious;
static unsigned sWideBackgroundKey,sWideTick;
u64 gVitanumWidePaintTicks,gVitanumWideMaxPaintTicks;u32 gVitanumWidePaintFrames;
static void widePaintEnd(u64 start){u64 ticks=SDL_GetPerformanceCounter()-start;gVitanumWidePaintTicks+=ticks;if(ticks>gVitanumWideMaxPaintTicks)gVitanumWideMaxPaintTicks=ticks;++gVitanumWidePaintFrames;}
static uint32_t sWideScratch[128*80];
static struct {u8 pixels[2048];unsigned width,height;} sWideDexText[9];
static Sprite *sWideDexButtons[3];
static struct {u8 pixels[1280];unsigned width,height,palette;} sWideDexLabels[3];
const VitanumWideMenu *Vitanum_WideMenu(void){return &sWideMenu;}
void Vitanum_WideMenuClear(uintptr_t owner){
 if(owner&&owner!=sWideMenu.owner)return;
 free(sWidePixels);free(sWideBackground);free(sWidePrevious);sWidePixels=sWideBackground=sWidePrevious=NULL;
 memset(&sWideMenu,0,sizeof(sWideMenu));memset(sWideDexText,0,sizeof(sWideDexText));memset(sWideDexButtons,0,sizeof(sWideDexButtons));memset(sWideDexLabels,0,sizeof(sWideDexLabels));sWideBackgroundKey=0;
}
static FieldSurface wideBegin(uintptr_t owner,unsigned kind){
 if(sWideMenu.owner!=owner||sWideMenu.kind!=kind){Vitanum_WideMenuClear(0);sWideMenu.owner=owner;sWideMenu.kind=kind;}
 if(!sWidePixels)sWidePixels=malloc(408u*232u*4u);
 if(!sWideBackground)sWideBackground=malloc(408u*232u*4u);
 if(!sWidePrevious)sWidePrevious=calloc(408u*232u,4u);
 sWideMenu.pixels=sWidePixels;
 if(!sWidePixels||!sWideBackground||!sWidePrevious){Vitanum_WideMenuClear(0);return(FieldSurface){0};}
 return(FieldSurface){sWidePixels,408,232,{0,0,408,232}};
}
static void widePublish(void){if(!sWideMenu.revision||memcmp(sWidePixels,sWidePrevious,408u*232u*4u)){memcpy(sWidePrevious,sWidePixels,408u*232u*4u);sWideMenu.revision=++sWideTick;}}
static void wideBackground(FieldSurface dst,BgConfig *bg,unsigned salt){
 const u16 *map=Bg_GetTilemapBuffer(bg,BG_LAYER_MAIN_3),*pal=(const u16 *)(uintptr_t)HW_BG_PLTT;const u8 *tiles=Bg_GetCharPtr(BG_LAYER_MAIN_3);
 unsigned key=fieldHash(&sWideMenu.custom,sizeof(sWideMenu.custom),salt+1);key=fieldHash(pal,512,key);if(map)key=fieldHash(map,2048,key);if(tiles)key=fieldHash(tiles,32768,key);
 if(key!=sWideBackgroundKey){
  for(int y=0;y<232;++y)for(int x=0;x<408;++x){int sy=y<192?y:0,sx=sWideMenu.kind==1?(sWideMenu.custom?(x<104?x:x>=332?x-152:112+(x&7)):(x<76?0:x>=332?255:x-76)):0;
   uint32_t c=fieldBg(bg,BG_LAYER_MAIN_3,sx,sy);sWideBackground[y*408+x]=c?c:rgba15(pal[0]);
  }sWideBackgroundKey=key;
 }memcpy(dst.pixels,sWideBackground,408u*232u*4u);
}
/* Read the live original Sub BG without rendering a hidden full screen. */
static uint32_t wideSubPixel(BgConfig *bg,int layer,int x,int y){
 const u16 *map=Bg_GetTilemapBuffer(bg,layer),*pal=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;const u8 *tiles=Bg_GetCharPtr(layer);
 if(!map||!tiles||x<0||x>=256||y<0||y>=256)return 0;return fieldTile(tiles,pal,map[(y/8)*32+x/8],x&7,y&7);
}
static void wideSummaryFooter(FieldSurface dst,PokemonSummaryScreen *a){
 for(int y=192;y<232;++y)for(int x=0;x<408;++x){int sy=y<196?y-192:y>=228?12+y-228:8;uint32_t c=fieldBg(a->bgConfig,BG_LAYER_MAIN_3,248,sy);if(c)dst.pixels[y*408+x]=c;}
 for(unsigned i=0;i<sWideMenu.count;++i){const VitanumWideTab *t=&sWideMenu.tabs[i];for(int y=0;y<40;++y)for(int x=0;x<40;++x){uint32_t c=wideSubPixel(a->bgConfig,BG_LAYER_SUB_0,t->sx+x,t->sy+y);if(c)dst.pixels[(192+y)*408+t->x+x]=c;}}
}
void Vitanum_WideSummaryFrame(void *ptr,unsigned state,unsigned count,const VitanumWideTab *tabs){
 PokemonSummaryScreen *a=ptr;if(!a||!Vitanum_FieldUIAllowed()){Vitanum_WideMenuClear(0);return;}
 u64 paintStart=SDL_GetPerformanceCounter();FieldSurface dst=wideBegin((uintptr_t)a,1);if(!dst.pixels)return;
 sWideMenu.page=a->page;sWideMenu.state=state;sWideMenu.count=count>8?8:count;
 memcpy(sWideMenu.tabs,tabs,sWideMenu.count*sizeof(*tabs));
 sWideMenu.custom=(a->page==SUMMARY_PAGE_INFO||a->page==SUMMARY_PAGE_SKILLS||a->page==SUMMARY_PAGE_MEMO||a->page==SUMMARY_PAGE_EXIT)&&(state==2||state==15);
 wideBackground(dst,a->bgConfig,(unsigned)a->page+1);
 if(sWideMenu.custom){
  for(unsigned i=0;i<SUMMARY_STATIC_WINDOW_MAX;++i){Window *w=&a->staticWindows[i];if(fieldWindowVisible(w))fieldWindowRegion(dst,w,w->tilemapLeft*8+(i==SUMMARY_WINDOW_LABEL_CLOSE_WINDOW?76:0),w->tilemapTop*8,0,0,w->width*8,w->height*8);}
  for(unsigned i=0;i<a->numExtraWindows;++i){Window *w=&a->extraWindows[i];if(!fieldWindowVisible(w))continue;
   int x=w->tilemapLeft*8;if(a->page==SUMMARY_PAGE_MEMO)x+=76;else if(a->page==SUMMARY_PAGE_INFO||(a->page==SUMMARY_PAGE_SKILLS&&i<=SUMMARY_WINDOW_ABILITY))x+=152;
   fieldWindowRegion(dst,w,x,w->tilemapTop*8,0,0,w->width*8,w->height*8);
  }
 }
 wideSummaryFooter(dst,a);widePublish();widePaintEnd(paintStart);
}
void Vitanum_WideDexText(void *owner,unsigned slot,const void *ptr){
 if(slot>=9)return;const Window *w=ptr;if(!w||!w->pixels||w->width*w->height*32u>2048)return;
 /* Text is copied before the original temporary window is freed. */
 sWideDexText[slot].width=w->width;sWideDexText[slot].height=w->height;memcpy(sWideDexText[slot].pixels,w->pixels,w->width*w->height*32u);(void)owner;
}
void Vitanum_WideDexButtons(void **buttons){for(unsigned i=0;i<3;++i)sWideDexButtons[i]=buttons?(Sprite *)buttons[i]:NULL;}
void Vitanum_WideDexButtonText(unsigned slot,const void *ptr,unsigned palette){const Window *w=ptr;if(slot>=3||!w||!w->pixels||w->width*w->height*32u>1280)return;sWideDexLabels[slot].width=w->width;sWideDexLabels[slot].height=w->height;sWideDexLabels[slot].palette=palette;memcpy(sWideDexLabels[slot].pixels,w->pixels,w->width*w->height*32u);}
static void wideDexCard(FieldSurface dst,const Sprite *sp,int x,int y){
 memset(sWideScratch,0,128*32*4u);FieldSurface local={sWideScratch,128,32,{0,0,128,32}};fieldSprite(local,sp,64,16);
 int x0=x<dst.clip.x?dst.clip.x-x:0,x1=x+280>dst.clip.x+dst.clip.w?dst.clip.x+dst.clip.w-x:280;
 int y0=y<dst.clip.y?dst.clip.y-y:0,y1=y+32>dst.clip.y+dst.clip.h?dst.clip.y+dst.clip.h-y:32;
 for(int yy=y0;yy<y1;++yy){uint32_t *row=dst.pixels+(y+yy)*dst.w;const uint32_t *src=sWideScratch+yy*128;
  for(int xx=x0;xx<x1;++xx){int sx=xx<64?xx:xx<216?63:xx-152;uint32_t c=src[sx];if(c>>24)row[x+xx]=c;}}
}
static void wideDexFooter(FieldSurface dst){
 const int native[3]={1,2,0},ys[3]={88,152,40},heights[3]={48,80,48},icons[3]={14,54,12};unsigned count=0;
 for(unsigned i=0;i<3;++i)if(sWideDexButtons[native[i]]&&sWideDexButtons[native[i]]->draw)++count;
 sWideMenu.count=count;int start=(408-(int)count*136)/2;unsigned out=0;const u16 *pal=(const u16 *)(uintptr_t)HW_DB_OBJ_PLTT;
 for(unsigned i=0;i<3;++i){unsigned n=native[i];Sprite *sp=sWideDexButtons[n];if(!sp||!sp->draw)continue;
  int x=start+(int)out*136,h=heights[i];sWideMenu.tabs[out++]=(VitanumWideTab){48,ys[i],x,192,128,40,1};
  memset(sWideScratch,0,sizeof(sWideScratch));FieldSurface local={sWideScratch,128,80,{0,0,128,80}};fieldSprite(local,sp,48,h/2);
  for(int yy=0;yy<40;++yy)for(int xx=0;xx<128;++xx){int sx=xx<4?xx:xx>=124?xx-32:40,sy=yy<4?yy:yy>=36?h-40+yy:8;uint32_t c=sWideScratch[sy*128+sx];if(c>>24)dst.pixels[(192+yy)*408+x+xx]=c;}
  /* Native icons retain their real 24x24 pixels, independent of button height. */
  for(int yy=0;yy<24;++yy)for(int xx=0;xx<24;++xx){uint32_t c=sWideScratch[(icons[i]+yy)*128+68+xx];if(c>>24)dst.pixels[(200+yy)*408+x+96+xx]=c;}
  unsigned w=sWideDexLabels[n].width,hh=sWideDexLabels[n].height,bank=sWideDexLabels[n].palette;
  if(bank<16)for(unsigned yy=0;yy<hh*8&&yy<32;++yy)for(unsigned xx=0;xx<w*8&&xx<80;++xx){unsigned p=tiled(sWideDexLabels[n].pixels,w,xx,yy);if(p)dst.pixels[(196+yy)*408+x+8+xx]=rgba15(pal[bank*16+p]);}
 }
}
void Vitanum_WideDexFrame(void *ptr,void *sortPtr,void **cardPtr,void **ballPtr,void *arrowPtr,unsigned base){
 u64 paintStart=SDL_GetPerformanceCounter();PokedexGraphicData *g=ptr;PokedexSortData *sort=sortPtr;if(!g||!Vitanum_FieldUIAllowed()){Vitanum_WideMenuClear(0);return;}
 /* First entry text/buttons may precede the first Main graphics update. */
 if(sWideMenu.owner!=(uintptr_t)g||sWideMenu.kind!=2){
  u8 textCopy[sizeof(sWideDexText)];memcpy(textCopy,sWideDexText,sizeof(textCopy));Sprite *buttons[3];memcpy(buttons,sWideDexButtons,sizeof(buttons));u8 labelCopy[sizeof(sWideDexLabels)];memcpy(labelCopy,sWideDexLabels,sizeof(labelCopy));
  FieldSurface first=wideBegin((uintptr_t)g,2);if(!first.pixels)return;memcpy(sWideDexText,textCopy,sizeof(textCopy));memcpy(sWideDexButtons,buttons,sizeof(buttons));memcpy(sWideDexLabels,labelCopy,sizeof(labelCopy));
 }
 FieldSurface dst=wideBegin((uintptr_t)g,2);if(!dst.pixels)return;sWideMenu.custom=1;sWideMenu.count=3;
 wideBackground(dst,g->bgConfig,10);
 Sprite **cards=(Sprite **)cardPtr,**balls=(Sprite **)ballPtr;unsigned order[9];for(unsigned i=0;i<9;++i)order[i]=i;
 for(unsigned i=0;i<9;++i)for(unsigned j=i+1;j<9;++j)if(Sprite_GetPriority(cards[order[i]])<Sprite_GetPriority(cards[order[j]])){unsigned n=order[i];order[i]=order[j];order[j]=n;}
 FieldSurface list=dst;list.clip=(FieldRect){104,16,292,132};const u16 *pal=(const u16 *)(uintptr_t)HW_OBJ_PLTT;
 for(unsigned n=0;n<9;++n){unsigned slot=order[n];Sprite *sp=cards[slot];if(!sp||!sp->draw)continue;int x=sp->position.x/4096-64,y=sp->position.y/4096-16;wideDexCard(list,sp,x,y);
  const unsigned width=sWideDexText[slot].width,height=sWideDexText[slot].height;unsigned bank=sp->explicitPaletteOffset;if(bank>=16)bank=0;
  if(width&&height)for(unsigned yy=0;yy<height*8&&yy<16;++yy)for(unsigned xx=22;xx<width*8;++xx){unsigned p=tiled(sWideDexText[slot].pixels,width,xx,yy);if(p!=2&&p!=3)continue;int dx=x+(int)xx+(xx>=49?76:0);fieldPut(list,dx,y+8+(int)yy,rgba15(pal[bank*16+p]),255);}
  if(balls[slot])fieldSprite(list,balls[slot],balls[slot]->position.x/4096.0f,balls[slot]->position.y/4096.0f);
 }
 Sprite *arrow=arrowPtr;if(arrow)fieldSprite(dst,arrow,arrow->position.x/4096.0f+152,arrow->position.y/4096.0f);
 wideDexFooter(dst);
 widePublish();widePaintEnd(paintStart);(void)sort;(void)base;
}
