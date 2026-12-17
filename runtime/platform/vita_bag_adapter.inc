/* Included after the original Bag coordinate tables. The original application
 * still owns item lists, validation, tasks, callbacks and pocket animation. */
#include "bag_controls.h"
#include "field_ui.h"
#include "battle_controls.h"
#include "vita_platform.h"
#include "mods/runtime.h"
#include <stdio.h>

static unsigned VitanumBagPixelIndex(BagController *c,int x,int y,unsigned *entryOut) {
    const u16 *map=Bg_GetTilemapBuffer(c->bgConfig,BG_LAYER_SUB_0);
    const u8 *tiles=Bg_GetCharPtr(BG_LAYER_SUB_0);
    unsigned entry=map[(y/8)*32+x/8];int px=x&7,py=y&7;
    if(entry&0x400)px=7-px;if(entry&0x800)py=7-py;
    if(entryOut)*entryOut=entry;
    return (tiles[(entry&1023)*32+py*4+px/2]>>((px&1)*4))&15;
}
static u32 VitanumBagRGBA(u16 c) {
    return 0xff000000u|(c&31)*255/31|(((c>>5)&31)*255/31<<8)|(((c>>10)&31)*255/31<<16);
}
static u32 VitanumBagPixel(BagController *c,int x,int y) {
    unsigned entry,index=VitanumBagPixelIndex(c,x,y,&entry);
    const u16 *palette=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;
    return index?VitanumBagRGBA(palette[(entry>>12)*16+index]):0;
}
static void VitanumBagText(VitanumBagControls *view,const char *label,VitanumViewport r) {
    String *text=Mods_StringFromUtf8(label,HEAP_ID_BAG);
    if(!text)return;
    Text_GenerateFontHalfRowLookupTable(1,0,2);
    const charcode_t *chars=String_GetData(text);unsigned count=String_Length(text);int width=0;
    for(unsigned i=0;i<count;++i)width+=Font_TryLoadGlyph(FONT_SYSTEM,chars[i])->width;
    int scale=width*2<=108?2:1,x=(120-width*scale)/2,y=r.y+r.height-16*scale-3;
    for(unsigned i=0;i<count;++i) {
        const TextGlyph *glyph=Font_TryLoadGlyph(FONT_SYSTEM,chars[i]);
        for(int gy=0;gy<glyph->height;++gy)for(int gx=0;gx<glyph->width;++gx) {
            unsigned value=(glyph->gfx[((gy/8)*2+gx/8)*32+(gy&7)*4+(gx&7)/2]>>((gx&1)*4))&15;
            if(!value)continue;
            for(int sy=0;sy<scale;++sy)for(int sx=0;sx<scale;++sx) {
                int px=x+gx*scale+sx,py=y+gy*scale+sy;
                if(px>=4 && px<116 && py>=r.y && py<r.y+r.height)
                    view->pixels[py*240+(r.x?120:0)+px]=value==1?0xff101010u:0xffc0c0c0u;
            }
        }
        x+=glyph->width*scale;
    }
    String_Free(text);
}
static void VitanumBagPaint(BagController *c,int state) {
    VitanumBagControls *v=Vitanum_BagControls();memset(v->pixels,0,sizeof(v->pixels));v->validTargets=0;
    if(state==BAG_APP_STATE_WAIT_INITIAL_SCREEN_FADE || state==BAG_APP_STATE_EXIT){++v->revision;return;}
    const TouchScreenRect *rects=sPocketButtonCoordLists[c->numPockets].buttonTouchRect;
    const u16 *palette=(const u16 *)(uintptr_t)HW_DB_BG_PLTT;
    for(unsigned cell=0;cell<c->numPockets+4;++cell) {
        VitanumViewport r;if(!Vitanum_BagControlRect(cell,&r))continue;
        int action=Vitanum_BagControlAction(cell),enabled=(v->allowed>>action)&1,column=r.x?120:0;
        u32 background=VitanumBagRGBA(palette[3*16+1]);
        for(int y=r.y;y<r.y+r.height;++y)for(int x=2;x<118;++x) {
            u32 color=background;
            if(x==2 || x==117 || y==r.y || y==r.y+r.height-1)color=VitanumBagRGBA(palette[3*16+2]);
            v->pixels[y*240+column+x]=color;
        }
        if(action<8) {
            const TouchScreenRect *source=&rects[action];
            int left=source->rect.left,top=source->rect.top,centerX=(source->rect.left+source->rect.right)/2;
            int centerY=(source->rect.top+source->rect.bottom)/2,best=0x7fffffff;
            for(int y=source->rect.top;y<source->rect.bottom;++y)for(int x=source->rect.left;x<source->rect.right;++x) {
                int distance=(x-centerX)*(x-centerX)+(y-centerY)*(y-centerY);
                if(distance>=best || !VitanumBagPixelIndex(c,x,y,NULL))continue;
                u16 mask=(u16)~1;
                if(!Bg_DoesPixelAtXYMatchVal(c->bgConfig,BG_LAYER_SUB_0,x,y,&mask))continue;
                best=distance;v->targets[action]=(VitanumTouchPoint){x,y};v->validTargets|=1u<<action;
            }
            for(int y=0;y<80;++y)for(int x=0;x<80;++x) {
                u32 color=VitanumBagPixel(c,left+x/2,top+y/2);
                int py=r.y+(r.height-80)/2+y;
                if(color)v->pixels[py*240+column+20+x]=color;
            }
        } else {
            /* Original Bag dial button, plus port-control labels in ROM font. */
            for(int y=0;y<48;++y)for(int x=0;x<48;++x) {
                u32 color=VitanumBagPixel(c,104+x,56+y);
                if(color)v->pixels[(r.y+4+y)*240+column+36+x]=color;
            }
            static const char *labels[]={"Up","Down","Confirm","Back"};
            VitanumBagText(v,labels[action-8],r);
        }
        if(!enabled)for(int y=r.y;y<r.y+r.height;++y)for(int x=2;x<118;++x) {
            uint32_t *pixel=&v->pixels[y*240+column+x];*pixel=0xff000000u|((*pixel&0xfefefeu)>>1);
        }
    }
    ++v->revision;
}
static void VitanumBagFindTargets(BagController *c){
    VitanumBagControls *v=Vitanum_BagControls();const TouchScreenRect *rects=sPocketButtonCoordLists[c->numPockets].buttonTouchRect;
    for(unsigned i=0;i<c->numPockets;++i){const TouchScreenRect *r=&rects[i];VitanumTouchPoint p=v->targets[i];u16 mask=0xfffe;
        if((v->validTargets&(1u<<i))&&p.x>=r->rect.left&&p.x<r->rect.right&&p.y>=r->rect.top&&p.y<r->rect.bottom&&VitanumBagPixelIndex(c,p.x,p.y,NULL)&&Bg_DoesPixelAtXYMatchVal(c->bgConfig,BG_LAYER_SUB_0,p.x,p.y,&mask))continue;
        v->validTargets&=~(1u<<i);
        int cx=(r->rect.left+r->rect.right)/2,cy=(r->rect.top+r->rect.bottom)/2;
        int maxR=(r->rect.right-r->rect.left)>(r->rect.bottom-r->rect.top)?(r->rect.right-r->rect.left):(r->rect.bottom-r->rect.top);
        int found=0;
        for(int rad=0;rad<=maxR&&!found;++rad){
            int y0=cy-rad,y1=cy+rad,x0=cx-rad,x1=cx+rad;
            for(int y=y0;y<=y1&&!found;++y){
                if(y<r->rect.top||y>=r->rect.bottom)continue;
                int xStep=(y==y0||y==y1||rad==0)?1:(rad*2);
                for(int x=x0;x<=x1;x+=xStep){
                    if(x<r->rect.left||x>=r->rect.right)continue;
                    if(!VitanumBagPixelIndex(c,x,y,NULL))continue;
                    if(!Bg_DoesPixelAtXYMatchVal(c->bgConfig,BG_LAYER_SUB_0,x,y,&mask))continue;
                    v->targets[i]=(VitanumTouchPoint){x,y};v->validTargets|=1u<<i;found=1;break;
                }
            }
        }
    }
}
static void VitanumBagFrame(BagController *c,int state) {
    int pocketsReady=state==BAG_APP_STATE_WAIT_SELECT_ITEM_GENERAL || state==BAG_APP_STATE_SELECT_ITEM_TO_GIVE ||
        state==BAG_APP_STATE_SELECT_ITEM_TO_SELL || state==BAG_APP_STATE_SELECT_ITEM_GARDENING;
    int buttonsReady=state!=BAG_APP_STATE_WAIT_INITIAL_SCREEN_FADE && state!=BAG_APP_STATE_SWITCH_POCKET && state!=BAG_APP_STATE_EXIT;
    unsigned allowed=pocketsReady && c->numPockets>1?(1u<<c->numPockets)-1:0;
    if(buttonsReady)allowed|=(1u<<8)|(1u<<9)|(1u<<10);
    if(buttonsReady && c->bagCtx->mode!=BAG_MODE_POFFIN_MULTIPLAYER)allowed|=1u<<11;
    int changed=Vitanum_BagControlsOpen((uintptr_t)c,state,c->numPockets,c->bagCtx->currPocketIdx,allowed,
        pocketsReady || state==BAG_APP_STATE_SWITCH_POCKET);
    Vitanum_FieldBagFrame(c,state);
    static int hadWide;int wide=Vitanum_FieldUIActive();
    if(wide){if(pocketsReady||state==BAG_APP_STATE_SWITCH_POCKET)VitanumBagFindTargets(c);}
    else if(changed||hadWide||state==BAG_APP_STATE_SWITCH_POCKET)VitanumBagPaint(c,state);
    hadWide=wide;
    if(Vitanum_QAEnabled()) {
        FILE *request=fopen("qa-bag.request","rb");
        if(request) {
            fclose(request);FILE *out=fopen("qa-bag.json.pending","w");
            if(out){
                VitanumBagControls *v=Vitanum_BagControls();
                BagApplicationPocket *p=&c->bagCtx->accessiblePockets[c->bagCtx->currPocketIdx];
                fprintf(out,"{\"state\":%d,\"mode\":%u,\"pockets\":%u,\"pocketIndex\":%u,\"pocketType\":%u,\"selectedItem\":%u,\"cursor\":%u,\"scroll\":%u,\"entries\":%u,\"allowed\":%u,\"validTargets\":%u}\n",
                    state,c->bagCtx->mode,c->numPockets,c->bagCtx->currPocketIdx,p->pocketType,c->bagCtx->selectedItem,p->cursorPos,p->cursorScroll,p->listEntryCount,v->allowed,v->validTargets);
                int ok=!ferror(out);ok=fclose(out)==0 && ok;
                if(ok){remove("qa-bag.json");if(rename("qa-bag.json.pending","qa-bag.json")==0)remove("qa-bag.request");}
            }
        }
    }
}
