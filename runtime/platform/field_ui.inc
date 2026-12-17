/* Widescreen field presentation driven by the ORIGINAL live applications.
 * Never advances an animation, runs an item callback or changes a save here. */
#include "field_ui.h"
#include "field_ui_math.h"
#include "applications/party_menu/defs.h"
#include "applications/bag/defs.h"
#include "applications/bag/application.h"
#include "list_menu.h"
#include "sprite.h"
#include "bag_controls.h"
#include <stdlib.h>
#include <math.h>

typedef struct {uint32_t *pixels;int w,h;FieldRect clip;} FieldSurface;
static struct {
    uint32_t *pixels,*backdrop,*scratch,*previous;
    uintptr_t owner;
    unsigned kind,active,revision,backKey,previousValid;
    int contact,tap,x,y;
} sFieldUI;
int Vitanum_FieldUIActive(void){return sFieldUI.active&&sFieldUI.pixels!=NULL;}
int Vitanum_FieldUIKind(void){return Vitanum_FieldUIActive()?(int)sFieldUI.kind:0;}
u64 gVitanumFieldPaintTicks,gVitanumFieldMaxPaintTicks;
u32 gVitanumFieldPaintFrames,gVitanumFieldTextureChanges;
typedef struct {uint32_t *pixels,fg,shadow;unsigned width,height,count,used;int wrap;charcode_t text[160];} FieldTextCache;
static FieldTextCache sFieldText[10];static unsigned sFieldTextTick;
static void fieldClearCards(void);
static void fieldClearText(void){for(unsigned i=0;i<10;++i){free(sFieldText[i].pixels);memset(&sFieldText[i],0,sizeof(sFieldText[i]));}}
static void fieldCachedText(FieldSurface dst,int slot,const charcode_t *text,unsigned count,int x,int y,unsigned width,unsigned height,int wrap,unsigned palette);
static void fieldFinish(u64 start){
 if(!sFieldUI.previous||!sFieldUI.previousValid||memcmp(sFieldUI.previous,sFieldUI.pixels,FIELD_W*FIELD_H*4u)){
  if(sFieldUI.previous)memcpy(sFieldUI.previous,sFieldUI.pixels,FIELD_W*FIELD_H*4u);
  sFieldUI.previousValid=1;++sFieldUI.revision;++gVitanumFieldTextureChanges;
 }
 u64 ticks=SDL_GetPerformanceCounter()-start;gVitanumFieldPaintTicks+=ticks;if(ticks>gVitanumFieldMaxPaintTicks)gVitanumFieldMaxPaintTicks=ticks;++gVitanumFieldPaintFrames;
}

