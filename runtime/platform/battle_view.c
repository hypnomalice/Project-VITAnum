/* 100% Official-ROM-Asset 16:9 PokÃ©mon Platinum Battle Command & Move Bar (960x112)
 * + 6 Vertical Party PokÃ©balls (32x168) blitted directly from Platinum's ROM NARCs. */
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL_timer.h>
#include "battle/battle_subscreen.h"
#include "battle/battle_system.h"
#include "battle_controls.h"
#include "constants/charcode.h"
#include "constants/narc.h"
#include "bg_window.h"
#include "font.h"
#include "graphics.h"
#include "heap.h"
#include "message.h"
#include "message_util.h"
#include "mods/runtime.h"
#include "move_table.h"
#include "palette.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "system.h"
#include "text.h"
#include "type_icon.h"
#include "first_run_settings.h"
#include "vita_platform.h"
#include "dev_tools.h"
#include "res/text/bank/battle_strings.h"

#include "perf_cache.inc"

static unsigned sPaintRevision;
static unsigned sOrbitPaintMode, sOrbitPaintAllowed;
static uintptr_t sOrbitPaintOwner;
static int sOrbitPaintMenu;
static MoveSelectData sOrbitPaintMoves;
static MoveSelectData sPaintMoves;
static TargetSelectData sPaintTargets;
static BattleSubscreen *sLabelOwner;
static charcode_t sLabels[13][256];
static unsigned sLabelLengths[13],sLabelRevision,sPaintLabelRevision;

void Vitanum_BattleResetLabels(BattleSubscreen *b) {
    sLabelOwner=b;memset(sLabelLengths,0,sizeof(sLabelLengths));++sLabelRevision;
}
void Vitanum_BattleCaptureLabel(BattleSubscreen *b,int index,const String *text) {
    if (!text || index<0 || index>=13) return;
    if (sLabelOwner!=b) Vitanum_BattleResetLabels(b);
    const charcode_t *p=String_GetData(text),*end=p+String_Length(text);
    unsigned count=0;
    while (p<end && count<255) {
        if (*p==CHAR_FORMAT_ARG) {
            const charcode_t *next=CharCode_SkipFormatArg(p);
            if (next<=p || next>end) break;
            p=next;
        } else {
            charcode_t c=*p++;
            if (c==CHAR_CR) c=CHAR_SPACE;
            sLabels[index][count++]=c;
        }
    }
    sLabels[index][count]=CHAR_EOS;sLabelLengths[index]=count;++sLabelRevision;
}

static inline uint32_t abgr(uint8_t r,uint8_t g,uint8_t b) {
    return 0xFF000000u|((uint32_t)b<<16)|((uint32_t)g<<8)|(uint32_t)r;
}
static inline uint32_t rgba15(u16 c) {
    return 0xFF000000u|((c&31)*255/31)|(((c>>5&31)*255/31)<<8)|(((c>>10&31)*255/31)<<16);
}
static unsigned tiled(const u8 *pixels,int tileWidth,int x,int y) {
    unsigned byte=pixels[((y/8)*tileWidth+x/8)*32+(y%8)*4+(x%8)/2];
    return (byte>>((x&1)*4))&15;
}

static void fillRectBuf(uint32_t *buf,int bw,int bh,int x,int y,int w,int h,uint32_t col) {
    int x0=x<0?0:x, y0=y<0?0:y;
    int x1=x+w>bw?bw:x+w;
    int y1=y+h>bh?bh:y+h;
    for (int py=y0;py<y1;++py) {
        uint32_t *row=buf+py*bw;
        for (int px=x0;px<x1;++px) row[px]=col;
    }
}
static void fillRect(uint32_t *buf,int x,int y,int w,int h,uint32_t col) {
    fillRectBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,x,y,w,h,col);
}
static void fillCircle(uint32_t *buf,int bw,int bh,int cx,int cy,int r,uint32_t col) {
    int r2=r*r;
    for (int dy=-r;dy<=r;++dy) {
        int py=cy+dy;
        if (py<0 || py>=bh) continue;
        uint32_t *row=buf+py*bw;
        for (int dx=-r;dx<=r;++dx) {
            int px=cx+dx;
            if (px>=0 && px<bw && dx*dx+dy*dy<=r2) row[px]=col;
        }
    }
}

/* Dark Platinum beveled frame (#232A30 interior, #12161A outer, #4A545E inner bevel) */
static void drawDarkPlatinumBox(uint32_t *buf,int x,int y,int w,int h) {
    fillRect(buf,x,y,w,h,abgr(0x12,0x16,0x1A));
    fillRect(buf,x+2,y+2,w-4,h-4,abgr(0x4A,0x54,0x5E));
    fillRect(buf,x+4,y+4,w-8,h-8,abgr(0x23,0x2A,0x30));
    fillRect(buf,x+4,y+4,w-8,2,abgr(0x36,0x3F,0x48));
}

/* Dark Platinum beveled button with 8px left accent bar and crisp gold selection border */
static void drawDarkPlatinumButton(uint32_t *buf,int x,int y,int w,int h,uint32_t accent,int selected,int dim) {
    if (selected) {
        fillRect(buf,x-3,y-3,w+6,h+6,abgr(0x18,0x1C,0x18));
        fillRect(buf,x-2,y-2,w+4,h+4,abgr(0xF8,0xD0,0x30));
    }
    fillRect(buf,x,y,w,h,abgr(0x10,0x14,0x18));
    if (dim) {
        fillRect(buf,x+2,y+2,w-4,h-4,abgr(0x1A,0x20,0x25));
        fillRect(buf,x+2,y+2,8,h-4,abgr(0x38,0x40,0x48));
        return;
    }
    int midH=(h-4)/2;
    fillRect(buf,x+2,y+2,w-4,midH,abgr(0x32,0x3B,0x44));
    fillRect(buf,x+2,y+2+midH,w-4,h-4-midH,abgr(0x23,0x2B,0x32));
    fillRect(buf,x+2,y+2,w-4,2,abgr(0x48,0x54,0x60));
    fillRect(buf,x+2,y+h-4,w-4,2,abgr(0x16,0x1B,0x20));
    fillRect(buf,x+2,y+2,8,h-4,accent);
}

