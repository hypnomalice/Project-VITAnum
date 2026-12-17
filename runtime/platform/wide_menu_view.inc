/* Native window/sprite presentation only. Original applications own all state,
 * legal actions, animation clocks, moves, ribbons, filters and save data. */
#include "wide_menu.h"
#include "applications/pokemon_summary_screen/main.h"
#include "applications/pokedex/pokedex_graphics.h"
#include "applications/pokedex/pokedex_sort.h"
static VitanumWideMenu sWideMenu;
static uint32_t *sWidePixels,*sWideBackground,*sWideDexFooterCache;
static unsigned sWideBackgroundKey,sWideTick,sWideDexTextRev,sWideDexLabelRev;
static u64 sWideDexFooterHash,sWideDexFrameHash,sWideSummaryFrameHash;
static unsigned sWideDexFooterValid,sWideDexFrameValid,sWideSummaryFrameValid,sWideDexFooterCount;
static VitanumWideTab sWideDexFooterTabs[3];
u64 gVitanumWidePaintTicks,gVitanumWideMaxPaintTicks;u32 gVitanumWidePaintFrames;
static void widePaintEnd(u64 start){u64 ticks=SDL_GetPerformanceCounter()-start;gVitanumWidePaintTicks+=ticks;if(ticks>gVitanumWideMaxPaintTicks)gVitanumWideMaxPaintTicks=ticks;++gVitanumWidePaintFrames;}
static uint32_t sWideScratch[128*80];
static struct {u8 pixels[2048];unsigned width,height;} sWideDexText[9];
static Sprite *sWideDexButtons[3];
static struct {u8 pixels[1280];unsigned width,height,palette;} sWideDexLabels[3];
const VitanumWideMenu *Vitanum_WideMenu(void){return &sWideMenu;}
void Vitanum_WideMenuClear(uintptr_t owner){
 if(owner&&owner!=sWideMenu.owner)return;
 free(sWidePixels);free(sWideBackground);free(sWideDexFooterCache);
 sWidePixels=sWideBackground=sWideDexFooterCache=NULL;
 memset(&sWideMenu,0,sizeof(sWideMenu));memset(sWideDexText,0,sizeof(sWideDexText));memset(sWideDexButtons,0,sizeof(sWideDexButtons));memset(sWideDexLabels,0,sizeof(sWideDexLabels));
 sWideBackgroundKey=0;sWideDexTextRev=sWideDexLabelRev=0;
 sWideDexFooterHash=sWideDexFrameHash=sWideSummaryFrameHash=0;
 sWideDexFooterValid=sWideDexFrameValid=sWideSummaryFrameValid=sWideDexFooterCount=0;
}
static FieldSurface wideBegin(uintptr_t owner,unsigned kind){
 if(sWideMenu.owner!=owner||sWideMenu.kind!=kind){Vitanum_WideMenuClear(0);sWideMenu.owner=owner;sWideMenu.kind=kind;}
 if(!sWidePixels)sWidePixels=malloc(408u*232u*4u);
 if(!sWideBackground)sWideBackground=malloc(408u*232u*4u);
 if(!sWideDexFooterCache)sWideDexFooterCache=malloc(408u*40u*4u);
 sWideMenu.pixels=sWidePixels;
 if(!sWidePixels||!sWideBackground||!sWideDexFooterCache){Vitanum_WideMenuClear(0);return(FieldSurface){0};}
 return(FieldSurface){sWidePixels,408,232,{0,0,408,232}};
}
static unsigned wideBgKey(BgConfig *bg,unsigned salt){
 const u16 *map=Bg_GetTilemapBuffer(bg,BG_LAYER_MAIN_3),*pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
 const u8 *tiles=Bg_GetCharPtr(BG_LAYER_MAIN_3);
 unsigned key=fieldHash(&sWideMenu.custom,sizeof(sWideMenu.custom),salt+1);
 key=fieldHash(pal,512,key);
 if(sWideMenu.kind==2){
  /* Pokedex background repeats column 0 across every row: only hash column 0! */
  if(map){
   u16 col0[24];
   for(int row=0;row<24;++row)col0[row]=map[row*32];
   key=fieldHash(col0,sizeof(col0),key);
   if(tiles){
    for(int row=0;row<24;++row)key=fieldHash(tiles+(col0[row]&1023u)*32u,32u,key);
   }
  }
 }else if(sWideMenu.kind==1 && !sWideMenu.custom){
  /* Non-custom Summary pages blit live GPU main for y=0..191; only footer strip (dsX=248, y=0..15) reads BG3! */
  if(map){
   u16 fTiles[2]={map[31],map[32+31]};
   key=fieldHash(fTiles,sizeof(fTiles),key);
   if(tiles){
    key=fieldHash(tiles+(fTiles[0]&1023u)*32u,32u,key);
    key=fieldHash(tiles+(fTiles[1]&1023u)*32u,32u,key);
   }
  }
 }else{
  if(map){
   key=fieldHash(map,1536,key);
   if(tiles){
    u32 seen[32]={0};
    for(unsigned i=0;i<768;++i){
     unsigned t=map[i]&1023u;
     if(!(seen[t>>5]&(1u<<(t&31u)))){
      seen[t>>5]|=1u<<(t&31u);
      key=fieldHash(tiles+t*32u,32u,key);
     }
    }
   }
  }
 }
 return key;
}
static void wideBackgroundWithKey(FieldSurface dst,BgConfig *bg,unsigned key){
 /* Non-custom Summary pages blit live GPU main over y=0..191 and overwrite y=192..231 in wideSummaryFooter. */
 if(sWideMenu.kind==1 && !sWideMenu.custom){sWideBackgroundKey=key;return;}
 const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
 if(key!=sWideBackgroundKey){
  const u16 *map=Bg_GetTilemapBuffer(bg,BG_LAYER_MAIN_3);
  const u8 *tiles=Bg_GetCharPtr(BG_LAYER_MAIN_3);
  uint32_t pal32[256];
  for(unsigned pi=0;pi<256;++pi)pal32[pi]=rgba15(pal[pi]);
  const uint32_t fallback=pal32[0];
  if (sWideMenu.kind == 2) {
   for (int y = 0; y < 192; ++y) {
    uint32_t color = fallback;
    if (map && tiles) {
     u16 e = map[(unsigned)(y >> 3) * 32u];
     unsigned px = (e & 0x400) ? 7u : 0u, py = (e & 0x800) ? (7u - (unsigned)(y & 7)) : (unsigned)(y & 7);
     unsigned n = (tiles[(e & 1023u) * 32u + py * 4u + (px >> 1)] >> ((px & 1u) << 2)) & 15u;
     if (n) color = pal32[((e >> 12) << 4) | n];
    }
    uint32_t *row = sWideBackground + y * 408;
    for (int x = 0; x < 408; ++x) row[x] = color;
   }
   for (int y = 192; y < 232; ++y)
    memcpy(sWideBackground + y * 408, sWideBackground, 408 * sizeof(*sWideBackground));
  } else if (sWideMenu.kind == 1 && sWideMenu.custom) {
   int sxBase[408], sxSkillHp[408], sxSkillAbility[408];
   const int isInfoOrSkills = (sWideMenu.page == SUMMARY_PAGE_INFO || sWideMenu.page == SUMMARY_PAGE_SKILLS);
   for (int x = 0; x < 408; ++x) {
    int sx;
    if (x < 144) sx = (x < 20) ? 2 : (x < 124) ? (x - 20) : 2;
    else if (isInfoOrSkills && x >= 300 && x < 376) sx = x - 120;
    else sx = 112 + (x & 7);
    sxBase[x] = sx;
    /* Skills HP pill begins at dsX=176 (4px wider left than Attack..Speed); preserve rounded left cap! */
    sxSkillHp[x] = (x >= 296 && x < 376) ? (x - 120) : sx;
    /* Skills Ability name box spans dsX=164..255 cleanly at 1:1 with rounded corners intact. */
    sxSkillAbility[x] = (x >= 284 && x < 376) ? (x - 120) : sx;
   }
   for (int y = 0; y < 192; ++y) {
    const int *sxTab = sxBase;
    if (sWideMenu.page == SUMMARY_PAGE_SKILLS) {
     if (y >= 32 && y < 56) sxTab = sxSkillHp;
     else if (y >= 144 && y < 160) sxTab = sxSkillAbility;
    }
    const unsigned rowOff = (unsigned)(y >> 3) * 32u, ty = (unsigned)(y & 7);
    uint32_t *row = sWideBackground + y * 408;
    if (map && tiles) {
     for (int x = 0; x < 408; ++x) {
      const int sx = sxTab[x];
      const u16 e = map[rowOff + (unsigned)(sx >> 3)];
      const unsigned px = (e & 0x400) ? (7u - (unsigned)(sx & 7)) : (unsigned)(sx & 7);
      const unsigned py = (e & 0x800) ? (7u - ty) : ty;
      const unsigned n = (tiles[(e & 1023u) * 32u + py * 4u + (px >> 1)] >> ((px & 1u) << 2)) & 15u;
      row[x] = n ? pal32[((e >> 12) << 4) | n] : fallback;
     }
    } else {
     for (int x = 0; x < 408; ++x) row[x] = fallback;
    }
   }
  }
  sWideBackgroundKey=key;
 }
 memcpy(dst.pixels,sWideBackground,(sWideMenu.kind==1?192u:232u)*408u*4u);
}
/* Read the live original Sub BG without rendering a hidden full screen. */
static uint32_t wideSubPixel(BgConfig *bg,int layer,int x,int y){
 const u16 *map=Bg_GetTilemapBuffer(bg,layer),*pal=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;const u8 *tiles=Bg_GetCharPtr(layer);
 if(!map||!tiles||x<0||x>=256||y<0||y>=256)return 0;return fieldTile(tiles,pal,map[(y/8)*32+x/8],x&7,y&7);
}
static void wideSummaryFooter(FieldSurface dst,PokemonSummaryScreen *a){
 for(int y=192;y<232;++y){
  int sy=y<196?y-192:y>=228?12+y-228:8;
  uint32_t c=fieldBg(a->bgConfig,BG_LAYER_MAIN_3,248,sy);
  if(c){uint32_t *row=dst.pixels+y*408;for(int x=0;x<408;++x)row[x]=c;}
 }
 for(unsigned i=0;i<sWideMenu.count;++i){const VitanumWideTab *t=&sWideMenu.tabs[i];for(int y=0;y<40;++y){uint32_t *row=dst.pixels+(192+y)*408+t->x;for(int x=0;x<40;++x){uint32_t c=wideSubPixel(a->bgConfig,BG_LAYER_SUB_0,t->sx+x,t->sy+y);if(c)row[x]=c;}}}
}
void Vitanum_WideSummaryFrame(void *ptr,unsigned state,unsigned count,const VitanumWideTab *tabs){
 PokemonSummaryScreen *a=ptr;if(!a||!Vitanum_FieldUIAllowed()){Vitanum_WideMenuClear(0);return;}
 u64 paintStart=SDL_GetPerformanceCounter();FieldSurface dst=wideBegin((uintptr_t)a,1);if(!dst.pixels)return;
 sWideMenu.battleMoves = (a->page == SUMMARY_PAGE_BATTLE_MOVES || a->page == SUMMARY_PAGE_CONTEST_MOVES);
 const int moveDetailOffset = sWideMenu.battleMoves ? Bg_GetXOffset(a->bgConfig, BG_LAYER_MAIN_2) : 136;
 sWideMenu.moveDetailWidth = moveDetailOffset >= 0 && moveDetailOffset < 136 ? 136 - moveDetailOffset : 0;
 sWideMenu.page=a->page;sWideMenu.state=state;sWideMenu.count=count>8?8:count;
 memcpy(sWideMenu.tabs,tabs,sWideMenu.count*sizeof(*tabs));
 sWideMenu.custom=(a->page==SUMMARY_PAGE_INFO||a->page==SUMMARY_PAGE_SKILLS||a->page==SUMMARY_PAGE_MEMO||a->page==SUMMARY_PAGE_EXIT)
     &&(state==0||state==1||state==2||state==15||state==18||state==19);
 unsigned bgKey=wideBgKey(a->bgConfig,(unsigned)a->page+1);
 /* Compute lightweight fingerprint so unchanged Summary frames skip full repaint + GPU upload! */
 u64 fh=14695981039346656037ull;
 fh=fieldHash64(&bgKey,sizeof(bgKey),fh);
 fh=fieldHash64(&sWideMenu.page,sizeof(sWideMenu.page),fh);
 fh=fieldHash64(&sWideMenu.custom,sizeof(sWideMenu.custom),fh);
 fh=fieldHash64(&sWideMenu.count,sizeof(sWideMenu.count),fh);
 fh=fieldHash64(sWideMenu.tabs,sWideMenu.count*sizeof(*tabs),fh);
 fh=fieldHash64((const void *)(uintptr_t)HW_DB_BG_PLTT,512,fh);
 const u16 *subMap=Bg_GetTilemapBuffer(a->bgConfig,BG_LAYER_SUB_0);
 if(subMap)fh=fieldHash64(subMap,2048,fh);
 if(sWideMenu.custom){
  for(unsigned i=0;i<SUMMARY_STATIC_WINDOW_MAX;++i){
   Window *w=&a->staticWindows[i];int vis=fieldWindowVisible(w);
   fh=fieldHash64(&vis,sizeof(vis),fh);
   if(vis&&w->pixels){u32 meta[4]={w->tilemapLeft,w->tilemapTop,w->width,w->height};fh=fieldHash64(meta,sizeof(meta),fh);fh=fieldHash64(w->pixels,w->width*w->height*32u,fh);}
  }
  for(unsigned i=0;a->extraWindows&&i<a->numExtraWindows;++i){
   Window *w=&a->extraWindows[i];int vis=fieldWindowVisible(w);
   fh=fieldHash64(&vis,sizeof(vis),fh);
   if(vis&&w->pixels){u32 meta[4]={w->tilemapLeft,w->tilemapTop,w->width,w->height};fh=fieldHash64(meta,sizeof(meta),fh);fh=fieldHash64(w->pixels,w->width*w->height*32u,fh);}
  }
 }
 if(sWideMenu.revision&&sWideSummaryFrameValid&&fh==sWideSummaryFrameHash){widePaintEnd(paintStart);return;}
 wideBackgroundWithKey(dst,a->bgConfig,bgKey);
 if(sWideMenu.custom){
  for(unsigned i=0;i<SUMMARY_STATIC_WINDOW_MAX;++i){
   Window *w=&a->staticWindows[i];if(!fieldWindowVisible(w))continue;
   int dx=0;
   if(i==SUMMARY_WINDOW_LABEL_CLOSE_WINDOW)dx=96;
   else if(i==SUMMARY_WINDOW_BUTTON_PROMPT)dx=152;
   else if(w->tilemapTop>0){dx=(w->tilemapLeft>=14)?64:20;}
   fieldWindowRegion(dst,w,w->tilemapLeft*8+dx,w->tilemapTop*8,0,0,w->width*8,w->height*8);
  }
  for(unsigned i=0;a->extraWindows && i<a->numExtraWindows;++i){
   Window *w=&a->extraWindows[i];if(!fieldWindowVisible(w))continue;
   int x=w->tilemapLeft*8;
   if(a->page==SUMMARY_PAGE_MEMO)x+=88;
   else if(a->page==SUMMARY_PAGE_INFO||(a->page==SUMMARY_PAGE_SKILLS&&i<=SUMMARY_WINDOW_ABILITY))x+=120;
   else if(a->page==SUMMARY_PAGE_SKILLS)x+=64;
   fieldWindowRegion(dst,w,x,w->tilemapTop*8,0,0,w->width*8,w->height*8);
  }
 }
 wideSummaryFooter(dst,a);
 sWideSummaryFrameHash=fh;sWideSummaryFrameValid=1;
 sWideMenu.revision=++sWideTick;
 widePaintEnd(paintStart);
}
void Vitanum_WideDexText(void *owner,unsigned slot,const void *ptr){
 if(slot>=9)return;const Window *w=ptr;if(!w||!w->pixels||w->width*w->height*32u>2048)return;
 unsigned bytes=w->width*w->height*32u;
 if(sWideDexText[slot].width==w->width&&sWideDexText[slot].height==w->height&&!memcmp(sWideDexText[slot].pixels,w->pixels,bytes))return;
 /* Text is copied before the original temporary window is freed. */
 sWideDexText[slot].width=w->width;sWideDexText[slot].height=w->height;memcpy(sWideDexText[slot].pixels,w->pixels,bytes);
 ++sWideDexTextRev;(void)owner;
}
void Vitanum_WideDexButtons(void **buttons){for(unsigned i=0;i<3;++i)sWideDexButtons[i]=buttons?(Sprite *)buttons[i]:NULL;sWideDexFooterValid=0;sWideDexFrameValid=0;}
void Vitanum_WideDexButtonText(unsigned slot,const void *ptr,unsigned palette){
 const Window *w=ptr;if(slot>=3||!w||!w->pixels||w->width*w->height*32u>1280)return;
 unsigned bytes=w->width*w->height*32u;
 if(sWideDexLabels[slot].width==w->width&&sWideDexLabels[slot].height==w->height&&sWideDexLabels[slot].palette==palette&&!memcmp(sWideDexLabels[slot].pixels,w->pixels,bytes))return;
 sWideDexLabels[slot].width=w->width;sWideDexLabels[slot].height=w->height;sWideDexLabels[slot].palette=palette;memcpy(sWideDexLabels[slot].pixels,w->pixels,bytes);
 ++sWideDexLabelRev;
}
void Vitanum_WideDexLeaveList(void *owner)
{
    if (sWideMenu.kind != 2 || sWideMenu.owner != (uintptr_t)owner) return;
    memset(sWideDexButtons, 0, sizeof(sWideDexButtons));
    memset(sWideDexLabels, 0, sizeof(sWideDexLabels));
    memset(sWideDexText, 0, sizeof(sWideDexText));
    sWideMenu.custom = 0;
    sWideMenu.count = 0;
    sWideMenu.page = 0;
    sWideDexFooterValid = 0;
    sWideDexFrameValid = 0;
}

