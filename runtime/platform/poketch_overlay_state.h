#ifndef VITANUM_POKETCH_OVERLAY_STATE_H
#define VITANUM_POKETCH_OVERLAY_STATE_H
#include <stdint.h>
enum { VITANUM_POKETCH_X=392,VITANUM_POKETCH_Y=116,VITANUM_POKETCH_W=560,VITANUM_POKETCH_H=432,VITANUM_POKETCH_SLIDE=448,VITANUM_POKETCH_DURATION=160 };
typedef struct {uint32_t previous,start;float from;unsigned open,gate,touchDown,touchEligible,owned,transparent;} VitanumPoketchState;
static inline float VitanumPoketch_Value(const VitanumPoketchState *s,uint32_t now){
 float distance=s->open-s->from;if(distance<0)distance=-distance;
 if(distance<=0)return (float)s->open;
 float t=(float)(uint32_t)(now-s->start)/(VITANUM_POKETCH_DURATION*distance);
 if(t>=1)return (float)s->open;
 float ease=t*t*(3.0f-2.0f*t);
 return s->from+((float)s->open-s->from)*ease;
}
static inline int VitanumPoketch_Top(const VitanumPoketchState *s,uint32_t now){return VITANUM_POKETCH_Y+(int)((1.0f-VitanumPoketch_Value(s,now))*VITANUM_POKETCH_SLIDE+0.5f);}
static inline int VitanumPoketch_Input(VitanumPoketchState *s,uint32_t buttons,int x,int y,int context,uint32_t now,int *dsX,int *dsY){
 float value=VitanumPoketch_Value(s,now);unsigned before=s->open||value>0||s->gate||s->owned;uint32_t pressed=buttons&~s->previous;s->previous=buttons;*dsX=*dsY=-1;
 if(!context){if(s->open||value>0)s->gate=1;s->open=0;s->from=0;s->start=now;s->touchEligible=0;value=0;}
 else if(!s->gate&&(pressed&0x200u)&&!(buttons&8u)){
  s->from=value;s->open^=1;s->start=now;s->touchEligible=0;
 }
 value=VitanumPoketch_Value(s,now);
 if(x<0||y<0){s->touchDown=0;s->touchEligible=0;if(!(buttons&0x208u)&&value==0&&!s->open)s->gate=0;}
 else if(!s->touchDown){
  if(context&&s->open&&value>=1.0f&&x>=398&&x<442&&y>=298&&y<364){s->transparent^=1;s->touchDown=1;s->touchEligible=0;return 1;}
  s->touchDown=1;s->touchEligible=context&&s->open&&value>=1.0f&&((x>=448&&x<832&&y>=176&&y<496)||(x>=884&&x<948&&y>=208&&y<464));
 }
 if(s->touchDown&&s->touchEligible&&context&&s->open&&value>=1.0f){
  if(x>=448&&x<832&&y>=176&&y<496){*dsX=16+(x-448)/2;*dsY=16+(y-176)/2;}
  else if(x>=884&&x<948&&y>=208&&y<464){*dsX=224+(x-884)/2;*dsY=32+(y-208)/2;}
 }
 if(before&&!s->open&&value==0&&((buttons&0x208u)||s->touchDown))s->gate=1;
 s->owned=s->open||value>0||s->gate;return before||s->owned;
}
#endif