/* Crisp 16x16 PokÃ©ball icon inside the Dark Platinum Action Select panel */
static void drawDockPokeball(uint32_t *buf,int cx,int cy,uint8_t st) {
    if (st==0) {
        fillCircle(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,cx,cy,7,abgr(0x14,0x18,0x1C));
        fillCircle(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,cx,cy,5,abgr(0x44,0x4C,0x54));
        return;
    }
    uint32_t topCol=(st==1)?abgr(0xE0,0x38,0x38):(st==2)?abgr(0xE0,0x98,0x28):abgr(0x68,0x68,0x70);
    uint32_t botCol=(st==3)?abgr(0x88,0x88,0x90):abgr(0xF4,0xF4,0xF0);
    fillCircle(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,cx,cy,8,abgr(0x14,0x18,0x1C));
    for (int dy=-6;dy<=6;++dy) {
        for (int dx=-6;dx<=6;++dx) {
            if (dx*dx+dy*dy>36) continue;
            int px=cx+dx, py=cy+dy;
            if (px<0 || px>=VITANUM_DOCK_WIDTH || py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
            buf[py*VITANUM_DOCK_WIDTH+px]=(dy<0)?topCol:(dy>1)?botCol:abgr(0x14,0x18,0x1C);
        }
    }
    fillCircle(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,cx,cy,3,abgr(0x14,0x18,0x1C));
    fillCircle(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,cx,cy,1,abgr(0xF8,0xF8,0xF8));
}

/* Authentic PokÃ©mon Platinum Type accent colors for the 8px Move Card left bar */
static uint32_t typeAccentColor(int t) {
    static const uint32_t cols[18]={
        0xFF889898u, /* 0: Normal  (#989888) */
        0xFF3840C8u, /* 1: Fight   (#C84038) */
        0xFFE89078u, /* 2: Flying  (#7890E8) */
        0xFFA048A0u, /* 3: Poison  (#A048A0) */
        0xFF48A0C8u, /* 4: Ground  (#C8A048) */
        0xFF4090B0u, /* 5: Rock    (#B09040) */
        0xFF30A890u, /* 6: Bug     (#90A830) */
        0xFF985870u, /* 7: Ghost   (#705898) */
        0xFFB0A098u, /* 8: Steel   (#98A0B0) */
        0xFF889898u, /* 9: Mystery */
        0xFF3060E8u, /* 10: Fire   (#E86030) */
        0xFFF09038u, /* 11: Water  (#3890F0) */
        0xFF48B848u, /* 12: Grass  (#48B848) */
        0xFF28C0E8u, /* 13: Elec   (#E8C028) */
        0xFF8858E8u, /* 14: Psych  (#E85888) */
        0xFFE0C868u, /* 15: Ice    (#68C8E0) */
        0xFFE05068u, /* 16: Dragon (#6850E0) */
        0xFF485868u  /* 17: Dark   (#685848) */
    };
    return (t>=0 && t<18) ? cols[t] : abgr(0x98,0x98,0x88);
}

/* Sample a single pixel from Platinum's live Main BG1 256x48 battle dialogue window (ty=18..23) */
static uint32_t sampleLiveBg1WindowPixel(const u8 *bgVram,u32 tilesetAddr,const u16 *bg1Map,const u16 *mainPal,int sx,int sy) {
    int tx=sx>>3, ty=18+(sy>>3);
    if (tx<0 || tx>=32 || ty<18 || ty>=24) return 0;
    u16 entry=bg1Map[ty*32+tx];
    unsigned tileIdx=entry&0x3FFu;
    int lx=sx&7, ly=sy&7;
    if (entry&0x0400u) lx=7-lx;
    if (entry&0x0800u) ly=7-ly;
    unsigned palSlot=(entry>>12)&0xFu;
    u32 addr=(tilesetAddr + tileIdx*32u + (u32)ly*4u + (u32)(lx>>1)) & 0x7FFFFu;
    unsigned colorIdx=(bgVram[addr]>>((lx&1)*4))&0xFu;
    if (!colorIdx) return 0;
    return rgba15(mainPal[palSlot*16u+colorIdx]);
}

/* 9-slice Platinum's ACTUAL live BG1 battle window frame (outer 16x8 border @ 2x + live interior fill).
 * Caches the 256x48 BG1 window pixels whenever BG1 is populated so it stays 100% real even if BG1 clears during Moves! */
static void drawRealPlatinumBg1Window(BattleSubscreen *b,uint32_t *buf,int x,int y,int w,int h) {
    static uint32_t sCachedBg1Box[256 * 48];
    static int sCachedBg1Valid = 0;
    const u16 *bg1Map=(const u16 *)Bg_GetTilemapBuffer(BattleSystem_GetBgConfig(b->battleSys),1);
    const u16 *mainPal=PaletteData_GetUnfadedBuffer(BattleSystem_GetPaletteData(b->battleSys),PLTTBUF_MAIN_BG);
    if (bg1Map && mainPal) {
        const u8 *bgVram=(const u8 *)HW_BG_VRAM;
        u32 dispcnt=reg_GX_DISPCNT;
        u16 bg1cnt=reg_G2_BG1CNT;
        u32 tilesetAddr=((dispcnt&0x07000000u)>>8)+((bg1cnt&0x003Cu)<<12);
        /* Check if BG1 actually has window frame tiles drawn at (4,4) and (16,8) before refreshing cache */
        uint32_t probeCorner=sampleLiveBg1WindowPixel(bgVram,tilesetAddr,bg1Map,mainPal,4,4);
        uint32_t probeInner=sampleLiveBg1WindowPixel(bgVram,tilesetAddr,bg1Map,mainPal,16,8);
        if (probeCorner && probeInner) {
            for (int sy=0;sy<48;++sy) {
                for (int sx=0;sx<256;++sx) {
                    sCachedBg1Box[sy*256+sx]=sampleLiveBg1WindowPixel(bgVram,tilesetAddr,bg1Map,mainPal,sx,sy);
                }
            }
            sCachedBg1Valid=1;
        }
    }
    if (!sCachedBg1Valid || !buf || w<=0 || h<=0) return;
    uint32_t fillCol=sCachedBg1Box[8*256+16];
    const int srcW=256, srcH=48;
    const int bdrX=16, bdrY=8;
    const int dstBX=bdrX*2, dstBY=bdrY*2;
    for (int dy=0;dy<h;++dy) {
        int py=y+dy;
        if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
        int inYMid=(dy>=dstBY && dy<h-dstBY);
        int sy;
        if (dy<dstBY) sy=dy>>1;
        else if (dy>=h-dstBY) sy=srcH-bdrY+((dy-(h-dstBY))>>1);
        else sy=bdrY+(((dy-dstBY)>>1)%(srcH-bdrY*2));
        uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
        for (int dx=0;dx<w;++dx) {
            int px=x+dx;
            if (px<0 || px>=VITANUM_DOCK_WIDTH) continue;
            if (inYMid && dx>=dstBX && dx<w-dstBX) {
                row[px]=fillCol;
                continue;
            }
            int sx;
            if (dx<dstBX) sx=dx>>1;
            else if (dx>=w-dstBX) sx=srcW-bdrX+((dx-(w-dstBX))>>1);
            else sx=bdrX+(((dx-dstBX)>>1)%(srcW-bdrX*2));
            uint32_t c=sCachedBg1Box[sy*256+sx];
            if (c) row[px]=c;
        }
    }
}

/* Official Platinum corner selection brackets */
static void drawCornerBrackets(uint32_t *buf,int x,int y,int w,int h,uint32_t outer,uint32_t inner) {
    const int len=12;
    fillRect(buf,x,y,len,4,outer); fillRect(buf,x,y,4,len,outer);
    fillRect(buf,x+1,y+1,len-2,2,inner); fillRect(buf,x+1,y+1,2,len-2,inner);
    fillRect(buf,x+w-len,y,len,4,outer); fillRect(buf,x+w-4,y,4,len,outer);
    fillRect(buf,x+w-len+1,y+1,len-2,2,inner); fillRect(buf,x+w-3,y+1,2,len-2,inner);
    fillRect(buf,x,y+h-4,len,4,outer); fillRect(buf,x,y+h-len,4,len,outer);
    fillRect(buf,x+1,y+h-3,len-2,2,inner); fillRect(buf,x+1,y+h-len+1,2,len-2,inner);
    fillRect(buf,x+w-len,y+h-4,len,4,outer); fillRect(buf,x+w-4,y+h-len,4,len,outer);
    fillRect(buf,x+w-len+1,y+h-3,len-2,2,inner); fillRect(buf,x+w-3,y+h-len+1,2,len-2,inner);
}

/* Sample a single pixel from an official DS 4bpp tilemap + NCGR tileset + 16x16 RGBA15 palette */
static uint32_t sampleSubscreenTilemap(const u8 *tiles,u32 tileBytes,const u16 *tilemap,
    const u16 *palBuf,int px,int py,int palOverride)
{
    int tx=px>>3, ty=py>>3;
    if (tx<0 || tx>=32 || ty<0 || ty>=32) return 0;
    u16 entry=tilemap[ty*32+tx];
    unsigned tileIdx=entry&0x3FFu;
    unsigned hflip=(entry>>10)&1u;
    unsigned vflip=(entry>>11)&1u;
    unsigned palSlot=(palOverride>=0) ? (unsigned)palOverride : ((entry>>12)&0xFu);
    if ((tileIdx+1)*32u>tileBytes) return 0;
    int lx=px&7, ly=py&7;
    if (hflip) lx=7-lx;
    if (vflip) ly=7-ly;
    u8 byte=tiles[tileIdx*32u+ly*4u+(lx>>1)];
    unsigned colorIdx=(byte>>((lx&1)*4))&0xFu;
    if (!colorIdx) return 0;
    return rgba15(palBuf[palSlot*16u+colorIdx]);
}

/* 9-slice blitter into any RGBA buffer (bw x bh) for official Platinum ROM buttons & move cards. */
static void blitOfficialButton9SliceBuf(uint32_t *buf,int bw,int bh,const u8 *tiles,u32 tileBytes,
    const u16 *tilemap,const u16 *palBuf,
    int srcX,int srcY,int srcW,int srcH,int borderX,int borderY,
    int dstX,int dstY,int dstW,int dstH,int palOverride,int dim)
{
    int dstBX=borderX*2, dstBY=borderY*2;
    if (dstBX*2>dstW) dstBX=dstW/2;
    if (dstBY*2>dstH) dstBY=dstH/2;
    int srcMidW=srcW-borderX*2, srcMidH=srcH-borderY*2;
    int dstMidW=dstW-dstBX*2, dstMidH=dstH-dstBY*2;
    if (srcMidW<1) srcMidW=1;
    if (srcMidH<1) srcMidH=1;
    if (dstMidW<1) dstMidW=1;
    if (dstMidH<1) dstMidH=1;

    for (int dy=0;dy<dstH;++dy) {
        int py=dstY+dy;
        if (py<0 || py>=bh) continue;
        int sy;
        if (dy<dstBY) sy=srcY+(dy*borderY)/dstBY;
        else if (dy>=dstH-dstBY) sy=srcY+srcH-borderY+((dy-(dstH-dstBY))*borderY)/dstBY;
        else sy=srcY+borderY+((dy-dstBY)*srcMidH)/dstMidH;
        uint32_t *row=buf+py*bw;
        for (int dx=0;dx<dstW;++dx) {
            int px=dstX+dx;
            if (px<0 || px>=bw) continue;
            int sx;
            if (dx<dstBX) sx=srcX+(dx*borderX)/dstBX;
            else if (dx>=dstW-dstBX) sx=srcX+srcW-borderX+((dx-(dstW-dstBX))*borderX)/dstBX;
            else sx=srcX+borderX+((dx-dstBX)*srcMidW)/dstMidW;
            uint32_t c=sampleSubscreenTilemap(tiles,tileBytes,tilemap,palBuf,sx,sy,palOverride);
            if (!c) continue;
            if (dim) {
                uint8_t r=(uint8_t)(((c&0xFF)*5)/12);
                uint8_t g=(uint8_t)((((c>>8)&0xFF)*5)/12);
                uint8_t b=(uint8_t)((((c>>16)&0xFF)*5)/12);
                c=abgr(r,g,b);
            }
            row[px]=c;
        }
    }
}

static void drawCharsFontBuf(uint32_t *buf,int bw,int bh,enum Font font,const charcode_t *chars,unsigned count,
    int x,int y,int maxX,int scale,uint32_t fg,uint32_t shadow,int drawShadow)
{
    Text_GenerateFontHalfRowLookupTable(1,0,2);
    for (unsigned i=0;i<count;++i) {
        charcode_t ch=chars[i];
        if (ch==CHAR_EOS) break;
        if (ch==CHAR_CR) ch=CHAR_SPACE;
        const TextGlyph *g=Font_TryLoadGlyph(font,ch);
        if (x+g->width*scale>maxX) break;
        for (int gy=0;gy<g->height;++gy) {
            for (int gx=0;gx<g->width;++gx) {
                unsigned c=tiled(g->gfx,2,gx,gy);
                if (!c) continue;
                if (c!=1 && !drawShadow) continue;
                uint32_t col=(c==1)?fg:shadow;
                for (int sy=0;sy<scale;++sy) {
                    int py=y+gy*scale+sy;
                    if (py<0 || py>=bh) continue;
                    uint32_t *row=buf+py*bw;
                    for (int sx=0;sx<scale;++sx) {
                        int px=x+gx*scale+sx;
                        if (px>=0 && px<maxX && px<bw) row[px]=col;
                    }
                }
            }
        }
        x+=g->width*scale;
    }
}

static void drawWrappedLinesScale(uint32_t *buf,const charcode_t *chars,unsigned len,
    int x,int y,int maxW,int lineH,int maxLines,int scale,uint32_t fg,uint32_t shadow)
{
    unsigned start=0;
    for (int line=0;line<maxLines && start<len;++line) {
        while (start<len && (chars[start]==CHAR_SPACE || chars[start]==CHAR_CR)) ++start;
        if (start>=len || chars[start]==CHAR_EOS) break;
        int w=0;
        unsigned i=start, lastBreak=start;
        while (i<len && chars[i]!=CHAR_EOS) {
            charcode_t c=chars[i];
            if (c==CHAR_CR) c=CHAR_SPACE;
            int cw=Font_TryLoadGlyph(FONT_SYSTEM,c)->width*scale;
            if (w+cw>maxW && i>start) {
                if (lastBreak>start && line<maxLines-1) i=lastBreak;
                break;
            }
            w+=cw;
            if (c==CHAR_SPACE) lastBreak=i;
            ++i;
        }
        drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SYSTEM,
            chars+start,i-start,x,y+line*lineH,x+maxW,scale,fg,shadow,1);
        start=i;
    }
}

