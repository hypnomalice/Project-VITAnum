/* Side-only copies of loaded native BG assets and FONT_SYSTEM glyphs. */
#include "menu_controls.h"
#include "vita_platform.h"
#include "mods/runtime.h"
#include "constants/heap.h"
#include "bg_window.h"
#include "font.h"
#include "text.h"
#include <stdio.h>
#include <string.h>
static uint32_t VitanumMenuRGBA(u16 color){
    return 0xff000000u|(color&31)*255/31|(((color>>5)&31)*255/31<<8)|(((color>>10)&31)*255/31<<16);
}
static unsigned VitanumMenuPixelIndex(BgConfig *bg,int x,int y,unsigned *entryOut){
    if(x<0 || x>=256 || y<0 || y>=256)return 0;
    const u16 *map=Bg_GetTilemapBuffer(bg,BG_LAYER_SUB_0);const u8 *tiles=Bg_GetCharPtr(BG_LAYER_SUB_0);
    unsigned entry=map[(y/8)*32+x/8];int px=x&7,py=y&7;
    if(entry&0x400)px=7-px;if(entry&0x800)py=7-py;
    if(entryOut)*entryOut=entry;
    return (tiles[(entry&1023)*32+py*4+px/2]>>((px&1)*4))&15;
}
static uint32_t VitanumMenuPixel(BgConfig *bg,int x,int y){
    unsigned entry=0,index=VitanumMenuPixelIndex(bg,x,y,&entry);
    const u16 *palette=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;
    return index?VitanumMenuRGBA(palette[(entry>>12)*16+index]):0;
}
typedef struct {BgConfig *bg;int l,t,r,b;VitanumTouchPoint target;} VitanumTargetCache;
static VitanumTargetCache sVitanumTargets[16];static unsigned sVitanumTargetNext;
static int VitanumMenuTarget(BgConfig *bg,int left,int top,int right,int bottom,VitanumTouchPoint *target){
    /* A cached point remains legal only while the original live pixel mask
     * still accepts it. Layout/owner changes cannot retarget a held contact. */
    for(unsigned i=0;i<16;++i){VitanumTargetCache *c=&sVitanumTargets[i];
        if(c->bg==bg&&c->l==left&&c->t==top&&c->r==right&&c->b==bottom){u16 mask=0xfffe;
            if(VitanumMenuPixelIndex(bg,c->target.x,c->target.y,NULL)&&Bg_DoesPixelAtXYMatchVal(bg,BG_LAYER_SUB_0,c->target.x,c->target.y,&mask)){*target=c->target;return 1;}
        }
    }

    int cx=(left+right)/2,cy=(top+bottom)/2,best=0x7fffffff;
    for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){
        int distance=(x-cx)*(x-cx)+(y-cy)*(y-cy);u16 mask=0xfffe;
        if(distance>=best || !VitanumMenuPixelIndex(bg,x,y,NULL) ||
            !Bg_DoesPixelAtXYMatchVal(bg,BG_LAYER_SUB_0,x,y,&mask))continue;
        best=distance;*target=(VitanumTouchPoint){x,y};
    }
    if(best!=0x7fffffff)sVitanumTargets[sVitanumTargetNext++%16]=(VitanumTargetCache){bg,left,top,right,bottom,*target};
    return best!=0x7fffffff;
}
static void VitanumMenuText(const String *text,VitanumViewport r,uint32_t ink){
    if(!text)return;
    VitanumMenuControls *view=Vitanum_MenuControls();Text_GenerateFontHalfRowLookupTable(1,0,2);
    const charcode_t *chars=String_GetData(text);unsigned count=String_Length(text);int width=0;
    for(unsigned i=0;i<count;++i)width+=Font_TryLoadGlyph(FONT_SYSTEM,chars[i])->width;
    int scale=width*2<=108?2:1,x=(120-width*scale)/2,y=r.y+r.height-16*scale-3;
    for(unsigned i=0;i<count;++i){
        const TextGlyph *glyph=Font_TryLoadGlyph(FONT_SYSTEM,chars[i]);
        for(int gy=0;gy<glyph->height;++gy)for(int gx=0;gx<glyph->width;++gx){
            unsigned value=(glyph->gfx[((gy/8)*2+gx/8)*32+(gy&7)*4+(gx&7)/2]>>((gx&1)*4))&15;
            if(!value)continue;
            for(int sy=0;sy<scale;++sy)for(int sx=0;sx<scale;++sx){
                int px=x+gx*scale+sx,py=y+gy*scale+sy;
                if(px>=4 && px<116 && py>=r.y && py<r.y+r.height)
                    view->pixels[py*240+(r.x?120:0)+px]=value==1?ink:(ink==0xffffffffu?0xff202020u:0xffc0c0c0u);
            }
        }
        x+=glyph->width*scale;
    }
}
static void VitanumMenuPaintCell(BgConfig *bg,unsigned cell,int iconX,int iconY,unsigned paletteIndex,
    int selected,int enabled,const String *label){
    VitanumMenuControls *v=Vitanum_MenuControls();VitanumViewport r;
    if(!Vitanum_MenuControlRect(cell,&r))return;
    const u16 *palette=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;int column=r.x?120:0;
    uint32_t background=VitanumMenuRGBA(palette[paletteIndex*16+1]);
    uint32_t border=VitanumMenuRGBA(palette[paletteIndex*16+2]);
    for(int y=r.y;y<r.y+r.height;++y)for(int x=2;x<118;++x){
        int edge=x<5 || x>=115 || y<r.y+3 || y>=r.y+r.height-3;
        v->pixels[y*240+column+x]=edge?(selected?0xffffffffu:border):background;
    }
    if(iconX>=0){
        int scale=!label && r.height>=88?2:1,size=40*scale;
        int y0=r.y+(r.height-(label?34:0)-size)/2;
        for(int y=0;y<size;++y)for(int x=0;x<size;++x){
            uint32_t color=VitanumMenuPixel(bg,iconX+x/scale,iconY+y/scale);
            if(color)v->pixels[(y0+y)*240+column+(120-size)/2+x]=color;
        }
    }
    unsigned luma=((background&255)*3+((background>>8)&255)*6+((background>>16)&255))/10;
    VitanumMenuText(label,r,luma<112?0xffffffffu:0xff101010u);
    if(!enabled)for(int y=r.y;y<r.y+r.height;++y)for(int x=2;x<118;++x){
        uint32_t *pixel=&v->pixels[y*240+column+x];*pixel=0xff000000u|((*pixel&0xfefefeu)>>1);
    }
}
static void VitanumMenuPaintPads(BgConfig *bg,unsigned first,unsigned enabled,enum HeapID heap){
    static const char *labels[]={"Up","Down","Left","Right","Confirm","Back"};
    for(unsigned i=0;i<6;++i){
        String *label=Mods_StringFromUtf8(labels[i],heap);
        VitanumMenuPaintCell(bg,first+i,-1,0,1,0,(enabled>>i)&1,label);if(label)String_Free(label);
    }
}
static void VitanumMenuSetPads(VitanumMenuAction *actions,unsigned first){
    static const unsigned buttons[]={0x40,0x80,0x20,0x10,1,2};
    for(unsigned i=0;i<6;++i)actions[first+i]=(VitanumMenuAction){VITANUM_MENU_PAD,buttons[i],{0,0}};
}
static void VitanumMenuSnapshot(const char *json){
    if(!Vitanum_QAEnabled())return;FILE *request=fopen("qa-menu.request","rb");if(!request)return;fclose(request);
    FILE *file=fopen("qa-menu.json.pending","w");if(!file)return;
    fputs(json,file);int ok=!ferror(file);ok=fclose(file)==0 && ok;
    if(ok){remove("qa-menu.json");if(rename("qa-menu.json.pending","qa-menu.json")==0)remove("qa-menu.request");}
}
