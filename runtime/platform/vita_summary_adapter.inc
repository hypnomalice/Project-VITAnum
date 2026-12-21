/* Included after native Summary subscreen tables/functions. */
#include "vita_menu_art.inc"
#include "wide_menu.h"
void Vitanum_SummaryMenuFrame(void *owner,unsigned state,unsigned pads,int tabsReady,int keepTabs){
    PokemonSummaryScreen *screen=owner;VitanumMenuAction actions[14]={0};unsigned count=0,valid=0,permitted=0;
    const SummarySubscreenButton *buttons=NULL;const TouchScreenRect *rects=NULL;
    if(screen->subscreenType!=SUMMARY_SUBSCREEN_TYPE_NO_BUTTONS){
        buttons=sSubscreenButtonTypes[screen->subscreenType];rects=sSubscreenRectangles[screen->subscreenType];
        while(count<8 && buttons[count].page!=SUMMARY_PAGE_NONE){
            unsigned page=buttons[count].page;actions[count].kind=VITANUM_MENU_STYLUS;
            const TouchScreenRect *rect=&rects[count];
            if(VitanumMenuTarget(screen->bgConfig,rect->rect.left,rect->rect.top,rect->rect.right,rect->rect.bottom,&actions[count].target))valid|=1u<<count;
            if((screen->data->pageFlags&(1u<<page)) && (!screen->monData.isEgg || page==SUMMARY_PAGE_MEMO || page==SUMMARY_PAGE_EXIT))permitted|=1u<<count;
            ++count;
        }
    }
    VitanumMenuSetPads(actions,count);unsigned enabled=(tabsReady?valid&permitted:0)|(pads<<count);
    unsigned key=screen->page|(screen->subscreenType<<4)|(screen->monData.isEgg<<8)|
        (screen->buttonState<<9)|(screen->buttonAnimFrame<<13)|(screen->data->monIndex<<17)|((unsigned)screen->data->pageFlags<<24);
    int changed=Vitanum_MenuControlsOpen((uintptr_t)screen,state,key,count+6,actions,enabled,keepTabs?valid&permitted:0);
    VitanumWideTab wideTabs[8]={0};
    int step=(count<=7)?48:44;
    int totalW=count?(int)count*step-(step-40):0;
    int start=(408-totalW)/2;
    for(unsigned i=0;i<count;++i)wideTabs[i]=(VitanumWideTab){buttons[i].x*8,buttons[i].y*8,start+(int)i*step,192,40,40,(enabled>>i)&1};
    Vitanum_WideSummaryFrame(screen,state,count,wideTabs);
    VitanumMenuControls *view=Vitanum_MenuControls();
    if(changed && !Vitanum_WideMenu()->kind){
        memset(view->pixels,0,sizeof(view->pixels));
        for(unsigned i=0;i<count;++i)VitanumMenuPaintCell(screen->bgConfig,i,buttons[i].x*8,buttons[i].y*8,
            buttons[i].paletteNum,screen->page==buttons[i].page,(enabled>>i)&1,NULL);
        VitanumMenuPaintPads(screen->bgConfig,count,pads,HEAP_ID_POKEMON_SUMMARY_SCREEN);++view->revision;
    }
    char json[768];snprintf(json,sizeof(json),
        "{\"kind\":\"summary\",\"state\":%u,\"mode\":%u,\"page\":%u,\"subscreen\":%u,\"monIndex\":%u,\"isEgg\":%u,\"pageFlags\":%u,\"cursor\":%d,\"tabs\":%u,\"validTargets\":%u,\"enabled\":%u}\n",
        state,screen->data->mode,screen->page,screen->subscreenType,screen->data->monIndex,
        screen->monData.isEgg,screen->data->pageFlags,screen->cursor,count,valid,enabled);
    VitanumMenuSnapshot(json);
}