static void blitOfficialButton9Slice(uint32_t *buf,const u8 *tiles,u32 tileBytes,
    const u16 *tilemap,const u16 *palBuf,
    int srcX,int srcY,int srcW,int srcH,int borderX,int borderY,
    int dstX,int dstY,int dstW,int dstH,int palOverride,int dim)
{
    int dstBX=borderX, dstBY=borderY;
    if (dstBX*2>dstW) dstBX=dstW/2;
    if (dstBY*2>dstH) dstBY=dstH/2;
    int srcMidW=srcW-borderX*2, srcMidH=srcH-borderY*2;
    int dstMidW=dstW-dstBX*2, dstMidH=dstH-dstBY*2;
    if (srcMidW<1) srcMidW=1;
    if (srcMidH<1) srcMidH=1;
    if (dstMidW<1) dstMidW=1;
    if (dstMidH<1) dstMidH=1;

    for (int dy=0;dy<dstH;++dy) {
        int py=dstY+dy;
        if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
        int sy;
        if (dy<dstBY) sy=srcY+(dy*borderY)/dstBY;
        else if (dy>=dstH-dstBY) sy=srcY+srcH-borderY+((dy-(dstH-dstBY))*borderY)/dstBY;
        else sy=srcY+borderY+((dy-dstBY)*srcMidH)/dstMidH;
        uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
        for (int dx=0;dx<dstW;++dx) {
            int px=dstX+dx;
            if (px<0 || px>=VITANUM_DOCK_WIDTH) continue;
            int sx;
            if (dx<dstBX) sx=srcX+(dx*borderX)/dstBX;
            else if (dx>=dstW-dstBX) sx=srcX+srcW-borderX+((dx-(dstW-dstBX))*borderX)/dstBX;
            else sx=srcX+borderX+((dx-dstBX)*srcMidW)/dstMidW;
            uint32_t c=sampleSubscreenTilemap(tiles,tileBytes,tilemap,palBuf,sx,sy,palOverride);
            if (!c) continue;
            if (dim) {
                uint8_t r=(uint8_t)(((c&255)*5)/10);
                uint8_t g=(uint8_t)((((c>>8)&255)*5)/10);
                uint8_t bl=(uint8_t)((((c>>16)&255)*5)/10);
                c=abgr(r,g,bl);
            }
            row[px]=c;
        }
    }
}

