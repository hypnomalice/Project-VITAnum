/* Original Platinum ROM battle art adapted to the 960x144 Bottom Command Dock.
 * Called only from the original battle menu's readiness/input path. */
#include "pch/global_pch.h"
#include <stdio.h>
#include <string.h>
#include "battle/battle_subscreen.h"
#include "battle/battle_system.h"
#include "battle_controls.h"
#include "constants/charcode.h"
#include "bg_window.h"
#include "font.h"
#include "graphics.h"
#include "heap.h"
#include "message.h"
#include "message_util.h"
#include "mods/runtime.h"
#include "move_table.h"
#include "palette.h"
#include "system.h"
#include "text.h"
#include "type_icon.h"
#include "first_run_settings.h"
#include "vita_platform.h"
#include "res/text/bank/battle_strings.h"

static unsigned sPaintRevision;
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
static uint32_t romTilePixel(const u8 *tiles,const u16 *map,const u16 *palette,int x,int y,uint32_t fallback) {
    if (x<0) x=0; else if (x>=256) x=255;
    if (y<0) y=0; else if (y>=192) y=191;
    unsigned entry=map[(y/8)*32+x/8];
    int px=x%8, py=y%8;
    if (entry&0x400) px=7-px;
    if (entry&0x800) py=7-py;
    unsigned color=tiled(tiles+(entry&1023)*32,1,px,py);
    return color ? rgba15(palette[(entry>>12)*16+color]) : fallback;
}
static int sliceCoord(int p,int dstLen,int srcLen,int edge) {
    if (dstLen<=edge*2 || srcLen<=edge*2) return p*srcLen/(dstLen?dstLen:1);
    if (p<edge) return p;
    if (p>=dstLen-edge) return srcLen-(dstLen-p);
    return edge+(p-edge)*(srcLen-2*edge)/(dstLen-2*edge);
}