void Vitanum_WideDexTogglePanel(void)
{
    if (sWideMenu.kind == 2 && !sWideMenu.custom) sWideMenu.page ^= 1u;
}

static u64 wideHashSpriteMeta(const Sprite *sp,u64 h){
 int draw=sp&&sp->draw?1:0;
 h=fieldHash64(&draw,sizeof(draw),h);
 if(!draw)return h;
 const CellAnimationData *data=(const CellAnimationData *)&sp->animData;
 uintptr_t cellPtr=(uintptr_t)data->anim.pCurrentCell;
 u32 img=NNS_G2dGetImageLocation(&sp->imageProxy,sp->vramType);
 u32 pal=NNS_G2dGetImagePaletteLocation(&sp->paletteProxy,sp->vramType);
 u32 meta[9]={
  (u32)sp->position.x,(u32)sp->position.y,(u32)sp->explicitPriority,(u32)sp->explicitPaletteOffset,
  (u32)sp->explicitPalette,(u32)sp->overwriteFlags,(u32)sp->flip,img,pal
 };
 h=fieldHash64(meta,sizeof(meta),h);
 h=fieldHash64(&cellPtr,sizeof(cellPtr),h);
 if(sp->affineOverwriteMode){
  u32 aff[5]={(u32)sp->affineScale.x,(u32)sp->affineScale.y,(u32)sp->affineZRotation,(u32)sp->affineTranslation.x,(u32)sp->affineTranslation.y};
  h=fieldHash64(aff,sizeof(aff),h);
 }
 return h;
}