static int measureCharsFont(enum Font font,const charcode_t *chars,unsigned count,int scale) {
    int width=0;
    for (unsigned i=0;i<count;++i) {
        if (chars[i]==CHAR_EOS) break;
        if (chars[i]==CHAR_CR) { width+=4*scale; continue; }
        width+=Font_TryLoadGlyph(font,chars[i])->width*scale;
    }
    return width;
}
static void drawCharsFont(uint32_t *buf,enum Font font,const charcode_t *chars,unsigned count,
    int x,int y,int maxX,int scale,uint32_t fg,uint32_t shadow,int drawShadow)
{
    Text_GenerateFontHalfRowLookupTable(1,0,2);
    for (unsigned i=0;i<count;++i) {
        charcode_t ch=chars[i];
        if (ch==CHAR_EOS) break;
        if (ch==CHAR_CR) ch=CHAR_SPACE;
        const TextGlyph *g=Font_TryLoadGlyph(font,ch);
        if (x+g->width*scale>maxX) break;
        for (int gy=0;gy<g->height;++gy) {
            for (int gx=0;gx<g->width;++gx) {
                unsigned c=tiled(g->gfx,2,gx,gy);
                if (!c) continue;
                if (c!=1 && !drawShadow) continue;
                uint32_t col=(c==1)?fg:shadow;
                for (int sy=0;sy<scale;++sy) {
                    int py=y+gy*scale+sy;
                    if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
                    uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
                    for (int sx=0;sx<scale;++sx) {
                        int px=x+gx*scale+sx;
                        if (px>=0 && px<maxX && px<VITANUM_DOCK_WIDTH) row[px]=col;
                    }
                }
            }
        }
        x+=g->width*scale;
    }
}
static void drawCentered(uint32_t *buf,enum Font font,const charcode_t *ch,unsigned len,
    int x,int y,int boxW,int maxScale,uint32_t fg,uint32_t shadow)
{
    int scale=maxScale;
    int w=measureCharsFont(font,ch,len,scale);
    if (scale>1 && w>boxW) { scale=1; w=measureCharsFont(font,ch,len,scale); }
    int dx=x+(boxW-w)/2;
    if (dx<x) dx=x;
    drawCharsFont(buf,font,ch,len,dx,y+(scale==1 && maxScale==2 ? 5 : 0),x+boxW,scale,fg,shadow,1);
}
static void drawAsciiCentered(uint32_t *buf,enum Font font,const char *text,int x,int y,int boxW,
    int maxScale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    drawCentered(buf,font,String_GetData(str),String_Length(str),x,y,boxW,maxScale,fg,shadow);
    String_Free(str);
}
static void drawAsciiLeft(uint32_t *buf,enum Font font,const char *text,int x,int y,int maxW,
    int scale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    drawCharsFont(buf,font,String_GetData(str),String_Length(str),x,y,x+maxW,scale,fg,shadow,1);
    String_Free(str);
}
static void drawAsciiRight(uint32_t *buf,enum Font font,const char *text,int rightX,int y,
    int scale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    int w=measureCharsFont(font,String_GetData(str),String_Length(str),scale);
    int x=rightX-w;
    if (x<0) x=0;
    drawCharsFont(buf,font,String_GetData(str),String_Length(str),x,y,rightX+2,scale,fg,shadow,1);
    String_Free(str);
}
/* Clean word-wrapped renderer for official ROM move descriptions.
 * Treats hard DS summary-screen CHAR_CR breaks as spaces so text flows across the full 412px box! */
static void drawWrappedLines(uint32_t *buf,const charcode_t *chars,unsigned len,
    int x,int y,int maxW,int lineH,int maxLines,uint32_t fg,uint32_t shadow)
{
    unsigned start=0;
    for (int line=0;line<maxLines && start<len;++line) {
        while (start<len && (chars[start]==CHAR_SPACE || chars[start]==CHAR_CR)) ++start;
        if (start>=len || chars[start]==CHAR_EOS) break;
        int w=0;
        unsigned i=start, lastBreak=start;
        while (i<len && chars[i]!=CHAR_EOS) {
            charcode_t c=chars[i];
            if (c==CHAR_CR) c=CHAR_SPACE;
            int cw=Font_TryLoadGlyph(FONT_SYSTEM,c)->width;
            if (w+cw>maxW && i>start) {
                if (lastBreak>start && line<maxLines-1) i=lastBreak;
                break;
            }
            w+=cw;
            if (c==CHAR_SPACE) lastBreak=i;
            ++i;
        }
        drawCharsFont(buf,FONT_SYSTEM,chars+start,i-start,x,y+line*lineH,x+maxW,1,fg,shadow,0);
        start=i;
    }
}

/* Draw official Platinum 32x16 Type Icon or Category Icon from ROM NARC at scale (1 or 2) */
static void drawTypeOrCatIcon(uint32_t *buf,enum NarcID narc,u32 charIdx,u32 plttSrc,u8 plttRow,
    int dstX,int dstY,int scale)
{
    PerfGraphic ca=perfGraphic(narc,charIdx,0,TRUE,HEAP_ID_BATTLE);
    PerfGraphic pa=perfGraphic(TypeIcon_GetNARC(),plttSrc,1,FALSE,HEAP_ID_BATTLE);
    if(!ca.data||!pa.data){perfGraphicRelease(ca);perfGraphicRelease(pa);return;}
    const u16 *colors=(const u16 *)pa.data+plttRow*16;
    for (int y=0;y<16;++y) {
        for (int x=0;x<32;++x) {
            unsigned c=tiled(ca.data,4,x,y);
            if (!c) continue;
            uint32_t col=rgba15(colors[c]);
            for (int sy=0;sy<scale;++sy) {
                int py=dstY+y*scale+sy;
                if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
                uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
                for (int sx=0;sx<scale;++sx) {
                    int px=dstX+x*scale+sx;
                    if (px>=0 && px<VITANUM_DOCK_WIDTH) row[px]=col;
                }
            }
        }
    }
    perfGraphicRelease(ca);
    perfGraphicRelease(pa);
}

