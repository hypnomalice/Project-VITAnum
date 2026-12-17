from pathlib import Path
import tempfile,subprocess,json
R=Path(__file__).resolve().parents[1];report=R/'local-data/test-results'
report.mkdir(parents=True,exist_ok=True)
src=(R/'runtime/platform/vita_platform.c').read_text();start=src.index('    if(devOwns){');end=src.index('    if(Vitanum_DevToolsContext()==1)',start);branch=src[start:end]
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "poketch_overlay_state.h"
typedef uint16_t vu16;
typedef struct {int x,y;} VitanumTouchPoint;
static struct {int x,y,touch;} s_tpData;
static unsigned s_reg_PAD_PRESSED=5,s_reg_PAD_EXTRA_PRESSED=6,s_reg_PAD_KEYINPUT,s_reg_PAD_EXTRA_KEYINPUT;
static uint16_t hw;
#define HW_BUTTON_XY_BUF ((uintptr_t)&hw)
#define PAD_EXTRA_BUTTON_MASK 0xc00
#define PAD_BUTTON_L 0x200
static int sRowanBallTouch,releases;
static int SIM_GetScreensSwapped(void){return 0;}
static void Vitanum_RouteDisplayContact(int*c,int x,int y,int swap,int rowan,VitanumTouchPoint*p){(void)c;(void)swap;(void)rowan;(void)p;assert(x<0&&y<0);++releases;}
static int captured;
static void Vitanum_CaptureTouchSample(const void *data){assert(data==&s_tpData);++captured;}
static unsigned result,tapResult,previousResult;static int resultX,resultY;
static void route(int devOwns,int poketchOwns,unsigned buttons,unsigned briefTapButtons,int poketchX,int poketchY){unsigned previousButtons=0x52;int x=600,y=300,contact=0;
'''+branch+r'''
result=buttons;tapResult=briefTapButtons;resultX=x;resultY=y;previousResult=previousButtons;}
int main(void){
route(0,1,0x252,0x250,240,64);assert(result==0x52&&tapResult==0x50&&previousResult==0x52);assert(s_tpData.x==240&&s_tpData.y==64&&s_tpData.touch&&resultX<0&&resultY<0&&releases==1);
route(0,0,0x52,0,-1,-1);assert(result==0x52&&resultX==600&&resultY==300);
result=0xbeef;route(1,1,0x252,0x250,240,64);assert(captured==1&&result==0xbeef&&!s_reg_PAD_PRESSED&&!s_reg_PAD_EXTRA_PRESSED&&s_reg_PAD_KEYINPUT==0x3ff&&s_reg_PAD_EXTRA_KEYINPUT==0xc00);
VitanumPoketchState s={0};int x,y;VitanumPoketch_Input(&s,0x212,-1,-1,1,0,&x,&y);assert(s.open);VitanumPoketch_Input(&s,0x12,-1,-1,1,160,&x,&y);assert(s.open);VitanumPoketch_Input(&s,0x212,-1,-1,1,170,&x,&y);assert(!s.open);VitanumPoketch_Input(&s,0x12,-1,-1,1,330,&x,&y);assert(!s.gate&&!s.open);VitanumPoketch_Input(&s,0x212,-1,-1,1,331,&x,&y);assert(s.open);
puts("Actual controller-routing branch preserves held direction/run and normal button history, isolates watch touch, consumes only L, preserves modal developer controls, and permits repeated toggles without releasing movement.");return 0;}
'''
with tempfile.TemporaryDirectory(prefix='vitanum-watch-movement-') as td:
 p=Path(td);(p/'check.c').write_text(code);subprocess.run(['cc','-std=c11','-O1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(R/'runtime/platform'),str(p/'check.c'),'-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],check=True)
(report/'watch-movement-tests.json').write_text(json.dumps({'actual_routing_branch':True,'walk_run_passthrough':True,'only_L_consumed':True,'native_contact_isolated':True,'button_history_preserved':True,'repeat_toggle_while_walking':True,'dev_remains_modal':True,'asan_ubsan':True},indent=2)+'\n')
