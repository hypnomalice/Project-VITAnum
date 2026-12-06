/* Concept B: Authentic Pokémon Platinum Single-Screen 2x2 Command Windows (960x126).
 * Matches Platinum's original dialogue frame, font, and classic cursor style. */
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
/* Exact Pokémon Platinum cream-and-brown battle window frame! */
static void drawPlatinumWindow(uint32_t *buf,int x,int y,int w,int h) {
    fillRect(buf,x,y,w,h,abgr(0x38,0x30,0x28));
    fillRect(buf,x+4,y+4,w-8,h-8,abgr(0x90,0x88,0x78));
    fillRect(buf,x+7,y+7,w-14,h-14,abgr(0xF8,0xF8,0xF0));
    fillRect(buf,x+7,y+7,8,h-14,abgr(0xE0,0xD8,0xC8));
    fillRect(buf,x+w-15,y+7,8,h-14,abgr(0xD8,0xCF,0xC0));
}
/* Classic crisp pixel-art ▶ arrow cursor (exact Pokémon RPG style) */
static void drawArrowCursor(uint32_t *buf,int x,int cy,uint32_t col,uint32_t shadow) {
    for (int dy=-7;dy<=7;++dy) {
        int span=8-(dy<0?-dy:dy);
        int py=cy+dy;
        if (py<0 || py>=VITANUM_DOCK_HEIGHT) continue;
        uint32_t *row=buf+py*VITANUM_DOCK_WIDTH;
        for (int dx=0;dx<span;++dx) {
            int px=x+dx;
            if (px>=0 && px<VITANUM_DOCK_WIDTH) {
                row[px]=col;
                if (px+1<VITANUM_DOCK_WIDTH && dx==span-1) row[px+1]=shadow;
            }
        }
    }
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
static void drawFittedLeft(uint32_t *buf,const charcode_t *ch,unsigned len,
    int x,int y,int maxW,int maxScale,uint32_t fg,uint32_t shadow)
{
    int scale=maxScale;
    if (scale>1 && measureChars(ch,len,scale)>maxW) scale=1;
    drawChars(buf,ch,len,x,y+(scale==1 && maxScale==2 ? 6 : 0),x+maxW,scale,fg,shadow);
}
static void drawAsciiLeft(uint32_t *buf,const char *text,int x,int y,int maxW,
    int maxScale,uint32_t fg,uint32_t shadow)
{
    String *str=Mods_StringFromUtf8(text,HEAP_ID_BATTLE);
    drawFittedLeft(buf,String_GetData(str),String_Length(str),x,y,maxW,maxScale,fg,shadow);
    String_Free(str);
}

static uint32_t typeAccentColor(int type) {
    switch (type) {
    case 0:  return abgr(0x98,0x98,0x70);
    case 1:  return abgr(0xC0,0x30,0x28);
    case 2:  return abgr(0x98,0x80,0xE0);
    case 3:  return abgr(0x98,0x40,0x98);
    case 4:  return abgr(0xB8,0x88,0x38);
    case 5:  return abgr(0xA8,0x94,0x34);
    case 6:  return abgr(0x98,0xA8,0x20);
    case 7:  return abgr(0x68,0x54,0x90);
    case 8:  return abgr(0x98,0x98,0xB0);
    case 10: return abgr(0xE0,0x74,0x28);
    case 11: return abgr(0x38,0x88,0xD8);
    case 12: return abgr(0x68,0xB4,0x44);
    case 13: return abgr(0xE0,0xB8,0x28);
    case 14: return abgr(0xE8,0x50,0x80);
    case 15: return abgr(0x78,0xC0,0xC0);
    case 16: return abgr(0x68,0x38,0xE8);
    case 17: return abgr(0x68,0x50,0x44);
    default: return abgr(0x68,0x98,0x88);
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

static void paintDock(BattleSubscreen *b,VitanumBattleControls *v) {
    uint32_t *buf=v->dockPixels;
    /* Unified warm charcoal backing (exact Concept B) */
    fillRect(buf,0,0,VITANUM_DOCK_WIDTH,VITANUM_DOCK_HEIGHT,abgr(0x28,0x24,0x20));

    const uint32_t ink=abgr(0x30,0x30,0x38);
    const uint32_t inkShadow=abgr(0xD4,0xCC,0xBC);
    const uint32_t inkDim=abgr(0x98,0x94,0x88);

    if (v->mode==VITANUM_BATTLE_ACTIONS) {
        /* Left 560x105 transparent cutout lets Platinum's REAL BG1 dialogue box show through! */
        fillRect(buf,12,10,560,106,0x00000000u);

        /* Right 372x114: Classic Platinum 2x2 Command Window with ▶ arrow cursor */
        drawPlatinumWindow(buf,580,6,372,114);
        static const int actionIDs[4]={BattleStrings_Text_Fight,BattleStrings_Text_Bag,BattleStrings_Text_Pokemon,BattleStrings_Text_Run};
        static const int tx[4]={624,802,624,802};
        static const int ty[4]={28,28,72,72};
        const uint32_t accents[4]={abgr(0xC8,0x30,0x30),abgr(0xB8,0x7C,0x20),abgr(0x2C,0x88,0x3C),abgr(0x28,0x68,0xA8)};

        for (int cell=0;cell<4;++cell) {
            int index=Vitanum_BattleCellIndex(v->mode,cell);
            int enabled=(v->allowed>>index)&1;
            int focused=(v->focus==(unsigned)cell && enabled);
            if (focused) {
                drawArrowCursor(buf,tx[cell]-20,ty[cell]+13,abgr(0xC8,0x30,0x30),inkShadow);
                fillRect(buf,tx[cell],ty[cell]+28,118,3,accents[cell]);
            }
            int id=(cell==3 && b->hasCancelButton) ? BattleStrings_Text_Cancel : actionIDs[cell];
            if (BattleSystem_GetBattleType(b->battleSys)&BATTLE_TYPE_SAFARI) {
                if (cell==0) id=BattleStrings_Text_Ball;
                if (cell==1) id=BattleStrings_Text_Bait;
                if (cell==2) id=BattleStrings_Text_Mud;
            }
            uint32_t fg=enabled ? ink : inkDim;
            if (sLabelOwner==b && sLabelLengths[index]) {
                drawFittedLeft(buf,sLabels[index],sLabelLengths[index],tx[cell],ty[cell],140,2,fg,inkShadow);
            } else {
                String *text=MessageLoader_GetNewString(BattleSystem_GetMessageLoader(b->battleSys),id);
                drawFittedLeft(buf,String_GetData(text),String_Length(text),tx[cell],ty[cell],140,2,fg,inkShadow);
                String_Free(text);
            }
        }
    } else if (v->mode==VITANUM_BATTLE_MOVES) {
        MoveSelectData *m=&b->activeMenuData.moveData;
        /* Left 616x114: Classic Platinum 2x2 Move Window */
        drawPlatinumWindow(buf,8,6,616,114);
        static const int mx[4]={46,342,46,342};
        static const int my[4]={28,28,72,72};
        for (int cell=0;cell<4;++cell) {
            u16 moveID=m->moveIDs[cell];
            if (!moveID) {
                drawAsciiLeft(buf,"-",mx[cell]+18,my[cell],100,2,inkDim,inkShadow);
                continue;
            }
            int focused=(v->focus==(unsigned)cell);
            if (focused) {
                drawArrowCursor(buf,mx[cell]-20,my[cell]+13,abgr(0xC8,0x30,0x30),inkShadow);
            }
            int mType=(int)MoveTable_LoadParam(moveID,MOVEATTRIBUTE_TYPE);
            fillRect(buf,mx[cell],my[cell]+5,10,18,typeAccentColor(mType));
            strokeRect(buf,mx[cell],my[cell]+5,10,18,1,abgr(0x38,0x30,0x28));

            String *name=MessageUtil_MoveName(moveID,HEAP_ID_BATTLE);
            uint32_t fg=m->currPP[cell] ? ink : abgr(0xC8,0x30,0x30);
            drawFittedLeft(buf,String_GetData(name),String_Length(name),mx[cell]+18,my[cell],246,2,fg,inkShadow);
            String_Free(name);
        }

        /* Right 322x114: Classic Platinum Move Info Window (PP + TypeIcon + Cat + PWR/ACC) */
        drawPlatinumWindow(buf,630,6,322,114);
        int sel=(v->focus<4) ? (int)v->focus : 0;
        u16 selMove=m->moveIDs[sel];
        if (selMove) {
            int mType=(int)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_TYPE);
            int mClass=(int)MoveTable_LoadParam(selMove,MOVEATTRIBUTE_CLASS);
            u32 mPow=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_POWER);
            u32 mAcc=MoveTable_LoadParam(selMove,MOVEATTRIBUTE_ACCURACY);

            char pp[32];
            snprintf(pp,sizeof(pp),"PP   %u/%u",m->currPP[sel],m->maxPP[sel]);
            uint32_t ppCol=m->currPP[sel] ? ink : abgr(0xC8,0x30,0x30);
            drawAsciiLeft(buf,pp,654,20,180,2,ppCol,inkShadow);

            const char *backLbl=Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS) ? "X:Back" : "O:Back";
            drawAsciiLeft(buf,backLbl,854,24,84,1,abgr(0x70,0x68,0x5C),inkShadow);

            drawTypeIcon2x(buf,mType,654,52);
            const uint32_t catCol=(mClass==0)?abgr(0xC8,0x48,0x28):(mClass==1)?abgr(0x48,0x68,0xB0):abgr(0x78,0x80,0x78);
            const char *catTxt=(mClass==0)?"PHY":(mClass==1)?"SPC":"STA";
            fillRect(buf,726,54,48,28,catCol);
            strokeRect(buf,726,54,48,28,2,abgr(0x38,0x30,0x28));
            drawAsciiLeft(buf,catTxt,737,62,40,1,abgr(0xFF,0xFF,0xFF),abgr(0x28,0x24,0x20));

            char stats[40];
            if (mPow && mAcc) snprintf(stats,sizeof(stats),"PWR %u  ACC %u",mPow,mAcc);
            else if (mPow) snprintf(stats,sizeof(stats),"PWR %u  ACC --",mPow);
            else if (mAcc) snprintf(stats,sizeof(stats),"PWR --  ACC %u",mAcc);
            else snprintf(stats,sizeof(stats),"PWR --  ACC --");
            drawAsciiLeft(buf,stats,654,90,276,1,abgr(0x50,0x4C,0x44),inkShadow);
        }
    } else {
        /* Targets / Choices / Pal Park / Stop in matching Platinum window */
        drawPlatinumWindow(buf,8,6,944,114);
        const char *hdr=(v->mode==VITANUM_BATTLE_TARGETS)?"Select a target:":
            (v->mode==VITANUM_BATTLE_PAL_PARK)?"Pal Park:": "Choose:";
        drawAsciiLeft(buf,hdr,32,20,300,2,ink,inkShadow);
        if (Vitanum_BattleFooterIndex(v->mode)>=0) {
            const char *backLbl=Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS) ? "X:Back" : "O:Back";
            drawAsciiLeft(buf,backLbl,854,24,84,1,abgr(0x70,0x68,0x5C),inkShadow);
        }
        int count=Vitanum_BattleCellCount(v->mode);
        int gap=12, w=(880-gap*(count-1))/count;
        for (int cell=0;cell<count;++cell) {
            int bx=40+cell*(w+gap), by=66;
            int index=Vitanum_BattleCellIndex(v->mode,cell);
            int enabled=(v->allowed>>index)&1;
            if ((int)v->focus==cell && enabled) {
                drawArrowCursor(buf,bx-20,by+13,abgr(0xC8,0x30,0x30),inkShadow);
            }
            int lblIdx=(v->mode==VITANUM_BATTLE_PAL_PARK)?(index?3:0):index;
            if (sLabelOwner==b && sLabelLengths[lblIdx]) {
                drawFittedLeft(buf,sLabels[lblIdx],sLabelLengths[lblIdx],bx,by,w-12,2,enabled?ink:inkDim,inkShadow);
            }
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