/* Draw official active PokÃ©mon 32x32 mini party sprite from PL_POKE_ICON NARC */
static void drawPokeMiniIcon(uint32_t *buf,Pokemon *mon,int dstX,int dstY,int scale) {
    if (!mon) return;
    NNSG2dCharacterData *chars;
    NNSG2dPaletteData *palette;
    void *ca=Graphics_GetCharData(NARC_INDEX_POKETOOL__ICONGRA__PL_POKE_ICON,
        Pokemon_IconSpriteIndex(mon),FALSE,&chars,HEAP_ID_BATTLE);
    void *pa=Graphics_GetPlttData(NARC_INDEX_POKETOOL__ICONGRA__PL_POKE_ICON,
        PokeIconPalettesFileIndex(),&palette,HEAP_ID_BATTLE);
    const u16 *colors=(const u16 *)palette->pRawData+Pokemon_IconPaletteIndex(mon)*16;
    for (int y=0;y<32;++y) {
        for (int x=0;x<32;++x) {
            unsigned c=tiled(chars->pRawData,4,x,y);
            if (!c) continue;
            uint32_t col=rgba15(colors[c]);
            for (int sy=0;sy<scale;++sy) {
                int py=dstY+y*scale+sy;
                if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
                uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
                for (int sx=0;sx<scale;++sx) {
                    int px=dstX+x*scale+sx;
                    if (px>=0 && px<VITANUM_DOCK_WIDTH) row[px]=col;
                }
            }
        }
    }
    Heap_Free(ca);
    Heap_Free(pa);
}

/* Paint the 6 vertical party PokÃ©balls right next to the capped player's HP bar */
static void updatePartyBar(BattleSubscreen *b,VitanumBattleControls *v) {
    uint8_t next[6]={0,0,0,0,0,0};
    int count=BattleSystem_GetPartyCount(b->battleSys,0);
    if (count>6) count=6;
    for (int i=0;i<count;++i) {
        Pokemon *mon=BattleSystem_GetPartyPokemon(b->battleSys,0,i);
        if (!mon) continue;
        u32 hp=Pokemon_GetValue(mon,MON_DATA_HP,NULL);
        u32 status=Pokemon_GetValue(mon,MON_DATA_STATUS,NULL);
        if (hp==0) next[i]=3;
        else if (status!=0) next[i]=2;
        else next[i]=1;
    }
    if (v->partyRevision && memcmp(v->partyStatus,next,sizeof(next))==0) return;
    memcpy(v->partyStatus,next,sizeof(next));
    uint32_t *pb=v->partyPixels;
    memset(pb,0,VITANUM_PARTY_BAR_W*VITANUM_PARTY_BAR_H*sizeof(uint32_t));
    for (int i=0;i<6;++i) {
        int cx=16, cy=14+i*27;
        uint8_t st=next[i];
        if (st==0) {
            fillCircle(pb,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,cx,cy,10,abgr(0x24,0x24,0x28));
            fillCircle(pb,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,cx,cy,8,abgr(0x48,0x48,0x50));
            continue;
        }
        uint32_t topCol=(st==1)?abgr(0xE0,0x38,0x30):(st==2)?abgr(0xE0,0x98,0x28):abgr(0x68,0x68,0x70);
        uint32_t botCol=(st==3)?abgr(0x88,0x88,0x90):abgr(0xF4,0xF4,0xF0);
        fillCircle(pb,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,cx,cy,11,abgr(0x18,0x18,0x1C));
        for (int dy=-9;dy<=9;++dy) {
            for (int dx=-9;dx<=9;++dx) {
                if (dx*dx+dy*dy>81) continue;
                int px=cx+dx, py=cy+dy;
                uint32_t c=(dy<-1)?topCol:(dy>1)?botCol:abgr(0x18,0x18,0x1C);
                pb[py*VITANUM_PARTY_BAR_W+px]=c;
            }
        }
        fillCircle(pb,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,cx,cy,4,abgr(0x18,0x18,0x1C));
        fillCircle(pb,VITANUM_PARTY_BAR_W,VITANUM_PARTY_BAR_H,cx,cy,2,abgr(0xF8,0xF8,0xF8));
    }
    ++v->partyRevision;
}

static void drawDockPartyBalls(uint32_t *buf, const VitanumBattleControls *v) {
    /* Reuse the same status icons as the battle side overlay, in two rows of three. */
    const int size = 24;
    for (int slot = 0; slot < 6; ++slot) {
        const int srcX = (VITANUM_PARTY_BAR_W - size) / 2;
        const int srcY = 14 + slot * 27 - size / 2;
        const int dstX = 828 + (slot % 3) * 39;
        const int dstY = 4 + (slot / 3) * 27;
        for (int y = 0; y < size; ++y) {
            const uint32_t *src = v->partyPixels + (srcY + y) * VITANUM_PARTY_BAR_W + srcX;
            uint32_t *dst = buf + (dstY + y) * VITANUM_DOCK_WIDTH + dstX;
            memcpy(dst, src, size * sizeof(*dst));
        }
    }
}