void Vitanum_FieldUIClear(uintptr_t owner){
    if(owner&&owner!=sFieldUI.owner)return;
    fieldClearCards();fieldClearText();free(sFieldUI.previous);sFieldUI.previous=NULL;sFieldUI.previousValid=0;
    free(sFieldUI.pixels);free(sFieldUI.backdrop);free(sFieldUI.scratch);
    sFieldUI.pixels=sFieldUI.backdrop=sFieldUI.scratch=NULL;
    sFieldUI.owner=0;sFieldUI.active=sFieldUI.kind=sFieldUI.backKey=0;sFieldUI.tap=0;
}
int Vitanum_FieldUITouch(int x,int y){
    int active=Vitanum_FieldUIActive();
    if(x<0||y<0){sFieldUI.contact=0;return active;}
    if(sFieldUI.contact)return 1;
    if(!active)return 0;
    sFieldUI.contact=1;sFieldUI.tap=1;sFieldUI.x=x*FIELD_W/960;sFieldUI.y=y*FIELD_H/544;return 1;
}
int Vitanum_FieldUITakeTouch(uintptr_t owner,int *x,int *y){
    if(owner!=sFieldUI.owner||!sFieldUI.tap)return 0;
    sFieldUI.tap=0;*x=sFieldUI.x;*y=sFieldUI.y;return 1;
}
const uint32_t *Vitanum_FieldUIPixels(unsigned *revision){if(revision)*revision=sFieldUI.revision;return Vitanum_FieldUIActive()?sFieldUI.pixels:NULL;}
static FieldSurface fieldBegin(uintptr_t owner,unsigned kind){
    if(sFieldUI.owner!=owner||sFieldUI.kind!=kind){sFieldUI.owner=owner;sFieldUI.kind=kind;sFieldUI.backKey=0;sFieldUI.tap=0;sFieldUI.previousValid=0;}
    if(!sFieldUI.pixels)sFieldUI.pixels=malloc(FIELD_W*FIELD_H*4u);
    if(!sFieldUI.backdrop)sFieldUI.backdrop=malloc(FIELD_W*FIELD_H*4u);
    if(!sFieldUI.scratch)sFieldUI.scratch=malloc(256u*96u*4u);
    sFieldUI.active=sFieldUI.pixels&&sFieldUI.backdrop&&sFieldUI.scratch;
    if(!sFieldUI.previous)sFieldUI.previous=malloc(FIELD_W*FIELD_H*4u);
    return (FieldSurface){sFieldUI.active?sFieldUI.pixels:NULL,FIELD_W,FIELD_H,{0,0,FIELD_W,FIELD_H}};
}
static unsigned fieldHash(const void *data,size_t n,unsigned h){
    const u8 *p=(const u8 *)data;
    if((((uintptr_t)p)&3u)==0u){
        const u32 *w=(const u32 *)p;
        while(n>=4){h=(h^*w++)*16777619u;n-=4;}
        p=(const u8 *)w;
    }
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static void fieldPut(FieldSurface s,int x,int y,uint32_t c,unsigned alpha){
    if(!s.pixels||!fieldInside(s.clip,x,y)||x<0||y<0||x>=s.w||y>=s.h||!alpha)return;
    uint32_t *d=&s.pixels[y*s.w+x];
    if(alpha>=255){*d=c;return;}
    unsigned da=*d>>24,inv=255-alpha,out=alpha+da*inv/255;
    unsigned r=((c&255)*alpha+(*d&255)*da*inv/255)/out,g=(((c>>8)&255)*alpha+((*d>>8)&255)*da*inv/255)/out,b=(((c>>16)&255)*alpha+((*d>>16)&255)*da*inv/255)/out;
    *d=(out<<24)|r|(g<<8)|(b<<16);
}
static uint32_t fieldTile(const u8 *tiles,const u16 *pal,u16 entry,int x,int y){
    if(entry&0x400)x=7-x;if(entry&0x800)y=7-y;
    unsigned byte=tiles[(entry&1023)*32+y*4+x/2],n=(byte>>((x&1)*4))&15;
    return n?rgba15(pal[(entry>>12)*16+n]):0;
}
static uint32_t fieldBg(BgConfig *bg,int layer,int x,int y){
    const u16 *map=Bg_GetTilemapBuffer(bg,layer);const u8 *tiles=Bg_GetCharPtr(layer);
    if(!map||!tiles||x<0||x>=256||y<0||y>=256)return 0;
    return fieldTile(tiles,(const u16 *)(uintptr_t)HW_BG_PLTT,map[y/8*32+x/8],x&7,y&7);
}
static void fieldBackdrop(FieldSurface dst,BgConfig *bg,int party){
    const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
    unsigned key=fieldHash(pal,512,(unsigned)sFieldUI.kind+1);
    const u16 *map3=Bg_GetTilemapBuffer(bg,BG_LAYER_MAIN_3);
    const u16 *map1=party?NULL:Bg_GetTilemapBuffer(bg,BG_LAYER_MAIN_1);
    if(map3)key=fieldHash(map3,2048,key);
    if(map1)key=fieldHash(map1,2048,key);
    if(key!=sFieldUI.backKey){
        const u8 *tiles3=Bg_GetCharPtr(BG_LAYER_MAIN_3);
        const u8 *tiles1=party?NULL:Bg_GetCharPtr(BG_LAYER_MAIN_1);
        uint32_t pal32[256];
        for(unsigned pi=0;pi<256;++pi)pal32[pi]=rgba15(pal[pi]);
        const uint32_t fallback=pal32[0];
        int sxTab[FIELD_W];
        for(int x=0;x<FIELD_W;++x)
            sxTab[x]=party?(x/170*128+fieldCardSourceX(x%170)):(x<136?x:x>=324?256-(340-x):160+(x-136)%8);
        for(int y=0;y<FIELD_H;++y){
            const unsigned rowOff=(unsigned)(y>>3)*32u;
            const unsigned ty=(unsigned)(y&7);
            uint32_t *outRow=sFieldUI.backdrop+y*FIELD_W;
            for(int x=0;x<FIELD_W;++x){
                const int sx=sxTab[x];
                const unsigned mapIdx=rowOff+(unsigned)(sx>>3);
                const unsigned tx=(unsigned)(sx&7);
                uint32_t out=0;
                if(map1&&tiles1){
                    u16 e=map1[mapIdx];
                    unsigned px=(e&0x400)?(7u-tx):tx,py=(e&0x800)?(7u-ty):ty;
                    unsigned n=(tiles1[(e&1023u)*32u+py*4u+(px>>1)]>>((px&1u)<<2))&15u;
                    if(n)out=pal32[((e>>12)<<4)|n];
                }
                if(!out&&map3&&tiles3){
                    u16 e=map3[mapIdx];
                    unsigned px=(e&0x400)?(7u-tx):tx,py=(e&0x800)?(7u-ty):ty;
                    unsigned n=(tiles3[(e&1023u)*32u+py*4u+(px>>1)]>>((px&1u)<<2))&15u;
                    if(n)out=pal32[((e>>12)<<4)|n];
                }
                outRow[x]=out?out:fallback;
            }
        }
        sFieldUI.backKey=key;
    }
    memcpy(dst.pixels,sFieldUI.backdrop,FIELD_W*FIELD_H*4u);
}
typedef struct {float a,b,c,d,x,y;} FieldMatrix;
static void fieldTranslate(FieldMatrix *m,float x,float y){m->x+=m->a*x+m->c*y;m->y+=m->b*x+m->d*y;}
static void fieldScale(FieldMatrix *m,float x,float y){m->a*=x;m->b*=x;m->c*=y;m->d*=y;}
static void fieldRotate(FieldMatrix *m,u16 angle){float s=FX_SinIdx(angle)/4096.0f,c=FX_CosIdx(angle)/4096.0f;float a=m->a*c+m->c*s,b=m->b*c+m->d*s;m->c=m->c*c-m->a*s;m->d=m->d*c-m->b*s;m->a=a;m->b=b;}
static unsigned fieldSpritePriority(const Sprite *sp){return sp->overwriteFlags&NNS_G2D_RND_OVERWRITE_PRIORITY?sp->explicitPriority:0;}
/* Raster the live cell and SRT. Pose, per-frame translation, scale, rotation,
 * palette, draw flag and alpha all come from the original Sprite object. */
static void fieldSprite(FieldSurface dst,const Sprite *sp,float px,float py){
    if(!sp||!sp->draw||(sp->vramType!=NNS_G2D_VRAM_TYPE_2DMAIN&&sp->vramType!=NNS_G2D_VRAM_TYPE_2DSUB))return;
    if(sp->type!=CELL_ANIM_TYPE_CELL&&sp->type!=CELL_ANIM_TYPE_VRAM_CELL)return;
    const CellAnimationData *data=(const CellAnimationData *)&sp->animData;
    const NNSG2dCellAnimation *anim=&data->anim;const NNSG2dCellData *cell=anim->pCurrentCell;
    if(!cell||!cell->pOamAttrArray||cell->numOAMAttrs>128)return;
    u32 image=NNS_G2dGetImageLocation(&sp->imageProxy,sp->vramType),palette=NNS_G2dGetImagePaletteLocation(&sp->paletteProxy,sp->vramType);
    if(image==0xffffffffu||image>=0x20000||palette==0xffffffffu||palette>=512)return;
    int sub=sp->vramType==NNS_G2D_VRAM_TYPE_2DSUB;
    const u8 *vram=(const u8 *)(uintptr_t)(sub?HW_DB_OBJ_VRAM:HW_OBJ_VRAM);const u16 *pal=(const u16 *)(uintptr_t)(sub?HW_DB_OBJ_PLTT:HW_OBJ_PLTT);
    FieldMatrix m={1,0,0,1,px,py};
    if(sp->affineOverwriteMode){fieldTranslate(&m,sp->affineTranslation.x/4096.0f,sp->affineTranslation.y/4096.0f);fieldScale(&m,sp->affineScale.x/4096.0f,sp->affineScale.y/4096.0f);fieldRotate(&m,sp->affineZRotation);fieldTranslate(&m,-sp->affineTranslation.x/4096.0f,-sp->affineTranslation.y/4096.0f);}
    else fieldScale(&m,sp->flip&1?-1:1,sp->flip&2?-1:1);
    const NNSG2dSRTData *srt=&anim->srtCtrl.srtData;unsigned flags=srt->SRT_EnableFlag;
    if(flags&NNS_G2D_AFFINEENABLE_TRANS)fieldTranslate(&m,srt->trans.x,srt->trans.y);
    if(flags&NNS_G2D_AFFINEENABLE_ROTATE)fieldRotate(&m,srt->rotZ);
    if(flags&NNS_G2D_AFFINEENABLE_SCALE)fieldScale(&m,srt->scale.x/4096.0f,srt->scale.y/4096.0f);
    float det=m.a*m.d-m.b*m.c;if(det>-0.00001f&&det<0.00001f)return;
    int integerTranslation=m.a==1.0f&&m.d==1.0f&&m.b==0.0f&&m.c==0.0f&&m.x==floorf(m.x)&&m.y==floorf(m.y);
    int translatedX=(int)m.x,translatedY=(int)m.y;
    static const u8 widths[3][4]={{8,16,32,64},{16,32,32,64},{8,8,16,32}},heights[3][4]={{8,16,32,64},{8,8,16,32},{16,32,32,64}};
    unsigned step=32u<<((sp->imageProxy.attr.mappingType>>20)&3);
    for(int o=(int)cell->numOAMAttrs-1;o>=0;--o){
        const NNSG2dCellOAMAttrData *attr=&cell->pOamAttrArray[o];u16 a0=attr->attr0,a1=attr->attr1,a2=attr->attr2;
        if((a0&0x300)==0x200)continue;unsigned shape=a0>>14,size=a1>>14;if(shape>=3)continue;
        int w=widths[shape][size],h=heights[shape][size],ox=a1&511,oy=a0&255;if(ox>=256)ox-=512;if(oy>=128)oy-=256;
        unsigned mode=sp->overwriteFlags&NNS_G2D_RND_OVERWRITE_OBJMODE?sp->explicitOamMode:((a0>>10)&3);if(mode==GX_OAM_MODE_OBJWND)continue;
        unsigned alpha=255;if(mode==GX_OAM_MODE_XLU){unsigned eva=(sub?reg_G2S_DB_BLDALPHA:reg_G2_BLDALPHA)&31;alpha=(eva>16?16:eva)*255/16;}
        unsigned ps=(a2>>12)+palette/32;
        if(sp->overwriteFlags&NNS_G2D_RND_OVERWRITE_PLTTNO)ps=sp->explicitPalette;
        else if(sp->overwriteFlags&NNS_G2D_RND_OVERWRITE_PLTTNO_OFFS)ps=(a2>>12)+sp->explicitPaletteOffset;
        if(ps>=16)continue;
        float xx[4]={ox,ox+w,ox,ox+w},yy[4]={oy,oy,oy+h,oy+h},left=1e9f,right=-1e9f,top=1e9f,bottom=-1e9f;
        for(int n=0;n<4;++n){float x=m.a*xx[n]+m.c*yy[n]+m.x,y=m.b*xx[n]+m.d*yy[n]+m.y;if(x<left)left=x;if(x>right)right=x;if(y<top)top=y;if(y>bottom)bottom=y;}
        int x0=(int)floorf(left),x1=(int)ceilf(right),y0=(int)floorf(top),y1=(int)ceilf(bottom);
        if(x0<dst.clip.x)x0=dst.clip.x;if(y0<dst.clip.y)y0=dst.clip.y;if(x1>dst.clip.x+dst.clip.w)x1=dst.clip.x+dst.clip.w;if(y1>dst.clip.y+dst.clip.h)y1=dst.clip.y+dst.clip.h;
        if(x0<0)x0=0;if(y0<0)y0=0;if(x1>dst.w)x1=dst.w;if(y1>dst.h)y1=dst.h;
        if(x0>=x1||y0>=y1)continue;
        unsigned depth=a0&0x2000?8:4,bytes=depth==8?64:32;
        if(integerTranslation&&alpha>=255&&depth==4&&!(a0&0x100)){
            uint32_t pal32[16];
            const u16 *pbank=pal+ps*16;
            for(unsigned pi=1;pi<16;++pi)pal32[pi]=rgba15(pbank[pi]);
            const int flipX=(a1&0x1000)!=0,flipY=(a1&0x2000)!=0;
            const unsigned baseOff=image+(a2&1023)*step;
            const unsigned tilesW=(unsigned)(w>>3);
            for(int y=y0;y<y1;++y){
                int v=y-translatedY-oy;
                if(v<0||v>=h)continue;
                if(flipY)v=h-1-v;
                const unsigned rowBase=baseOff+((unsigned)(v>>3)*tilesW)*32u+(unsigned)(v&7)*4u;
                uint32_t *dstRow=dst.pixels+y*dst.w;
                for(int x=x0;x<x1;++x){
                    int u=x-translatedX-ox;
                    if(u<0||u>=w)continue;
                    if(flipX)u=w-1-u;
                    unsigned off=rowBase+((unsigned)(u>>3)*32u)+((unsigned)(u&7)>>1);
                    if(off>=0x20000)continue;
                    unsigned index=(vram[off]>>((u&1)<<2))&15u;
                    if(index)dstRow[x]=pal32[index];
                }
            }
            continue;
        }
        uint32_t pal32[256];
        if(depth==4){
            const u16 *pbank=pal+ps*16;
            for(unsigned pi=1;pi<16;++pi)pal32[pi]=rgba15(pbank[pi]);
        }else{
            for(unsigned pi=1;pi<256;++pi)pal32[pi]=rgba15(pal[pi]);
        }
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            int u,v;if(integerTranslation){u=x-translatedX-ox;v=y-translatedY-oy;}
            else{float dx=x+.5f-m.x,dy=y+.5f-m.y;u=(int)floorf((m.d*dx-m.c*dy)/det)-ox;v=(int)floorf((-m.b*dx+m.a*dy)/det)-oy;}
            if(u<0||v<0||u>=w||v>=h)continue;if(!(a0&0x100)){if(a1&0x1000)u=w-1-u;if(a1&0x2000)v=h-1-v;}
            unsigned off=image+(a2&1023)*step+(v/8*(w/8)+u/8)*bytes+(v&7)*(depth==8?8:4)+(depth==8?(u&7):(u&7)/2);
            if(off>=0x20000)continue;unsigned index=depth==8?vram[off]:(vram[off]>>((u&1)*4))&15;if(!index)continue;
            fieldPut(dst,x,y,pal32[index],alpha);
        }
    }
}
static void fieldStretchedSprite(FieldSurface dst,const Sprite *sp,int x,int y,int sw,int sh,int dw,int left){
    if(!sp||!sp->draw||sw<=0||sh<=0||sw>256||sh>96)return;
    memset(sFieldUI.scratch,0,(size_t)sw*(size_t)sh*4u);
    FieldSurface temp={sFieldUI.scratch,sw,sh,{0,0,sw,sh}};
    fieldSprite(temp,sp,sw/2,sh/2);
    for(int yy=0;yy<sh;++yy){
        const uint32_t *srcRow=temp.pixels+yy*sw;
        for(int xx=0;xx<dw;++xx){
            int sx=xx<left?xx:xx<left+dw-sw?left-1:xx-(dw-sw);
            uint32_t c=srcRow[sx];
            if(c>>24)fieldPut(dst,x+xx,y+yy,c,c>>24);
        }
    }
}
static int fieldWindowVisible(const Window *w){
    if(!w||!w->pixels||!w->bgConfig||!w->width||!w->height||w->bgLayer>=4)return 0;
    const u16 *map=Bg_GetTilemapBuffer(w->bgConfig,w->bgLayer);
    if(!map)return 0;
    if((map[w->tilemapTop*32+w->tilemapLeft]&1023)!=w->baseTile)return 0;
    /* Verify the right-most top tile too so overlapping same-origin windows
     * (e.g. BAG_UI_WINDOW_MSG_BOX width=14 vs MSG_BOX_NARROW width=13) never
     * false-match and double-draw into adjacent popups. */
    if(w->width>1 && w->tilemapLeft+w->width<=32){
        if((map[w->tilemapTop*32+w->tilemapLeft+w->width-1]&1023)!=((w->baseTile+w->width-1)&1023))return 0;
    }
    return 1;
}
static void fieldWideWindow(FieldSurface dst,const Window *w,int extra){
    if(!fieldWindowVisible(w))return;
    int x=w->tilemapLeft*8,y=w->tilemapTop*8,ww=w->width*8,hh=w->height*8;
    const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
    for(int yy=-8;yy<hh+8;++yy)for(int xx=-16;xx<ww+extra+24;++xx){
        int sx=xx<ww/2?xx:xx<ww/2+extra?ww/2-1:xx-extra;
        uint32_t c=(yy>=0&&yy<hh&&xx>=0&&xx<ww+extra)?rgba15(pal[w->palette*16+15]):fieldBg(w->bgConfig,w->bgLayer,x+sx,y+yy);
        if(c)fieldPut(dst,x+xx,y+yy,c,255);
    }
    const u8 *pixels=w->pixels;
    for(int yy=0;yy<hh;++yy)for(int xx=0;xx<ww;++xx){unsigned p=tiled(pixels,w->width,xx,yy);if(p)fieldPut(dst,x+xx,y+yy,rgba15(pal[w->palette*16+p]),255);}
}
static void fieldWindowFramed(FieldSurface dst,const Window *w,int x,int y,int isMsgBox){
    if(!fieldWindowVisible(w))return;
    int ww=w->width*8,hh=w->height*8;
    /* Standard frames are 1 tile (8px) on each side; Platinum scroll-cursor
     * message boxes are 2 tiles left (-16px) and 3 tiles right (+24px). */
    int padLeft=isMsgBox?-16:-8;
    int padRight=isMsgBox?24:8;
    for(int yy=-8;yy<hh+8;++yy)for(int xx=padLeft;xx<ww+padRight;++xx){uint32_t c=fieldBg(w->bgConfig,w->bgLayer,w->tilemapLeft*8+xx,w->tilemapTop*8+yy);if(c)fieldPut(dst,x+xx,y+yy,c,255);}
    const u8 *pixels=w->pixels;const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
    for(int yy=0;yy<hh;++yy)for(int xx=0;xx<ww;++xx){unsigned v=tiled(pixels,w->width,xx,yy);if(v)fieldPut(dst,x+xx,y+yy,rgba15(pal[w->palette*16+v]),255);}
}
static void fieldWindow(FieldSurface dst,const Window *w,int x,int y){
    fieldWindowFramed(dst,w,x,y,0);
}
static void fieldWindowRegion(FieldSurface dst,const Window *w,int x,int y,int sourceX,int sourceY,int width,int height){
    if(!w||!w->pixels||!dst.pixels||w->palette>=16)return;
    const u16 *pbank=(const u16 *)(uintptr_t)HW_BG_PLTT + w->palette*16;
    uint32_t pal32[16];
    for(unsigned pi=1;pi<16;++pi)pal32[pi]=rgba15(pbank[pi]);
    int minX=dst.clip.x>0?dst.clip.x:0,maxX=dst.clip.x+dst.clip.w;if(maxX>dst.w)maxX=dst.w;
    int minY=dst.clip.y>0?dst.clip.y:0,maxY=dst.clip.y+dst.clip.h;if(maxY>dst.h)maxY=dst.h;
    int ww=w->width*8,hh=w->height*8;
    int yy0=0,yy1=height,xx0=0,xx1=width;
    if(y+yy0<minY)yy0=minY-y;
    if(y+yy1>maxY)yy1=maxY-y;
    if(sourceY+yy0<0)yy0=-sourceY;
    if(sourceY+yy1>hh)yy1=hh-sourceY;
    if(x+xx0<minX)xx0=minX-x;
    if(x+xx1>maxX)xx1=maxX-x;
    if(sourceX+xx0<0)xx0=-sourceX;
    if(sourceX+xx1>ww)xx1=ww-sourceX;
    if(xx0>=xx1||yy0>=yy1)return;
    const u8 *pix=w->pixels;
    const unsigned tileW=w->width;
    for(int yy=yy0;yy<yy1;++yy){
        int sy=sourceY+yy;
        const u8 *rowTiles=pix+((unsigned)(sy>>3)*tileW)*32u+(unsigned)(sy&7)*4u;
        uint32_t *dstRow=dst.pixels+(y+yy)*dst.w+x;
        for(int xx=xx0;xx<xx1;++xx){
            int sx=sourceX+xx;
            unsigned p=(rowTiles[((unsigned)(sx>>3)*32u)+((unsigned)(sx&7)>>1)]>>((sx&1)<<2))&15u;
            if(p)dstRow[xx]=pal32[p];
        }
    }
}
static int fieldPartySwapping(const PartyMenuApplication *a,int slot,int *side){
    if(!a->orderSwitch.inProgress)return 0;
    for(int i=0;i<2;++i)if(a->orderSwitch.slots[i]==slot){if(side)*side=a->orderSwitch.sides[i];return 1;}return 0;
}
static int fieldPartyDelta(const PartyMenuApplication *a,int slot){int side=0;if(!fieldPartySwapping(a,slot,&side))return 0;int n=fieldSwapPixels(a->orderSwitch.scrollTicker);return side?n:-n;}
static int fieldPartyY(const PartyMenuApplication *a,int slot){return a->partyMembers[slot].isPresent?a->partyMembers[slot].panelYPos*8:(slot/2)*48+((slot&1)&&a->partyMenu->type!=PARTY_MENU_TYPE_MULTI_BATTLE?8:0);}
static void fieldPartyCardOriginal(FieldSurface dst,PartyMenuApplication *a,int slot,int local){
    PartyMenuMember *pm=&a->partyMembers[slot];int bx=(slot&1)*128,by=fieldPartyY(a,slot),x=local?0:(slot&1)*170,y=local?0:by,delta=fieldPartyDelta(a,slot);
    FieldSurface clipped=dst;clipped.clip=(FieldRect){x,y,170,48};
    const u16 *map=pm->isPresent?(slot==0?a->leadMemberPanel:a->backMemberPanel):a->noneMemberPanel;
    u16 liveMap[96];int swapping=fieldPartySwapping(a,slot,NULL);
    if(swapping){for(int n=0;n<2;++n)if(a->orderSwitch.slots[n]==slot)map=a->orderSwitch.bufPanels[n];}
    else{const u16 *src=Bg_GetTilemapBuffer(a->bgConfig,BG_LAYER_MAIN_2);if(src){for(int row=0;row<6;++row)memcpy(liveMap+row*16,src+(by/8+row)*32+bx/8,32);map=liveMap;}}
    const u8 *tiles=Bg_GetCharPtr(BG_LAYER_MAIN_2);const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
    if(tiles){
        const unsigned bank=pm->isPresent?(unsigned)(3+slot):1u;
        uint32_t pal32[16];
        for(unsigned pi=1;pi<16;++pi)pal32[pi]=rgba15(pal[bank*16u+pi]);
        int sxTab[170];
        for(int xx=0;xx<170;++xx)sxTab[xx]=fieldCardSourceX(xx);
        const int minX=clipped.clip.x>0?clipped.clip.x:0,maxX=(clipped.clip.x+clipped.clip.w<clipped.w)?(clipped.clip.x+clipped.clip.w):clipped.w;
        const int minY=clipped.clip.y>0?clipped.clip.y:0,maxY=(clipped.clip.y+clipped.clip.h<clipped.h)?(clipped.clip.y+clipped.clip.h):clipped.h;
        for(int yy=0;yy<48;++yy){
            const int dy=y+yy;if(dy<minY||dy>=maxY)continue;
            const unsigned rowOff=(unsigned)(yy>>3)*16u,ty=(unsigned)(yy&7);
            uint32_t *dstRow=clipped.pixels+dy*clipped.w;
            for(int xx=0;xx<170;++xx){
                const int dx=x+delta+xx;if(dx<minX||dx>=maxX)continue;
                const int sx=sxTab[xx];
                const u16 e=map[rowOff+(unsigned)(sx>>3)];
                const unsigned px=(e&0x400)?(7u-(unsigned)(sx&7)):(unsigned)(sx&7);
                const unsigned py=(e&0x800)?(7u-ty):ty;
                const unsigned n=(tiles[(e&1023u)*32u+py*4u+(px>>1)]>>((px&1u)<<2))&15u;
                if(n)dstRow[dx]=pal32[n];
            }
        }
    }
    if(!pm->isPresent)return;
    int base=slot*PARTY_MENU_WIN_NUM_PER_MEMBER;
    /* Retain the native glyph pixels (including live HP count animations). */
    if(swapping||fieldWindowVisible(&a->windows[base+1]))fieldWindowRegion(clipped,&a->windows[base+1],x+delta,y+32,0,0,48,16);
    if(swapping||fieldWindowVisible(&a->windows[base+2]))fieldWindowRegion(clipped,&a->windows[base+2],x+delta+98,y+32,0,0,64,16);
    if(swapping||fieldWindowVisible(&a->windows[base+3]))fieldWindowRegion(clipped,&a->windows[base+3],x+delta+106,y+24,0,0,48,8);
    /* Repaint the real name in its wider window, keeping the original font. */
    fieldCachedText(clipped,slot,String_GetData(pm->name),String_Length(pm->name),x+delta+48,y+8,106,16,0,0);
    fieldWindowRegion(clipped,&a->windows[base],x+delta+154,y+8,64,0,8,16);
    /* Eligibility/move/evolution comments supersede HP fields in native modes. */
    if(fieldWindowVisible(&a->windows[base+4]))fieldWindowRegion(clipped,&a->windows[base+4],x+delta+90,y+32,0,0,80,16);
    (void)bx;
}
typedef struct {u64 keyHash;unsigned keyValid;uint32_t *pixels;} FieldCardCache;
static FieldCardCache sFieldCards[6];
static void fieldClearCards(void){for(unsigned i=0;i<6;++i){free(sFieldCards[i].pixels);memset(&sFieldCards[i],0,sizeof(sFieldCards[i]));}}
static u64 fieldHash64(const void *data,size_t n,u64 h){
    const u8 *p=(const u8 *)data;
    if((((uintptr_t)p)&3u)==0u){
        const u32 *w=(const u32 *)p;
        while(n>=4){h=(h^*w++)*1099511628211ull;n-=4;}
        p=(const u8 *)w;
    }
    while(n--)h=(h^*p++)*1099511628211ull;
    return h;
}
static int fieldCardHash(PartyMenuApplication *a,int slot,u64 *outHash){
 PartyMenuMember *pm=&a->partyMembers[slot];int by=fieldPartyY(a,slot),present=pm->isPresent;u16 map[96];
 const u16 *live=Bg_GetTilemapBuffer(a->bgConfig,BG_LAYER_MAIN_2);
 const u16 *base=present?(slot==0?a->leadMemberPanel:a->backMemberPanel):a->noneMemberPanel;
 if(live){for(int row=0;row<6;++row)memcpy(map+row*16,live+(by/8+row)*32+(slot&1)*16,32);}else memcpy(map,base,sizeof(map));
 u64 h=14695981039346656037ull;
 h=fieldHash64(&by,sizeof(by),h);
 h=fieldHash64(&present,sizeof(present),h);
 h=fieldHash64(map,sizeof(map),h);
 h=fieldHash64((const void *)(uintptr_t)HW_BG_PLTT,512,h);
 const u8 *tiles=Bg_GetCharPtr(BG_LAYER_MAIN_2);if(!tiles)return 0;
 for(unsigned i=0;i<96;++i)h=fieldHash64(tiles+(map[i]&1023)*32,32,h);
 if(present){
  unsigned n=String_Length(pm->name);if(n>128)return 0;
  h=fieldHash64(&n,sizeof(n),h);
  h=fieldHash64(String_GetData(pm->name),n*sizeof(charcode_t),h);
  for(unsigned i=0;i<PARTY_MENU_WIN_NUM_PER_MEMBER;++i){
   Window *w=&a->windows[slot*PARTY_MENU_WIN_NUM_PER_MEMBER+i];
   int visible=fieldWindowVisible(w);
   h=fieldHash64(&visible,sizeof(visible),h);
   if((visible||i==0)&&w->pixels){
    u32 meta[3]={w->width,w->height,w->palette};
    h=fieldHash64(meta,sizeof(meta),h);
    h=fieldHash64(w->pixels,w->width*w->height*32u,h);
   }
  }
 }
 *outHash=h;
 return 1;
}
static void fieldPartyCard(FieldSurface dst,PartyMenuApplication *a,int slot){
 /* A switch uses live sliding panel buffers; never cache that progression. */
 if(fieldPartySwapping(a,slot,NULL)){fieldPartyCardOriginal(dst,a,slot,0);return;}
 u64 kh=0;FieldCardCache *c=&sFieldCards[slot];
 if(!fieldCardHash(a,slot,&kh)){fieldPartyCardOriginal(dst,a,slot,0);return;}
 if(!c->pixels)c->pixels=malloc(170u*48u*4u);
 if(!c->pixels){fieldPartyCardOriginal(dst,a,slot,0);return;}
 if(!c->keyValid||c->keyHash!=kh){
  memset(c->pixels,0,170u*48u*4u);FieldSurface local={c->pixels,170,48,{0,0,170,48}};
  fieldPartyCardOriginal(local,a,slot,1);c->keyHash=kh;c->keyValid=1;
 }
 int x=(slot&1)*170,y=fieldPartyY(a,slot);
 for(int yy=0;yy<48;++yy){
  const uint32_t *srcRow=c->pixels+yy*170;
  uint32_t *dstRow=dst.pixels+(y+yy)*dst.w+x;
  for(int xx=0;xx<170;++xx){uint32_t color=srcRow[xx];if(color>>24)dstRow[xx]=color;}
 }
}
static void fieldPartySprite(FieldSurface dst,PartyMenuApplication *a,Sprite *sp){
    if(!sp||!sp->draw)return;
    if(sp==a->sprites[PARTY_MENU_SPRITE_TOUCH_BUTTON_EFFECT]){
        unsigned slot=a->unk_B0D;if(slot<6)fieldSprite(dst,sp,(slot&1)*170+16,fieldPartyY(a,slot)+14);return;
    }
    if(sp->vramType!=NNS_G2D_VRAM_TYPE_2DMAIN)return;
    float px=sp->position.x/4096.0f,py=sp->position.y/4096.0f;
    if(sp==a->sprites[PARTY_MENU_SPRITE_CURSOR_NORMAL]||sp==a->sprites[PARTY_MENU_SPRITE_CURSOR_SWITCH]){
        int slot=sp==a->sprites[PARTY_MENU_SPRITE_CURSOR_NORMAL]?a->currPartySlot:a->selectTargetSlot;
        if(slot<6)fieldStretchedSprite(dst,sp,(slot&1)*170,fieldPartyY(a,slot),128,48,170,48);return;
    }
    if(sp==a->sprites[PARTY_MENU_SPRITE_CANCEL_BUTTON]||sp==a->sprites[PARTY_MENU_SPRITE_CONFIRM_BUTTON]){fieldSprite(dst,sp,px+84,py);return;}
    for(int i=0;i<6;++i){
        PartyMenuMember *pm=&a->partyMembers[i];int status=sp==a->sprites[PARTY_MENU_SPRITE_STATUS_ICON_MEMB0+i];
        if(sp==pm->sprite||status||sp==a->sprites[PARTY_MENU_SPRITE_POKE_BALL_MEMB0+i]||sp==a->sprites[PARTY_MENU_SPRITE_HELD_ITEM_MEMB0+i]||sp==a->sprites[PARTY_MENU_SPRITE_BALL_SEAL_MEMB0+i]){
            float oldx=(i&1)*128.0f;
            float swapShift=pm->spriteXDelta-(i&1?158.0f:30.0f);
            /* Use the SAME rounded displacement as the widened card, so every
             * attached sprite stays on the card even at half-pixel steps. */
            float nx=(i&1)*170+(px-oldx)+(fieldPartySwapping(a,i,NULL)?fieldPartyDelta(a,i)-swapShift:0.0f);
            if(status){nx+=34;if(fieldWindowVisible(&a->windows[i*PARTY_MENU_WIN_NUM_PER_MEMBER+4]))py-=12;}
            FieldSurface clip=dst;clip.clip=(FieldRect){(i&1)*170,0,170,FIELD_H};
            fieldSprite(clip,sp,nx,py);return;
        }
    }
    fieldSprite(dst,sp,px>=144?px+84:px>=112?px+42:px,py);
}
void Vitanum_FieldPartyFrame(PartyMenuApplication *a,int state){
    if(!a||a->formChange3DPipeline||!Vitanum_FieldUIAllowed()){sFieldUI.active=0;return;}
    u64 paintStart=SDL_GetPerformanceCounter();
    FieldSurface dst=fieldBegin((uintptr_t)a,1);if(!dst.pixels)return;fieldBackdrop(dst,a->bgConfig,1);
    SpriteList *list=a->sprites[0]?a->sprites[0]->list:NULL;
    for(int priority=3;priority>=0;--priority){
        if(priority==2)for(int i=0;i<6;++i)fieldPartyCard(dst,a,i);
        if(priority==0){
            for(int i=PARTY_MENU_WIN_SHORT_MESSAGE;i<NUM_PARTY_MENU_WINS;++i){Window *w=&a->windows[i];if(i<=PARTY_MENU_WIN_LONG_MESSAGE)fieldWideWindow(dst,w,84);else{int off=fieldPopupOffset(w->tilemapLeft*8,w->width*8);fieldWindow(dst,w,w->tilemapLeft*8+off,w->tilemapTop*8);}}
            Window *w=&a->menuWindows[0];fieldWindow(dst,w,w->tilemapLeft*8+fieldPopupOffset(w->tilemapLeft*8,w->width*8),w->tilemapTop*8);
            int menuReady=state==PARTY_MENU_STATE_HANDLE_PARTY_MENU_ACTION||state==PARTY_MENU_STATE_HANDLE_CONTEXT_MENU_INPUT||state==PARTY_MENU_STATE_WAIT_MOVE_LIST_SELECTION||state==PARTY_MENU_STATE_HELD_ITEM_SWAP||state==PARTY_MENU_STATE_27;
            if(menuReady&&a->contextMenu&&a->contextMenu->template.window){w=a->contextMenu->template.window;fieldWindow(dst,w,w->tilemapLeft*8+fieldPopupOffset(w->tilemapLeft*8,w->width*8),w->tilemapTop*8);}
        }
        if(list)for(Sprite *sp=list->sentinelData.prev;sp!=&list->sentinelData;sp=sp->prev)if(fieldSpritePriority(sp)==(unsigned)priority)fieldPartySprite(dst,a,sp);
    }
    Window *cancel=&a->windows[PARTY_MENU_WIN_CANCEL_BUTTON];fieldWindowRegion(dst,cancel,cancel->tilemapLeft*8+84,cancel->tilemapTop*8,0,0,cancel->width*8,cancel->height*8);
    fieldFinish(paintStart);
    (void)state;
}
static void fieldBagSprite(FieldSurface dst,BagController *c,Sprite *sp){
    if(sp->vramType!=NNS_G2D_VRAM_TYPE_2DMAIN)return;
    float x=sp->position.x/4096.0f,y=sp->position.y/4096.0f;
    if(c->sprites[BAG_SPRITE_ITEM_HIGHLIGHT]&&sp==c->sprites[BAG_SPRITE_ITEM_HIGHLIGHT]->sprite){FieldSurface clip=dst;clip.clip=(FieldRect){104,8,236,128};fieldStretchedSprite(clip,sp,(int)x-76,(int)y-16,152,32,236,72);return;}
    fieldSprite(dst,sp,x>=104?x+84:x,y);
}
static void fieldWrapped(FieldSurface dst,const charcode_t *chars,int len,int x,int y,int width,int lines,unsigned palette){
    const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;
    Text_GenerateFontHalfRowLookupTable(1,0,2);int p=0,tx=x,line=0;
    while(p<len&&line<lines){
        if(chars[p]==CHAR_EOS)break;
        if(chars[p]==CHAR_FORMAT_ARG){const charcode_t *end=CharCode_SkipFormatArg(chars+p);if(end<=chars+p||end>chars+len)break;p=(int)(end-chars);continue;}
        if(chars[p]==CHAR_SPACE||chars[p]==CHAR_CR){if(tx>x)tx+=Font_TryLoadGlyph(FONT_SYSTEM,CHAR_SPACE)->width;++p;continue;}
        int end=p,wordWidth=0;
        while(end<len&&chars[end]!=CHAR_SPACE&&chars[end]!=CHAR_CR&&chars[end]!=CHAR_EOS&&chars[end]!=CHAR_FORMAT_ARG){wordWidth+=Font_TryLoadGlyph(FONT_SYSTEM,chars[end])->width;++end;}
        if(tx>x&&tx+wordWidth>x+width){tx=x;++line;if(line>=lines)break;}
        while(p<end){const TextGlyph *g=Font_TryLoadGlyph(FONT_SYSTEM,chars[p++]);for(int gy=0;gy<g->height;++gy)for(int gx=0;gx<g->width;++gx){unsigned n=tiled(g->gfx,2,gx,gy);if(n)fieldPut(dst,tx+gx,y+line*16+gy,rgba15(pal[palette*16+(n==1?15:14)]),255);}tx+=g->width;}
    }
}
static void fieldRasterText(FieldSurface dst,const charcode_t *text,unsigned count,unsigned width,int wrap,unsigned palette){
 if(wrap){fieldWrapped(dst,text,count,0,0,width,3,palette);return;}
 const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;Text_GenerateFontHalfRowLookupTable(1,0,2);unsigned tx=0;
 for(unsigned i=0;i<count;++i){charcode_t c=text[i];if(c==CHAR_FORMAT_ARG){const charcode_t *next=CharCode_SkipFormatArg(text+i);if(next<=text+i||next>text+count)break;i=(unsigned)(next-text)-1;continue;}const TextGlyph *g=Font_TryLoadGlyph(FONT_SYSTEM,c);if(tx+g->width>width)break;for(int y=0;y<g->height;++y)for(int x=0;x<g->width;++x){unsigned n=tiled(g->gfx,2,x,y);if(n)fieldPut(dst,tx+x,y,rgba15(pal[palette*16+(n==1?15:14)]),255);}tx+=g->width;}
}
static int fieldTextMatches(const FieldTextCache *e,const charcode_t *text,unsigned count,unsigned width,unsigned height,int wrap,uint32_t fg,uint32_t shadow){return count<=160&&e->pixels&&e->width==width&&e->height==height&&e->wrap==wrap&&e->count==count&&e->fg==fg&&e->shadow==shadow&&!memcmp(e->text,text,count*sizeof(charcode_t));}
static void fieldCachedText(FieldSurface dst,int slot,const charcode_t *text,unsigned count,int x,int y,unsigned width,unsigned height,int wrap,unsigned palette){
 const u16 *pal=(const u16 *)(uintptr_t)HW_BG_PLTT;uint32_t fg=rgba15(pal[palette*16+15]),shadow=rgba15(pal[palette*16+14]);
 int victim=slot;
 if(slot>=6){victim=6;for(int i=6;i<10;++i){if(fieldTextMatches(&sFieldText[i],text,count,width,height,wrap,fg,shadow)){victim=i;break;}if(sFieldText[i].used<sFieldText[victim].used)victim=i;}}
 FieldTextCache *e=&sFieldText[victim];
 int hit=count<=160&&fieldTextMatches(e,text,count,width,height,wrap,fg,shadow);
 uint32_t *temporary=NULL,*pixels=hit?e->pixels:NULL;
 if(!pixels){temporary=calloc(width*height,4u);if(!temporary){
   /* Allocation failure uses the same original raster into an offset surface. */
   if(wrap)fieldWrapped(dst,text,count,x,y,width,3,palette);
   else{Text_GenerateFontHalfRowLookupTable(1,0,2);int tx=x;for(unsigned i=0;i<count;++i){charcode_t c=text[i];if(c==CHAR_FORMAT_ARG){const charcode_t *next=CharCode_SkipFormatArg(text+i);if(next<=text+i||next>text+count)break;i=(unsigned)(next-text)-1;continue;}const TextGlyph *g=Font_TryLoadGlyph(FONT_SYSTEM,c);if(tx+g->width>x+(int)width)break;for(int yy=0;yy<g->height;++yy)for(int xx=0;xx<g->width;++xx){unsigned n=tiled(g->gfx,2,xx,yy);if(n)fieldPut(dst,tx+xx,y+yy,n==1?fg:shadow,255);}tx+=g->width;}}return;
  }
  FieldSurface local={temporary,width,height,{0,0,width,height}};fieldRasterText(local,text,count,width,wrap,palette);pixels=temporary;
  if(count<=160){free(e->pixels);memset(e,0,sizeof(*e));e->pixels=temporary;e->width=width;e->height=height;e->count=count;e->wrap=wrap;e->fg=fg;e->shadow=shadow;memcpy(e->text,text,count*sizeof(charcode_t));temporary=NULL;}
 }
 e->used=++sFieldTextTick;
 for(unsigned yy=0;yy<height;++yy)for(unsigned xx=0;xx<width;++xx){uint32_t c=pixels[yy*width+xx];if(c>>24)fieldPut(dst,x+xx,y+yy,c,255);}free(temporary);
}
void Vitanum_FieldBagFrame(BagController *c,int state){
    if(!c||!c->bgConfig||!Vitanum_FieldUIAllowed()){sFieldUI.active=0;return;}
    u64 paintStart=SDL_GetPerformanceCounter();
    FieldSurface dst=fieldBegin((uintptr_t)c,2);if(!dst.pixels)return;fieldBackdrop(dst,c->bgConfig,0);
    SpriteList *list=c->sprites[0]&&c->sprites[0]->sprite?c->sprites[0]->sprite->list:NULL;
    for(int priority=3;priority>=0;--priority){
        if(priority==2){
            /* Native list-window pixels: names/numbers/type markers and row animation.
             * Quantity/registered-item tail is right-anchored, never stretched. */
            Window *w=&c->windows[BAG_UI_WINDOW_ITEM_LIST];FieldSurface clip=dst;clip.clip=(FieldRect){110,8,222,124};
            fieldWindowRegion(clip,w,112,0,0,0,109,w->height*8);
            fieldWindowRegion(clip,w,305,0,109,0,w->width*8-109,w->height*8);
            Window *name=&c->windows[BAG_UI_WINDOW_POCKET_NAMES];
            /* The game maps only two rows of the 36x3 scrolling window into
             * this 96x16 viewport. Row three must not cover the POCKET trim. */
            FieldSurface nameClip=dst;nameClip.clip=(FieldRect){0,104,96,16};
            fieldWindowRegion(nameClip,name,0,104,96,0,96,16);
        }
        if(priority==0){
            Window *desc=&c->windows[BAG_UI_WINDOW_ITEM_DESCRIPTION];
            if(!c->hideDescription&&fieldWindowVisible(desc)){
                FieldSurface clip=dst;clip.clip=(FieldRect){0,144,340,48};
                BagApplicationPocket *p=&c->bagCtx->accessiblePockets[c->bagCtx->currPocketIdx];
                u32 index=c->itemList?ListMenu_GetIndexOfChoice(c->itemList,c->itemList->listPos+c->itemList->cursorPos):(u32)-2;
                int tmStatsVisible=0;
                if(p->pocketType==POCKET_TMHMS&&desc->pixels){
                    /* BagUI_PrintTMHMMoveStats prints "TYPE" starting at x=0, whereas
                     * BagUI_PrintItemDescription leaves x=0..31 empty for the item icon. */
                    for(int ty=0;ty<16&&!tmStatsVisible;++ty)
                        for(int tx=0;tx<32;++tx)
                            if(tiled(desc->pixels,desc->width,tx,ty)){tmStatsVisible=1;break;}
                }
                if(!tmStatsVisible&&index<(unsigned)p->listEntryCount&&p->items[index].item){
                    const charcode_t *chars;int length;subGetItemDescCached(p->items[index].item,HEAP_ID_BAG,&chars,&length);
                    clip.clip=(FieldRect){40,144,296,48};fieldCachedText(clip,6,chars,length,40,144,296,48,1,desc->palette);
                }else{
                    /* Never split a description/TM-stats window down the middle; keep all 256px unbroken. */
                    fieldWindowRegion(clip,desc,0,144,0,0,256,48);
                }
            }
            for(int i=BAG_UI_WINDOW_MSG_BOX;i<NUM_BAG_UI_WINDOWS;++i){
                Window *w=&c->windows[i];
                if(i==BAG_UI_WINDOW_POCKET_INDICATOR){fieldWindowRegion(dst,w,w->tilemapLeft*8,w->tilemapTop*8,0,0,w->width*8,w->height*8);continue;}
                int isMsg=(i==BAG_UI_WINDOW_MSG_BOX||i==BAG_UI_WINDOW_MSG_BOX_NARROW||i==BAG_UI_WINDOW_MSG_BOX_WIDE);
                fieldWindowFramed(dst,w,w->tilemapLeft*8+fieldPopupOffset(w->tilemapLeft*8,w->width*8),w->tilemapTop*8,isMsg);
            }
            Window *w=&c->itemActionsWindow;fieldWindowFramed(dst,w,w->tilemapLeft*8+fieldPopupOffset(w->tilemapLeft*8,w->width*8),w->tilemapTop*8,0);
        }
        if(list)for(Sprite *sp=list->sentinelData.prev;sp!=&list->sentinelData;sp=sp->prev)if(fieldSpritePriority(sp)==(unsigned)priority)fieldBagSprite(dst,c,sp);
    }
    fieldFinish(paintStart);
    (void)state;
}
void Vitanum_FieldBagInput(BagController *c,int state){
    int x,y;if(!Vitanum_FieldUITakeTouch((uintptr_t)c,&x,&y))return;
    int ready=state==1||state==14||state==16||state==23;
    if(ready&&c->itemList&&x>=110&&x<332&&y>=16&&y<128){
        unsigned row=y/16;ListMenu *menu=c->itemList;if(row>=menu->template.maxDisplay)return;
        unsigned pos=menu->listPos+row;if(pos>=menu->template.count)return;
        u32 choice=ListMenu_GetIndexOfChoice(menu,pos);if(choice==(u32)-3)return;
        menu->cursorPos=row;ListMenu_Draw(menu);if(menu->template.cursorCallback)menu->template.cursorCallback(menu,choice,0);
        ManagedSprite_SetPositionXY(c->sprites[BAG_SPRITE_ITEM_HIGHLIGHT],177,24+16*((int)row-1));
        gSystem.pressedKeys|=PAD_BUTTON_A;return;
    }
    if(ready&&x<104&&y>=88&&y<104){unsigned pocket=(x-7+5)/11;if(pocket<c->numPockets){const VitanumBagControls *v=Vitanum_BagControls();if(v->validTargets&(1u<<pocket)){gSystem.touchX=v->targets[pocket].x;gSystem.touchY=v->targets[pocket].y;gSystem.touchPressed=gSystem.touchHeld=1;}}return;}
    if((state==7||state==18)&&x>=280){if(y>=152&&y<168)gSystem.pressedKeys|=PAD_KEY_UP;else if(y>=168)gSystem.pressedKeys|=PAD_KEY_DOWN;return;}
    if((state==4||state==9||state==20)&&c->menu&&c->menu->template.window&&c->menu->lineHeight&&fieldWindowVisible(c->menu->template.window)){
        Window *w=c->menu->template.window;int left=w->tilemapLeft*8+fieldPopupOffset(w->tilemapLeft*8,w->width*8),top=w->tilemapTop*8;
        if(fieldInside((FieldRect){left,top,w->width*8,w->height*8},x,y)){unsigned row=(y-top)/c->menu->lineHeight;if(row<c->menu->template.ySize){c->menu->cursorPos=row;gSystem.pressedKeys|=PAD_BUTTON_A;}}
    }else if(!ready&&y>=144)gSystem.pressedKeys|=PAD_BUTTON_A;
}
