#ifndef VITANUM_WIDE_MENU_INPUT_H
#define VITANUM_WIDE_MENU_INPUT_H
#include "wide_menu.h"
typedef struct {uintptr_t owner;int down,slot;VitanumWideTab target;} VitanumWideContact;
static inline int VitanumWide_Contact(VitanumWideContact *s,const VitanumWideMenu *v,int x,int y,int *slot){
 int now=x>=0&&y>=0;*slot=-1;
 if(!v->kind){s->owner=0;s->down=now;s->slot=-1;return 0;}
 if(s->owner!=v->owner){s->owner=v->owner;s->slot=-1;s->down=s->down&&now;}
 if(!now){s->down=0;s->slot=-1;return 1;}
 int wx=x*408/960,wy=y*232/544;
 if(!s->down){s->down=1;s->slot=-1;for(unsigned i=0;i<v->count&&i<8;++i){const VitanumWideTab *t=&v->tabs[i];if(t->enabled&&wx>=t->x&&wx<t->x+t->w&&wy>=t->y&&wy<t->y+t->h){s->slot=(int)i;s->target=*t;break;}}}
 if(s->slot>=0&&(unsigned)s->slot<v->count){const VitanumWideTab *t=&v->tabs[s->slot];if(t->enabled&&t->sx==s->target.sx&&t->sy==s->target.sy&&t->x==s->target.x&&t->y==s->target.y&&t->w==s->target.w&&t->h==s->target.h&&wx>=t->x&&wx<t->x+t->w&&wy>=t->y&&wy<t->y+t->h)*slot=s->slot;else s->slot=-1;}
 return 1;
}
#endif