static void paintDock(BattleSubscreen *b,VitanumBattleControls *v) {
    uint32_t *buf=v->dockPixels;
    memset(buf,0,VITANUM_DOCK_WIDTH*VITANUM_DOCK_HEIGHT*sizeof(uint32_t));
    v->orbitCardMask=0;
    updatePartyBar(b,v);

    int tileMember=(BattleSystem_GetBattleType(b->battleSys)&BATTLE_TYPE_FRONTIER) ? 169 : 28;
    PerfGraphic subChars=perfGraphic(NARC_INDEX_BATTLE__GRAPHIC__PL_BATT_BG,tileMember,0,TRUE,HEAP_ID_BATTLE);
    if(!subChars.data)return;
    const u8 *subTiles=subChars.data;
    u32 subTileBytes=subChars.size;
    const u16 *livePal=PaletteData_GetUnfadedBuffer(BattleSystem_GetPaletteData(b->battleSys),PLTTBUF_SUB_BG);
    const u16 *palBuf=livePal ? livePal : b->subscreenPaletteBuf;
    const u16 *activeMap=(const u16 *)Bg_GetTilemapBuffer(BattleSystem_GetBgConfig(b->battleSys),4);
    const u16 *actMap=activeMap ? activeMap : b->tilemapBuffers[1];
    const u16 *moveMap=activeMap ? activeMap : b->tilemapBuffers[2];

    const uint32_t white=abgr(0xF8,0xF8,0xF8);
    const uint32_t darkShadow=abgr(0x28,0x24,0x24);
    const uint32_t bg1TextShadow=abgr(0x58,0x60,0x68);
    const uint32_t ink=abgr(0x38,0x38,0x38);
    const uint32_t inkShadow=abgr(0xC8,0xC8,0xC0);
    const uint32_t inkDim=abgr(0x98,0x94,0x88);

    if (v->mode==VITANUM_BATTLE_ACTIONS) {
        /* Refresh live BG1 battle window border cache while BG1 is visible so Moves/Targets always use real BG1 art! */
        drawRealPlatinumBg1Window(b,NULL,0,0,0,0);
        /* The live dialogue stays on the left. The original Platinum buttons and
         * party status icons share the right side of the dock. */
        static const int palSampleTile[4]={
            (6 * 32) + 4,   /* FIGHT red (x=32, y=48) */
            (19 * 32) + 2,  /* BAG orange (x=16, y=152) */
            (19 * 32) + 24, /* POKEMON green (x=192, y=152) */
            (20 * 32) + 13  /* RUN blue (x=104, y=160) */
        };
        const char *lbls[4]={"FIGHT","BAG","POKEMON","RUN"};
        int isSafari=(BattleSystem_GetBattleType(b->battleSys)&BATTLE_TYPE_SAFARI)!=0;
        for (int cell=0;cell<4;++cell) {
            const VitanumBattleDockRect box=Vitanum_BattleDockCell(v->mode,cell);
            int bx=box.x, by=box.y, bw=box.w, bh=box.h;
            int idx=Vitanum_BattleCellIndex(v->mode,cell);
            int en=(v->allowed>>idx)&1;
            int focused=((int)v->focus==cell && en);
            int palSlot=(actMap[palSampleTile[cell]]>>12)&0xFu;
            /* Start at y=149 (below the 2px white top lip!) so buttons have ZERO white strip and fill the space cleanly */
            blitOfficialButton9SliceBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,
                subTiles,subTileBytes,actMap,palBuf,
                1,149,78,42,8,6,
                bx,by+2,bw,bh-2,palSlot,!en);
            fillRect(buf,bx+2,by,bw-4,2,abgr(0x20,0x20,0x24));
            const char *lbl=lbls[cell];
            if (isSafari) {
                if (cell==0) lbl="BALL";
                else if (cell==1) lbl="BAIT";
                else if (cell==2) lbl="MUD";
            } else if (cell==3 && b->hasCancelButton) {
                lbl="BACK";
            }
            String *str=Mods_StringFromUtf8(lbl,HEAP_ID_BATTLE);
            int scale=2;
            int tw=measureCharsFont(FONT_SUBSCREEN,String_GetData(str),String_Length(str),scale);
            if (tw>bw-16) {
                scale=1;
                tw=measureCharsFont(FONT_SUBSCREEN,String_GetData(str),String_Length(str),scale);
            }
            drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SUBSCREEN,
                String_GetData(str),String_Length(str),bx+(bw-tw)/2,by+(scale==2?14:21),bx+bw-8,scale,
                en?white:inkDim,darkShadow,1);
            String_Free(str);
            if (focused) {
                drawCornerBrackets(buf,bx-2,by-2,bw+4,bh+4,abgr(0xF8,0xD0,0x30),white);
            }
        }
        if (!isSafari) drawDockPartyBalls(buf,v);
    } else if (v->mode==VITANUM_BATTLE_MOVES) {
        MoveSelectData *m=&b->activeMenuData.moveData;
        /* Keep the interactive panel on the same side as the commands. */
        static const int mSrcX[4]={2,130,2,130};
        static const int mSrcY[4]={28,28,92,92};
        for (int cell=0;cell<4;++cell) {
            const VitanumBattleDockRect box=Vitanum_BattleDockCell(v->mode,cell);
            int bx=box.x, by=box.y, bw=box.w, bh=box.h;
            u16 moveID=m->moveIDs[cell];
            int idx=Vitanum_BattleCellIndex(v->mode,cell);
            int en=moveID && ((v->allowed>>idx)&1);
            int focused=((int)v->focus==cell && en);
            if (!moveID) continue;
            blitOfficialButton9SliceBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,
                subTiles,subTileBytes,moveMap,palBuf,
                mSrcX[cell],mSrcY[cell],124,51,10,6,
                bx,by+2,bw,bh-2,8+cell,!en);
            fillRect(buf,bx+2,by,bw-4,2,abgr(0x20,0x20,0x24));
            String *name=perfMessage(TEXT_BANK_MOVE_NAMES,moveID,HEAP_ID_BATTLE);
            int nScale=2;
            int nw=measureCharsFont(FONT_SUBSCREEN,String_GetData(name),String_Length(name),nScale);
            if (nw>bw-24) { nScale=1; nw=measureCharsFont(FONT_SUBSCREEN,String_GetData(name),String_Length(name),nScale); }
            drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SUBSCREEN,
                String_GetData(name),String_Length(name),bx+(bw-nw)/2,by+(nScale==2?14:21),bx+bw-10,nScale,
                en?ink:inkDim,inkShadow,1);
            String_Free(name);
            if (focused) {
                drawCornerBrackets(buf,bx-2,by-2,bw+4,bh+4,abgr(0xF8,0xD0,0x30),white);
            }
        }
        /* Match the live dialogue box's position and frame across both panels. */
        drawRealPlatinumBg1Window(b,buf,12,14,512,96);
        int sel=(v->focus<4) ? (int)v->focus : 0;
        u16 selMove=m->moveIDs[sel];
        if (selMove) {
            enum PokemonType mType=(enum PokemonType)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_TYPE);
            enum MoveClass mClass=(enum MoveClass)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_CLASS);
            u32 mPower=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_POWER);
            u32 mAcc=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_ACCURACY);
            drawTypeOrCatIcon(buf,TypeIcon_GetNARC(),TypeIcon_GetChar(mType),
                TypeIcon_GetPlttSrc(),TypeIcon_GetPltt(mType),42,29,2);
            drawTypeOrCatIcon(buf,CategoryIcon_GetNARC(),CategoryIcon_GetChar(mClass),
                TypeIcon_GetPlttSrc(),CategoryIcon_GetPltt(mClass),114,29,2);
            char pp[24];
            snprintf(pp,sizeof(pp),"PP %u/%u",m->currPP[sel],m->maxPP[sel]);
            uint32_t ppCol=(m->currPP[sel]==0) ? abgr(0xD8,0x28,0x28)
                : (m->currPP[sel]*4<=m->maxPP[sel]) ? abgr(0xC8,0x70,0x08) : ink;
            String *ppStr=Mods_StringFromUtf8(pp,HEAP_ID_BATTLE);
            int pw=measureCharsFont(FONT_SYSTEM,String_GetData(ppStr),String_Length(ppStr),2);
            drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SYSTEM,
                String_GetData(ppStr),String_Length(ppStr),478-pw,29,482,2,ppCol,inkShadow,1);
            String_Free(ppStr);

            char stats[40];
            if (mPower && mAcc) snprintf(stats,sizeof(stats),"PWR %u   ACC %u",mPower,mAcc);
            else if (mPower) snprintf(stats,sizeof(stats),"PWR %u   ACC --",mPower);
            else if (mAcc) snprintf(stats,sizeof(stats),"PWR --   ACC %u",mAcc);
            else snprintf(stats,sizeof(stats),"PWR --   ACC --");
            String *stStr=Mods_StringFromUtf8(stats,HEAP_ID_BATTLE);
            drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SYSTEM,
                String_GetData(stStr),String_Length(stStr),42,70,482,2,ink,inkShadow,1);
            String_Free(stStr);
        }
    } else if (v->mode==VITANUM_BATTLE_CHOICES) {
        /* Left side (x=0..535) stays transparent so Platinum's REAL live BG1 prompt
         * ("Give a nickname to the captured STARLY?", "Will you switch your POKeMON?", etc.) shows through!
         * Right side (x=556..932): Authentic stacked Platinum YES / NO buttons using b->tilemapBuffers[1]
         * (always the 4-button action tilemap, NOT activeMap which holds the Yes/No screen's tilemap!). */
        const u16 *btnMap = b->tilemapBuffers[1];
        static const int choicePalSampleTile[2]={
            (19 * 32) + 24, /* YES: Platinum green */
            (6 * 32) + 4    /* NO:  Platinum red */
        };
        const char *fallbackLbl[2]={"YES","NO"};
        for (int cell=0;cell<2;++cell) {
            const VitanumBattleDockRect box=Vitanum_BattleDockCell(v->mode,cell);
            int bx=box.x, by=box.y, bw=box.w, bh=box.h;
            int idx=Vitanum_BattleCellIndex(v->mode,cell);
            int en=(v->allowed>>idx)&1;
            int focused=((int)v->focus==cell && en);
            int palSlot=(btnMap[choicePalSampleTile[cell]]>>12)&0xFu;
            blitOfficialButton9SliceBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,
                subTiles,subTileBytes,btnMap,palBuf,
                1,149,78,42,8,6,
                bx,by+2,bw,bh-2,palSlot,!en);
            fillRect(buf,bx+2,by,bw-4,2,abgr(0x20,0x20,0x24));
            if (sLabelOwner==b && sLabelLengths[idx]) {
                int lw=measureCharsFont(FONT_SYSTEM,sLabels[idx],sLabelLengths[idx],2);
                int sc=(lw<=bw-24) ? 2 : 1;
                if (sc==1) lw=measureCharsFont(FONT_SYSTEM,sLabels[idx],sLabelLengths[idx],1);
                drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SYSTEM,
                    sLabels[idx],sLabelLengths[idx],bx+(bw-lw)/2,by+(sc==2?14:20),bx+bw-8,sc,
                    en?white:inkDim,darkShadow,1);
            } else {
                String *str=Mods_StringFromUtf8(fallbackLbl[cell],HEAP_ID_BATTLE);
                int tw=measureCharsFont(FONT_SUBSCREEN,String_GetData(str),String_Length(str),2);
                drawCharsFontBuf(buf,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,FONT_SUBSCREEN,
                    String_GetData(str),String_Length(str),bx+(bw-tw)/2,by+14,bx+bw-8,2,
                    en?white:inkDim,darkShadow,1);
                String_Free(str);
            }
            if (focused) {
                drawCornerBrackets(buf,bx-2,by-2,bw+4,bh+4,abgr(0xF8,0xD0,0x30),white);
            }
        }
    } else {
        /* Targets / Pal Park / Stop in Platinum's REAL live BG1 window frame */
        drawRealPlatinumBg1Window(b,buf,12,4,936,116);
        const char *hdr=(v->mode==VITANUM_BATTLE_TARGETS)?"Select a target:":
            (v->mode==VITANUM_BATTLE_PAL_PARK)?"Pal Park:": "Choose:";
        drawAsciiLeft(buf,FONT_SYSTEM,hdr,48,20,300,1,ink,inkShadow);
        if (Vitanum_BattleFooterIndex(v->mode)>=0) {
            const char *backLbl=Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS) ? "X:Back" : "O:Back";
            drawAsciiRight(buf,FONT_SYSTEM,backLbl,912,20,1,ink,inkShadow);
        }
        int count=Vitanum_BattleCellCount(v->mode);
        for (int cell=0;cell<count;++cell) {
            const VitanumBattleDockRect box=Vitanum_BattleDockCell(v->mode,cell);
            int bx=box.x, by=box.y, w=box.w;
            int index=Vitanum_BattleCellIndex(v->mode,cell);
            int enabled=(v->allowed>>index)&1;
            int focused=enabled && ((int)v->focus==cell ||
                (v->mode==VITANUM_BATTLE_TARGETS && v->focus<4 &&
                 (v->groupMask & (1u<<index)) && (v->groupMask & (1u<<Vitanum_BattleCellIndex(v->mode,v->focus)))));
            blitOfficialButton9Slice(buf,subTiles,subTileBytes,moveMap,palBuf,
                0,28,128,48,12,8,bx,by,w,box.h,-1,!enabled);
            int lblIdx=(v->mode==VITANUM_BATTLE_PAL_PARK)?(index?3:0):index;
            if (sLabelOwner==b && sLabelLengths[lblIdx]) {
                drawCentered(buf,FONT_SYSTEM,sLabels[lblIdx],sLabelLengths[lblIdx],
                    bx+8,by+18,w-16,1,enabled?ink:inkDim,inkShadow);
            } else if (v->mode==VITANUM_BATTLE_STOP) {
                drawAsciiLeft(buf,FONT_SYSTEM,"STOP",bx+w/2-16,by+18,64,1,ink,inkShadow);
            }
            if (focused) {
                drawCornerBrackets(buf,bx-2,by-2,w+4,box.h+4,abgr(0xF8,0xD0,0x30),white);
            }
        }
    }

    perfGraphicRelease(subChars);
    sPaintRevision=v->revision;
    sPaintMoves=b->activeMenuData.moveData;
    sPaintTargets=b->activeMenuData.targetSelectData;
    sPaintLabelRevision=sLabelRevision;
}

