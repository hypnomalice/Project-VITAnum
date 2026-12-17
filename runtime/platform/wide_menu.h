#ifndef VITANUM_WIDE_MENU_API_H
#define VITANUM_WIDE_MENU_API_H
#include <stdint.h>
enum { VITANUM_WIDE_MENU_W=408,VITANUM_WIDE_MENU_H=232,VITANUM_WIDE_MENU_BODY=192 };
typedef struct {int sx,sy,x,y,w,h,enabled;} VitanumWideTab;
typedef struct {uintptr_t owner;unsigned kind,page,state,count,custom,revision,battleMoves,moveDetailWidth;const uint32_t *pixels;VitanumWideTab tabs[8];} VitanumWideMenu;
#ifdef __cplusplus
extern "C" {
#endif
const VitanumWideMenu *Vitanum_WideMenu(void);
void Vitanum_WideMenuClear(uintptr_t owner);
void Vitanum_WideSummaryFrame(void *screen,unsigned state,unsigned count,const VitanumWideTab *tabs);
void Vitanum_WideDexFrame(void *graphics,void *sort,void **cards,void **balls,void *arrow,unsigned base);
void Vitanum_WideDexText(void *graphics,unsigned slot,const void *window);
void Vitanum_WideDexTogglePanel(void);
void Vitanum_WideDexButtons(void **buttons);
void Vitanum_WideDexButtonText(unsigned slot,const void *window,unsigned palette);
int Vitanum_RequestPoketchGrant(void);
void Vitanum_PoketchGrantTick(void *field);
#ifdef __cplusplus
}
#endif
#endif
