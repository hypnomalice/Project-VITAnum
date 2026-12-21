#ifndef VITANUM_FIELD_UI_MATH_H
#define VITANUM_FIELD_UI_MATH_H
enum { FIELD_W=340,FIELD_H=192,FIELD_CARD_W=170,FIELD_CARD_H=48 };
typedef struct {int x,y,w,h;} FieldRect;
static int fieldInside(FieldRect r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static int fieldCardSourceX(int x){return x<48?x:x<90?47:x-42;}
/* Native swap has sixteen 8-pixel steps. Preserve the sixteen-step clock while
 * moving the full widened card completely out of its original slot. */
static int fieldSwapPixels(unsigned nativeStep){if(nativeStep>16)nativeStep=16;return (FIELD_CARD_W*nativeStep+8)/16;}
static int fieldPopupOffset(int left,int width){return left>=112?84:left+width<=112?0:42;}
#endif