int Vitanum_BattleMenuInput(BattleSubscreen *b,int mode,unsigned allowed,int initialIndex,unsigned groupMask) {
    Vitanum_BattleControlsSetDockMode(1);
    if (mode==VITANUM_BATTLE_MOVES && Vitanum_DevToolsInfinitePP()) {
        for (int i=0;i<4;++i) if (b->activeMenuData.moveData.moveIDs[i])
            b->activeMenuData.moveData.currPP[i]=b->activeMenuData.moveData.maxPP[i];
    }
    VitanumBattleControls *v=Vitanum_BattleControls();
    int changed=Vitanum_BattleControlsOpen(mode,allowed,(uintptr_t)b,b->activeMenuConfigIndex);
    if (v->groupMask!=groupMask) { v->groupMask=groupMask;++v->revision; }
    if (changed) fprintf(stderr,"[battle dock] ready menu %d, mode %d, original mask 0x%x\n",b->activeMenuConfigIndex,mode,allowed);
    if (initialIndex>=0) Vitanum_BattleControlsFocus(initialIndex);
    int result=Vitanum_BattleControlsInput(changed ? 0 : gSystem.pressedKeys,b->hasCancelButton);
    if (sPaintRevision!=v->revision || sPaintLabelRevision!=sLabelRevision
        || (mode==VITANUM_BATTLE_MOVES && memcmp(&sPaintMoves,&b->activeMenuData.moveData,sizeof(sPaintMoves)))
        || (mode==VITANUM_BATTLE_TARGETS && memcmp(&sPaintTargets,&b->activeMenuData.targetSelectData,sizeof(sPaintTargets)))) {
        ++v->revision;paintDock(b,v);
    }
    if (Vitanum_AutoTestEnabled()) {
        unsigned moves = 0;
        int withdrawSlot = -1, withdrawPP = -1;
        const BattleContext *ctx = BattleSystem_GetBattleContext(b->battleSys);
        if (mode == VITANUM_BATTLE_MOVES) {
            for (int i = 0; i < 4; ++i) {
                if (b->activeMenuData.moveData.moveIDs[i]) ++moves;
                if (b->activeMenuData.moveData.moveIDs[i] == MOVE_WITHDRAW) {
                    withdrawSlot = i;
                    withdrawPP = ctx->battleMons[BATTLER_PLAYER_1].ppCur[i];
                }
            }
        }
        if (mode == VITANUM_BATTLE_MOVES && result >= 1 && result <= 4) {
            extern void Vitanum_AutoTestMoveSelection(int);
            Vitanum_AutoTestMoveSelection(b->activeMenuData.moveData.moveIDs[result - 1]);
        }
        extern void Vitanum_AutoSweepObserve(int, int, int);
        Vitanum_AutoSweepObserve(mode, ctx->battleMons[BATTLER_ENEMY_1].species,
            ctx->battleMons[BATTLER_ENEMY_1].level);
        Vitanum_AutoTestBattle(mode, ctx->battleMons[BATTLER_PLAYER_1].species, moves, withdrawSlot, withdrawPP);
    }
    if (result>=0) fprintf(stderr,"[battle dock] selected original index %d in menu %d\n",result,b->activeMenuConfigIndex);
    if (Vitanum_QAEnabled()) {
        FILE *request=fopen("qa-battle.request","rb");
        if (request) {
            fclose(request);
            FILE *out=fopen("qa-battle.json.pending","w");
            if (out) {
                fprintf(out,"{\"menu\":%d,\"mode\":%u,\"allowed\":%u,\"focus\":%u,\"group_mask\":%u,\"moves\":[",b->activeMenuConfigIndex,v->mode,v->allowed,v->focus,v->groupMask);
                for (int i=0;i<4 && mode==VITANUM_BATTLE_MOVES;++i) fprintf(out,"%s{\"id\":%u,\"pp\":%u,\"max_pp\":%u}",i ? "," : "",b->activeMenuData.moveData.moveIDs[i],b->activeMenuData.moveData.currPP[i],b->activeMenuData.moveData.maxPP[i]);
                fputs("]}\n",out);
                int ok=!ferror(out);if (fclose(out)) ok=0;
                if (ok) {remove("qa-battle.json");if (!rename("qa-battle.json.pending","qa-battle.json"))remove("qa-battle.request");}
            }
        }
    }
    return result;
}