static void fillRect(uint32_t *buf,int x,int y,int w,int h,uint32_t col) {
    int x0=x<0?0:x, y0=y<0?0:y;
    int x1=x+w>VITANUM_DOCK_WIDTH?VITANUM_DOCK_WIDTH:x+w;
    int y1=y+h>VITANUM_DOCK_HEIGHT?VITANUM_DOCK_HEIGHT:y+h;
    for (int py=y0;py<y1;++py) {
        uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
        for (int px=x0;px<x1;++px) row[px]=col;
    }
}
static void strokeRect(uint32_t *buf,int x,int y,int w,int h,int t,uint32_t col) {
    fillRect(buf,x,y,w,t,col);
    fillRect(buf,x,y+h-t,w,t,col);
    fillRect(buf,x,y,t,h,col);
    fillRect(buf,x+w-t,y,t,h,col);
}
/* 9-slice blit directly from Platinum's native battle subscreen ROM tiles/palette! */
static void blitRomFrame(uint32_t *buf,BattleSubscreen *b,int actionMap,
    int sx,int sy,int sw,int sh,int dx,int dy,int dw,int dh,int disabled)
{
    const u8 *tiles=Bg_GetCharPtr(4);
    const u16 *map=actionMap ? b->tilemapBuffers[1] : Bg_GetTilemapBuffer(BattleSystem_GetBgConfig(b->battleSys),4);
    const u16 *palette=PaletteData_GetUnfadedBuffer(BattleSystem_GetPaletteData(b->battleSys),PLTTBUF_SUB_BG);
    if (!tiles || !map || !palette) return;
    /* Scale 2x on the 8px corners so pixel art matches the Vita dock's crisp 2x scale. */
    const int edgeDst=16;
    for (int py=0;py<dh;++py) {
        int dstY=dy+py;
        if (dstY<0 || dstY>=VITANUM_DOCK_HEIGHT) continue;
        int srcY=sy+(py<edgeDst ? py/2 : py>=dh-edgeDst ? sh-1-(dh-1-py)/2 : sliceCoord(py,dh,sh,edgeDst));
        uint32_t *row=buf+dstY*VITANUM_DOCK_WIDTH;
        for (int px=0;px<dw;++px) {
            int dstX=dx+px;
            if (dstX<0 || dstX>=VITANUM_DOCK_WIDTH) continue;
            int srcX=sx+(px<edgeDst ? px/2 : px>=dw-edgeDst ? sw-1-(dw-1-px)/2 : sliceCoord(px,dw,sw,edgeDst));
            uint32_t col=romTilePixel(tiles,map,palette,srcX,srcY,abgr(0x22,0x28,0x25));
            if (disabled) col=0xFF000000u|((col&0xFEFEFEu)>>1);
            row[dstX]=col;
        }
    }
}
static void drawCreamBox(uint32_t *buf,int x,int y,int w,int h) {
    fillRect(buf,x,y,w,h,abgr(0xF8,0xF6,0xEE));
    strokeRect(buf,x+3,y+3,w-6,h-6,2,abgr(0xD8,0xCC,0xB4));
    strokeRect(buf,x,y,w,h,3,abgr(0x5A,0x48,0x34));
}
static void drawCornerBrackets(uint32_t *buf,int x,int y,int w,int h) {
    const uint32_t red=abgr(0xFF,0x2A,0x2A);
    const uint32_t white=abgr(0xFF,0xFF,0xFF);
    const int arm=14, t=4;
    int ox=x-3, oy=y-3, ow=w+6, oh=h+6;
    fillRect(buf,ox-1,oy-1,arm+2,t+2,white); fillRect(buf,ox-1,oy-1,t+2,arm+2,white);
    fillRect(buf,ox,oy,arm,t,red); fillRect(buf,ox,oy,t,arm,red);
    fillRect(buf,ox+ow-arm-1,oy-1,arm+2,t+2,white); fillRect(buf,ox+ow-t-1,oy-1,t+2,arm+2,white);
    fillRect(buf,ox+ow-arm,oy,arm,t,red); fillRect(buf,ox+ow-t,oy,t,arm,red);
    fillRect(buf,ox-1,oy+oh-t-1,arm+2,t+2,white); fillRect(buf,ox-1,oy+oh-arm-1,t+2,arm+2,white);
    fillRect(buf,ox,oy+oh-t,arm,t,red); fillRect(buf,ox,oy+oh-arm,t,arm,red);
    fillRect(buf,ox+ow-arm-1,oy+oh-t-1,arm+2,t+2,white); fillRect(buf,ox+ow-t-1,oy+oh-arm-1,t+2,arm+2,white);
    fillRect(buf,ox+ow-arm,oy+oh-t,arm,t,red); fillRect(buf,ox+ow-t,oy+oh-arm,t,arm,red);
}