static void wideDexCard(FieldSurface dst,const Sprite *sp,int x,int y){
 memset(sWideScratch,0,128*32*4u);FieldSurface local={sWideScratch,128,32,{0,0,128,32}};fieldSprite(local,sp,64,16);
 int x0=x<dst.clip.x?dst.clip.x-x:0,x1=x+280>dst.clip.x+dst.clip.w?dst.clip.x+dst.clip.w-x:280;
 int y0=y<dst.clip.y?dst.clip.y-y:0,y1=y+32>dst.clip.y+dst.clip.h?dst.clip.y+dst.clip.h-y:32;
 for(int yy=y0;yy<y1;++yy){uint32_t *row=dst.pixels+(y+yy)*dst.w;const uint32_t *src=sWideScratch+yy*128;
  for(int xx=x0;xx<x1;++xx){int sx=xx<64?xx:xx<216?63:xx-152;uint32_t c=src[sx];if(c>>24)row[x+xx]=c;}}
}
static u64 wideDexFooterKey(void){
 const int native[3]={1,2,0};
 u64 h=14695981039346656037ull;
 h=fieldHash64(&sWideDexLabelRev,sizeof(sWideDexLabelRev),h);
 h=fieldHash64((const void *)(uintptr_t)HW_DB_OBJ_PLTT,512,h);
 for(unsigned i=0;i<3;++i)h=wideHashSpriteMeta(sWideDexButtons[native[i]],h);
 return h;
}
static void wideDexFooter(FieldSurface dst,u64 footerKey){
 if(!sWideDexFooterValid||footerKey!=sWideDexFooterHash){
  memset(sWideDexFooterCache,0,408u*40u*4u);
  const int native[3]={1,2,0},ys[3]={88,152,40},heights[3]={48,80,48},icons[3]={14,54,12};unsigned count=0;
  for(unsigned i=0;i<3;++i)if(sWideDexButtons[native[i]]&&sWideDexButtons[native[i]]->draw)++count;
  sWideDexFooterCount=count;int totalW=count?(int)count*128+((int)count-1)*8:0;int start=(408-totalW)/2;unsigned out=0;const u16 *pal=(const u16 *)(uintptr_t)HW_DB_OBJ_PLTT;
  for(unsigned i=0;i<3;++i){unsigned n=native[i];Sprite *sp=sWideDexButtons[n];if(!sp||!sp->draw)continue;
   int x=start+(int)out*136,h=heights[i];sWideDexFooterTabs[out++]=(VitanumWideTab){48,ys[i],x,192,128,40,1};
   memset(sWideScratch,0,sizeof(sWideScratch));FieldSurface local={sWideScratch,128,80,{0,0,128,80}};fieldSprite(local,sp,48,h/2);
   for(int yy=0;yy<40;++yy){
    int sy=yy<4?yy:yy>=36?h-40+yy:8;
    uint32_t *outRow=sWideDexFooterCache+yy*408+x;
    const uint32_t *srcRow=sWideScratch+sy*128;
    for(int xx=0;xx<128;++xx){int sx=xx<4?xx:xx>=124?xx-32:40;uint32_t c=srcRow[sx];if(c>>24)outRow[xx]=c;}
   }
   /* Native icons retain their real 24x24 pixels, independent of button height. */
   for(int yy=0;yy<24;++yy){
    uint32_t *outRow=sWideDexFooterCache+(8+yy)*408+x+96;
    const uint32_t *srcRow=sWideScratch+(icons[i]+yy)*128+68;
    for(int xx=0;xx<24;++xx){uint32_t c=srcRow[xx];if(c>>24)outRow[xx]=c;}
   }
   unsigned w=sWideDexLabels[n].width,hh=sWideDexLabels[n].height,bank=sWideDexLabels[n].palette;
   if(bank<16){
    uint32_t pal32[16];for(unsigned pi=1;pi<16;++pi)pal32[pi]=rgba15(pal[bank*16+pi]);
    for(unsigned yy=0;yy<hh*8&&yy<32;++yy){
     uint32_t *outRow=sWideDexFooterCache+(4+yy)*408+x+8;
     for(unsigned xx=0;xx<w*8&&xx<80;++xx){unsigned p=tiled(sWideDexLabels[n].pixels,w,xx,yy);if(p)outRow[xx]=pal32[p];}
    }
   }
  }
  sWideDexFooterHash=footerKey;sWideDexFooterValid=1;
 }
 sWideMenu.count=sWideDexFooterCount;
 memcpy(sWideMenu.tabs,sWideDexFooterTabs,sWideDexFooterCount*sizeof(VitanumWideTab));
 /* Composite cached 408x40 footer over background strip y=192..231! */
 for(int yy=0;yy<40;++yy){
  const uint32_t *srcRow=sWideDexFooterCache+yy*408;
  uint32_t *dstRow=dst.pixels+(192+yy)*408;
  for(int xx=0;xx<408;++xx){uint32_t c=srcRow[xx];if(c>>24)dstRow[xx]=c;}
 }
}
void Vitanum_WideDexFrame(void *ptr,void *sortPtr,void **cardPtr,void **ballPtr,void *arrowPtr,unsigned base){
 u64 paintStart=SDL_GetPerformanceCounter();PokedexGraphicData *g=ptr;PokedexSortData *sort=sortPtr;if(!g||!Vitanum_FieldUIAllowed()){Vitanum_WideMenuClear(0);return;}
 /* First entry text/buttons may precede the first Main graphics update. */
 if(sWideMenu.owner!=(uintptr_t)g||sWideMenu.kind!=2){
  u8 textCopy[sizeof(sWideDexText)];memcpy(textCopy,sWideDexText,sizeof(textCopy));Sprite *buttons[3];memcpy(buttons,sWideDexButtons,sizeof(buttons));u8 labelCopy[sizeof(sWideDexLabels)];memcpy(labelCopy,sWideDexLabels,sizeof(labelCopy));
  unsigned tRev=sWideDexTextRev,lRev=sWideDexLabelRev;
  FieldSurface first=wideBegin((uintptr_t)g,2);if(!first.pixels)return;
  memcpy(sWideDexText,textCopy,sizeof(sWideDexText));memcpy(sWideDexButtons,buttons,sizeof(sWideDexButtons));memcpy(sWideDexLabels,labelCopy,sizeof(sWideDexLabels));
  sWideDexTextRev=tRev;sWideDexLabelRev=lRev;
 }
 FieldSurface dst=wideBegin((uintptr_t)g,2);if(!dst.pixels)return;sWideMenu.custom=1;sWideMenu.page=0;
 Sprite **cards=(Sprite **)cardPtr,**balls=(Sprite **)ballPtr;
 Sprite *arrow=arrowPtr;
 unsigned bgKey=wideBgKey(g->bgConfig,10);
 u64 footerKey=wideDexFooterKey();
 /* Lightweight frame fingerprint: skips ALL 378KB copies, sprite rasters, and GPU uploads when unchanged! */
 u64 fh=14695981039346656037ull;
 fh=fieldHash64(&bgKey,sizeof(bgKey),fh);
 fh=fieldHash64(&footerKey,sizeof(footerKey),fh);
 fh=fieldHash64(&sWideDexTextRev,sizeof(sWideDexTextRev),fh);
 fh=fieldHash64((const void *)(uintptr_t)HW_OBJ_PLTT,512,fh);
 for(unsigned i=0;i<9;++i){fh=wideHashSpriteMeta(cards[i],fh);fh=wideHashSpriteMeta(balls[i],fh);}
 fh=wideHashSpriteMeta(arrow,fh);
 if(sWideMenu.revision&&sWideDexFrameValid&&fh==sWideDexFrameHash){
  sWideMenu.count=sWideDexFooterCount;
  memcpy(sWideMenu.tabs,sWideDexFooterTabs,sWideDexFooterCount*sizeof(VitanumWideTab));
  widePaintEnd(paintStart);return;
 }
 wideBackgroundWithKey(dst,g->bgConfig,bgKey);
 unsigned order[9];for(unsigned i=0;i<9;++i)order[i]=i;
 for(unsigned i=0;i<9;++i)for(unsigned j=i+1;j<9;++j)if(Sprite_GetPriority(cards[order[i]])<Sprite_GetPriority(cards[order[j]])){unsigned n=order[i];order[i]=order[j];order[j]=n;}
 FieldSurface list=dst;list.clip=(FieldRect){104,16,292,132};const u16 *pal=(const u16 *)(uintptr_t)HW_OBJ_PLTT;
 for(unsigned n=0;n<9;++n){unsigned slot=order[n];Sprite *sp=cards[slot];if(!sp||!sp->draw)continue;int x=sp->position.x/4096-64,y=sp->position.y/4096-16;wideDexCard(list,sp,x,y);
  const unsigned width=sWideDexText[slot].width,height=sWideDexText[slot].height;unsigned bank=sp->explicitPaletteOffset;if(bank>=16)bank=0;
  if(width&&height){
   const uint32_t c2=rgba15(pal[bank*16+2]),c3=rgba15(pal[bank*16+3]);
   for(unsigned yy=0;yy<height*8&&yy<16;++yy){
    int dy=y+8+(int)yy;if(dy<list.clip.y||dy>=list.clip.y+list.clip.h)continue;
    uint32_t *dstRow=list.pixels+dy*list.w;
    for(unsigned xx=22;xx<width*8;++xx){
     unsigned p=tiled(sWideDexText[slot].pixels,width,xx,yy);if(p!=2&&p!=3)continue;
     int dx=x+(int)xx+(xx>=49?76:0);
     if(dx>=list.clip.x&&dx<list.clip.x+list.clip.w)dstRow[dx]=(p==2)?c2:c3;
    }
   }
  }
  if(balls[slot])fieldSprite(list,balls[slot],balls[slot]->position.x/4096.0f,balls[slot]->position.y/4096.0f);
 }
 if(arrow)fieldSprite(dst,arrow,arrow->position.x/4096.0f+146,arrow->position.y/4096.0f);
 wideDexFooter(dst,footerKey);
 sWideDexFrameHash=fh;sWideDexFrameValid=1;
 sWideMenu.revision=++sWideTick;
 widePaintEnd(paintStart);(void)sort;(void)base;
}