#include "battle_submenu_view.inc"
#include "field_ui.inc"

const uint32_t *Vitanum_DressCountPixels(unsigned used, unsigned total)
{
    static uint32_t pixels[16 * 64];
    char text[16];
    snprintf(text, sizeof(text), "%u of %u", used, total);
    memset(pixels, 0, sizeof(pixels));
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    int width = 0;
    for (const char *c = text; *c; ++c) {
        const charcode_t code = *c >= '0' && *c <= '9' ? CHAR_0 + *c - '0'
            : *c == 'o' ? CHAR_o : *c == 'f' ? CHAR_f : CHAR_SPACE;
        const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, code);
        if (!glyph || width + glyph->width > 64) break;
        for (int y = 0; y < glyph->height && y < 16; ++y) {
            for (int x = 0; x < glyph->width; ++x) {
                unsigned value = tiled(glyph->gfx, 2, x, y);
                if (value) pixels[(15 - y) * 64 + width + x] = value == 1 ? 0xff302c30u : 0xff99939cu;
            }
        }
        width += glyph->width;
    }
    return pixels;
}

const uint32_t *Vitanum_ScratchLabelPixels(void)
{
    static uint32_t data[128 * 96];
    static int ready;
    if (ready) return data;
    const char *const labels[] = {
        "Card 1 of 3", "Card 2 of 3", "Card 3 of 3", "Prizes", "Scratch three panels.", "Ditto is wild."
    };
    Text_GenerateFontHalfRowLookupTable(1, 0, 2);
    for (unsigned row = 0; row < 6; ++row) {
        charcode_t code[24];
        unsigned n = 0;
        for (const char *p = labels[row]; *p; ++p) {
            const char c = *p;
            if (c >= 'A' && c <= 'Z') code[n++] = CHAR_A + c - 'A';
            else if (c >= 'a' && c <= 'z') code[n++] = CHAR_a + c - 'a';
            else if (c >= '1' && c <= '3') code[n++] = CHAR_1 + c - '1';
            else code[n++] = c == '.' ? CHAR_PERIOD : CHAR_SPACE;
        }
        FieldSurface label = {data + row * 128 * 16, 128, 16, {0,0,128,16}};
        int x = (128 - measureCharsFont(FONT_SYSTEM, code, n, 1)) / 2;
        for (unsigned k = 0; k < n; ++k) {
            const TextGlyph *g = Font_TryLoadGlyph(FONT_SYSTEM, code[k]);
            for (int y = 0; y < g->height; ++y) {
                for (int col = 0; col < g->width; ++col) {
                    const unsigned value = tiled(g->gfx, 2, col, y);
                    if (value) fieldPut(label, x + col, 15 - y, value == 1 ? 0xfffafafau : 0xff603c18u, 255);
                }
            }
            x += g->width;
        }
    }
    ready = 1;
    return data;
}

const uint32_t *Vitanum_PCLabelPixels(void)
{
    static uint32_t pixels[64 * 16 * 4];
    static int ready;
    if (!ready) {
        static const charcode_t labels[][12] = {
            {CHAR_B, CHAR_O, CHAR_X, CHAR_SPACE, CHAR_J, CHAR_U, CHAR_M, CHAR_P, CHAR_EOS},
            {CHAR_F, CHAR_I, CHAR_L, CHAR_T, CHAR_E, CHAR_R, CHAR_EOS},
            {CHAR_S, CHAR_E, CHAR_T, CHAR_SPACE, CHAR_L, CHAR_E, CHAR_F, CHAR_T, CHAR_EOS},
            {CHAR_S, CHAR_E, CHAR_T, CHAR_SPACE, CHAR_R, CHAR_I, CHAR_G, CHAR_H, CHAR_T, CHAR_EOS}
        };
        Text_GenerateFontHalfRowLookupTable(1,0,2);
        for (unsigned i = 0; i < 4; ++i) {
            FieldSurface label = {pixels + i * 64 * 16, 64, 16, {0,0,64,16}};
            int x = (64 - measureCharsFont(FONT_SYSTEM,labels[i],12,1)) / 2;
            for (unsigned n = 0; labels[i][n] != CHAR_EOS; ++n) {
                const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, labels[i][n]);
                for (int y = 0; y < glyph->height; ++y) {
                    for (int col = 0; col < glyph->width; ++col) {
                        const unsigned value = tiled(glyph->gfx,2,col,y);
                        if (value)
                            fieldPut(label,x+col,15-y,value == 1 ? 0xfff8f8f8u : 0xff443e26u,255);
                    }
                }
                x += glyph->width;
            }
        }
        ready = 1;
    }
    return pixels;
}
#include "mining_art.inc"
#include "dev_tools.inc"

#include "wide_menu_view.inc"
#include "town_map_paint.inc"
#include "trainer_case_art.inc"
#include "arcade_label.inc"

#include "dev_room.inc"

#include "ds_focus_label.inc"