static int measureChars(const charcode_t *chars,unsigned count,int scale) {
    int width=0;
    for (unsigned i=0;i<count;++i) {
        if (chars[i]==CHAR_EOS) break;
        if (chars[i]==CHAR_CR) { width+=4*scale; continue; }
        width+=Font_TryLoadGlyph(FONT_SUBSCREEN,chars[i])->width*scale;
    }
    return width;
}
static void drawChars(uint32_t *buf,const charcode_t *chars,unsigned count,
    int x,int y,int maxX,int scale,uint32_t fg,uint32_t shadow)
{
    Text_GenerateFontHalfRowLookupTable(1,0,2);
    for (unsigned i=0;i<count;++i) {
        charcode_t ch=chars[i];
        if (ch==CHAR_EOS) break;
        if (ch==CHAR_CR) ch=CHAR_SPACE;
        const TextGlyph *g=Font_TryLoadGlyph(FONT_SUBSCREEN,ch);
        if (x+g->width*scale>maxX) break;
        for (int gy=0;gy<g->height;++gy) {
            for (int gx=0;gx<g->width;++gx) {
                unsigned c=tiled(g->gfx,2,gx,gy);
                if (!c) continue;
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
static void drawStringCentered(uint32_t *buf,const String *text,int bx,int by,int bw,int bh,
    int scale,uint32_t fg,uint32_t shadow)
{
    const charcode_t *ch=String_GetData(text);
    unsigned len=String_Length(text);
    int tw=measureChars(ch,len,scale);
    int tx=bx+(bw-tw)/2;
    if (tx<bx+4) tx=bx+4;
    int ty=by+(bh-14*scale)/2;
    drawChars(buf,ch,len,tx,ty,bx+bw-4,scale,fg,shadow);
}
static void drawAscii(uint32_t *buf,const char *text,int x,int y,int maxX,
    int scale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    drawChars(buf,String_GetData(str),String_Length(str),x,y,maxX,scale,fg,shadow);
    String_Free(str);
}
static void drawAsciiCentered(uint32_t *buf,const char *text,int bx,int by,int bw,int bh,
    int scale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    drawStringCentered(buf,str,bx,by,bw,bh,scale,fg,shadow);
    String_Free(str);
}

static uint32_t typeAccentColor(int type) {
    switch (type) {
    case 0:  return abgr(0xA8,0xA8,0x78);
    case 1:  return abgr(0xC0,0x30,0x28);
    case 2:  return abgr(0xA8,0x90,0xF0);
    case 3:  return abgr(0xA0,0x40,0xA0);
    case 4:  return abgr(0xC8,0x94,0x3C);
    case 5:  return abgr(0xB8,0xA0,0x38);
    case 6:  return abgr(0xA8,0xB8,0x20);
    case 7:  return abgr(0x70,0x58,0x98);
    case 8:  return abgr(0xB8,0xB8,0xD0);
    case 10: return abgr(0xF0,0x80,0x30);
    case 11: return abgr(0x38,0x98,0xFF);
    case 12: return abgr(0x78,0xC8,0x50);
    case 13: return abgr(0xF8,0xD0,0x30);
    case 14: return abgr(0xF8,0x58,0x88);
    case 15: return abgr(0x98,0xD8,0xD8);
    case 16: return abgr(0x70,0x38,0xF8);
    case 17: return abgr(0x70,0x58,0x48);
    default: return abgr(0x68,0xA0,0x90);
    }
}

static void drawTypeIcon2x(uint32_t *buf,int type,int dstX,int dstY) {
    NNSG2dCharacterData *chars;
    NNSG2dPaletteData *palette;
    void *ca=Graphics_GetCharData(TypeIcon_GetNARC(),TypeIcon_GetChar(type),TRUE,&chars,HEAP_ID_BATTLE);
    void *pa=Graphics_GetPlttData(TypeIcon_GetNARC(),TypeIcon_GetPlttSrc(),&palette,HEAP_ID_BATTLE);
    const u16 *colors=(const u16 *)palette->pRawData+TypeIcon_GetPltt(type)*16;
    for (int y=0;y<16;++y) {
        for (int x=0;x<32;++x) {
            unsigned c=tiled(chars->pRawData,4,x,y);
            if (!c) continue;
            uint32_t col=rgba15(colors[c]);
            for (int sy=0;sy<2;++sy) {
                int py=dstY+y*2+sy;
                if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
                uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
                for (int sx=0;sx<2;++sx) {
                    int px=dstX+x*2+sx;
                    if (px>=0 && px<VITANUM_DOCK_WIDTH) row[px]=col;
                }
            }
        }
    }
    Heap_Free(ca);
    Heap_Free(pa);
}

static void drawPokeballIcon(uint32_t *buf,int cx,int cy,int r) {
    const uint32_t red=abgr(0xE8,0x3B,0x3B), white=abgr(0xF8,0xF8,0xF8), dark=abgr(0x14,0x18,0x16);
    for (int dy=-r;dy<=r;++dy) {
        int py=cy+dy;
        if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
        uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
        for (int dx=-r;dx<=r;++dx) {
            int px=cx+dx;
            if (px<0 || px>=VITANUM_DOCK_WIDTH) continue;
            int d2=dx*dx+dy*dy;
            if (d2>r*r) continue;
            if (d2>=(r-2)*(r-2)) row[px]=dark;
            else if (d2<=16) row[px]=(d2<=6)?white:dark;
            else if (dy>=-1 && dy<=1) row[px]=dark;
            else row[px]=(dy<0)?red:white;
        }
    }
}

static void drawBackPill(uint32_t *buf,BattleSubscreen *b) {
    blitRomFrame(buf,b,0,8,152,240,40,832,12,116,48,0);
    const char *lbl=Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS) ? "X BACK" : "O BACK";
    drawAsciiCentered(buf,lbl,832,12,116,48,2,abgr(0xFF,0xFF,0xFF),abgr(0x30,0x30,0x30));
}

static void paintDock(BattleSubscreen *b,VitanumBattleControls *v) {
    uint32_t *buf=v->dockPixels;
    /* Subtle Platinum charcoal-olive textured backdrop with metallic top rail */
    for (int y=0;y<VITANUM_DOCK_HEIGHT;++y) {
        uint32_t rowCol=(y&2) ? abgr(0x22,0x29,0x25) : abgr(0x28,0x30,0x2B);
        uint32_t *row=buf+y*VITANUM_DOCK_WIDTH;
        for (int x=0;x<VITANUM_DOCK_WIDTH;++x) row[x]=rowCol;
    }
    fillRect(buf,0,0,VITANUM_DOCK_WIDTH,3,abgr(0x11,0x15,0x13));
    fillRect(buf,0,3,VITANUM_DOCK_WIDTH,2,abgr(0x4C,0x58,0x50));

    if (v->mode==VITANUM_BATTLE_ACTIONS) {
        /* Left 484x120: transparent cutout framed by Platinum dialogue border */
        strokeRect(buf,8,8,492,128,4,abgr(0x5A,0x48,0x34));
        fillRect(buf,12,12,484,120,0x00000000u);

        /* Real Platinum ROM 9-slice button graphics for FIGHT, BAG, POKEMON, RUN! */
        static const int actionIDs[4]={BattleStrings_Text_Fight,BattleStrings_Text_Bag,BattleStrings_Text_Pokemon,BattleStrings_Text_Run};
        static const int romRects[4][4]={
            {20,34,216,94},   /* FIGHT (red metallic with Pokeball texture) */
            {0,144,80,48},    /* BAG (amber) */
            {176,144,80,48},  /* POKEMON (green) */
            {88,152,80,40},   /* RUN (blue) */
        };
        static const int bx[4]={504,504,655,806};
        static const int by[4]={12,78,78,78};
        static const int bw[4]={444,142,142,142};
        static const int bh[4]={58,54,54,54};

        for (int cell=0;cell<4;++cell) {
            int index=Vitanum_BattleCellIndex(v->mode,cell);
            int enabled=(v->allowed>>index)&1;
            if (cell==0) {
                /* Crisp unstretched Platinum red metallic FIGHT button + 1:1 Pokeball icon
                 * (avoids stretching the 216x94 ROM Pokeball watermark across 444x58). */
                uint32_t fFill=abgr(0xD4,0x35,0x35), fHi=abgr(0xF0,0x68,0x68), fLo=abgr(0x96,0x1E,0x1E);
                if (!enabled) {
                    fFill=0xFF000000u|((fFill&0xFEFEFEu)>>1);
                    fHi=0xFF000000u|((fHi&0xFEFEFEu)>>1);
                    fLo=0xFF000000u|((fLo&0xFEFEFEu)>>1);
                }
                fillRect(buf,bx[0],by[0],bw[0],bh[0],fFill);
                fillRect(buf,bx[0]+3,by[0]+3,bw[0]-6,4,fHi);
                fillRect(buf,bx[0]+3,by[0]+bh[0]-7,bw[0]-6,4,fLo);
                strokeRect(buf,bx[0],by[0],bw[0],bh[0],3,abgr(0x14,0x18,0x16));
                drawPokeballIcon(buf,bx[0]+bw[0]/2-64,by[0]+bh[0]/2,12);
            } else {
                const int *r=romRects[cell];
                blitRomFrame(buf,b,1,r[0],r[1],r[2],r[3],bx[cell],by[cell],bw[cell],bh[cell],!enabled);
            }
            int id=(cell==3 && b->hasCancelButton) ? BattleStrings_Text_Cancel : actionIDs[cell];
            if (BattleSystem_GetBattleType(b->battleSys)&BATTLE_TYPE_SAFARI) {
                if (cell==0) id=BattleStrings_Text_Ball;
                if (cell==1) id=BattleStrings_Text_Bait;
                if (cell==2) id=BattleStrings_Text_Mud;
            }
            if (sLabelOwner==b && sLabelLengths[index]) {
                int tw=measureChars(sLabels[index],sLabelLengths[index],2);
                int tx=bx[cell]+(bw[cell]-tw)/2;
                if (tx<bx[cell]+6) tx=bx[cell]+6;
                int ty=by[cell]+(bh[cell]-28)/2;
                drawChars(buf,sLabels[index],sLabelLengths[index],tx,ty,bx[cell]+bw[cell]-6,2,
                    abgr(0xFF,0xFF,0xFF),abgr(0x38,0x38,0x38));
            } else {
                String *text=MessageLoader_GetNewString(BattleSystem_GetMessageLoader(b->battleSys),id);
                drawStringCentered(buf,text,bx[cell],by[cell],bw[cell],bh[cell],2,
                    abgr(0xFF,0xFF,0xFF),abgr(0x38,0x38,0x38));
                String_Free(text);
            }
        }
        if (v->focus<4 && ((v->allowed>>Vitanum_BattleCellIndex(v->mode,(int)v->focus))&1)) {
            drawCornerBrackets(buf,bx[v->focus],by[v->focus],bw[v->focus],bh[v->focus]);
        }
    } else if (v->mode==VITANUM_BATTLE_MOVES) {
        MoveSelectData *m=&b->activeMenuData.moveData;
        drawCreamBox(buf,12,12,812,48);
        drawBackPill(buf,b);

        int sel=(v->focus<4) ? (int)v->focus : 0;
        u16 selMove=m->moveIDs[sel];
        if (selMove) {
            int mType=(int)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_TYPE);
            int mClass=(int)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_CLASS);
            u32 mPow=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_POWER);
            u32 mAcc=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_ACCURACY);
            drawTypeIcon2x(buf,mType,24,20);
            const uint32_t catCol=(mClass==0)?abgr(0xD8,0x48,0x28):(mClass==1)?abgr(0x3B,0x78,0xD8):abgr(0x7C,0x86,0x80);
            const char *catTxt=(mClass==0)?"PHY":(mClass==1)?"SPC":"STA";
            fillRect(buf,94,20,54,32,catCol);
            strokeRect(buf,94,20,54,32,2,abgr(0x14,0x18,0x16));
            drawAsciiCentered(buf,catTxt,94,20,54,32,2,abgr(0xFF,0xFF,0xFF),abgr(0x20,0x20,0x20));

            char stats[48];
            if (mPow && mAcc) snprintf(stats,sizeof(stats),"PWR %u  ACC %u",mPow,mAcc);
            else if (mPow) snprintf(stats,sizeof(stats),"PWR %u  ACC --",mPow);
            else if (mAcc) snprintf(stats,sizeof(stats),"PWR --  ACC %u",mAcc);
            else snprintf(stats,sizeof(stats),"PWR --  ACC --");
            drawAscii(buf,stats,158,24,380,2,abgr(0x24,0x20,0x1C),abgr(0xD4,0xCC,0xB8));

            MessageLoader *descLoader=MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND,
                NARC_INDEX_MSGDATA__PL_MSG,TEXT_BANK_MOVE_DESCRIPTIONS,HEAP_ID_BATTLE);
            if (descLoader) {
                String *desc=MessageLoader_GetNewString(descLoader,selMove);
                if (desc) {
                    drawChars(buf,String_GetData(desc),String_Length(desc),388,29,814,1,
                        abgr(0x3A,0x34,0x2C),abgr(0xE4,0xDC,0xC8));
                    String_Free(desc);
                }
                MessageLoader_Free(descLoader);
            }
        }

        /* 1x4 Move Strip using Platinum's real ROM move plates + 8px type accent stripe! */
        for (int cell=0;cell<4;++cell) {
            int bx=12+cell*236, by=68, bw=228, bh=64;
            u16 moveID=m->moveIDs[cell];
            if (!moveID) {
                fillRect(buf,bx,by,bw,bh,abgr(0x2A,0x32,0x2E));
                strokeRect(buf,bx,by,bw,bh,2,abgr(0x18,0x1E,0x1B));
                continue;
            }
            blitRomFrame(buf,b,0,(cell&1)*128,24+(cell/2)*64,128,56,bx,by,bw,bh,!m->currPP[cell]);
            int type=(int)MoveTable_LoadParam(moveID,MOVEATTRIBUTE_TYPE);
            fillRect(buf,bx+4,by+4,8,bh-8,typeAccentColor(type));

            String *name=MessageUtil_MoveName(moveID,HEAP_ID_BATTLE);
            drawChars(buf,String_GetData(name),String_Length(name),bx+20,by+8,bx+bw-8,2,
                abgr(0x28,0x28,0x20),abgr(0xC0,0xC0,0xA8));
            String_Free(name);

            char pp[32];
            snprintf(pp,sizeof(pp),"PP  %u/%u",m->currPP[cell],m->maxPP[cell]);
            uint32_t ppCol=m->currPP[cell] ? abgr(0x30,0x2C,0x26) : abgr(0xD9,0x36,0x36);
            drawAscii(buf,pp,bx+20,by+36,bx+bw-8,2,ppCol,abgr(0xC0,0xC0,0xA8));
        }
        if (v->focus<4 && m->moveIDs[v->focus]) {
            drawCornerBrackets(buf,12+(int)v->focus*236,68,228,64);
        }
    } else {
        int hasBack=(Vitanum_BattleFooterIndex(v->mode)>=0);
        drawCreamBox(buf,12,12,hasBack?812:936,48);
        if (hasBack) drawBackPill(buf,b);
        const char *hdr=(v->mode==VITANUM_BATTLE_TARGETS)?"Select a target":
            (v->mode==VITANUM_BATTLE_PAL_PARK)?"Pal Park Action":"Choose an option";
        drawAscii(buf,hdr,26,24,800,2,abgr(0x24,0x20,0x1C),abgr(0xD4,0xCC,0xB8));

        int count=Vitanum_BattleCellCount(v->mode);
        int gap=8, w=(936-gap*(count-1))/count;
        for (int cell=0;cell<count;++cell) {
            int bx=12+cell*(w+gap), by=68, bh=64;
            int index=Vitanum_BattleCellIndex(v->mode,cell);
            int enabled=(v->allowed>>index)&1;
            blitRomFrame(buf,b,0,4,34+(cell&1)*72,248,62,bx,by,w,bh,!enabled);
            int lblIdx=(v->mode==VITANUM_BATTLE_PAL_PARK)?(index?3:0):index;
            if (sLabelOwner==b && sLabelLengths[lblIdx]) {
                int tw=measureChars(sLabels[lblIdx],sLabelLengths[lblIdx],2);
                int tx=bx+(w-tw)/2; if (tx<bx+8) tx=bx+8;
                drawChars(buf,sLabels[lblIdx],sLabelLengths[lblIdx],tx,by+18,bx+w-8,2,
                    abgr(0xFF,0xFF,0xFF),abgr(0x28,0x28,0x28));
            }
        }
        if ((int)v->focus<count) {
            int bx=12+(int)v->focus*(w+gap);
            drawCornerBrackets(buf,bx,68,w,64);
        }
    }

    sPaintRevision=v->revision;
    sPaintMoves=b->activeMenuData.moveData;
    sPaintTargets=b->activeMenuData.targetSelectData;
    sPaintLabelRevision=sLabelRevision;
}

int Vitanum_BattleMenuInput(BattleSubscreen *b,int mode,unsigned allowed,int initialIndex,unsigned groupMask) {
    Vitanum_BattleControlsSetDockMode(1);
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
