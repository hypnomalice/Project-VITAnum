from pathlib import Path
import subprocess,tempfile,json
R=Path(__file__).resolve().parents[1];out=R/'local-data/test-results'
out.mkdir(parents=True,exist_ok=True)
code=r'''
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "poketch_overlay_state.h"
#include "dev_tools_state.h"
int main(void){VitanumPoketchState s={0};int x,y;assert(VitanumPoketch_Input(&s,512,-1,-1,1,0,&x,&y)&&s.open);assert(VitanumPoketch_Value(&s,160)==1&&VitanumPoketch_Top(&s,160)==116);
for(unsigned t=1;t<160;++t){float a=VitanumPoketch_Value(&s,t-1),b=VitanumPoketch_Value(&s,t);assert(b>=a&&b<1);}
VitanumPoketch_Input(&s,0,448,176,1,170,&x,&y);assert(x==16&&y==16);VitanumPoketch_Input(&s,0,-1,-1,1,171,&x,&y);VitanumPoketch_Input(&s,0,831,495,1,172,&x,&y);assert(x==207&&y==175);VitanumPoketch_Input(&s,0,-1,-1,1,173,&x,&y);
VitanumPoketch_Input(&s,0,884,208,1,174,&x,&y);assert(x==224&&y==32);VitanumPoketch_Input(&s,0,-1,-1,1,175,&x,&y);VitanumPoketch_Input(&s,0,947,463,1,176,&x,&y);assert(x==255&&y==159);VitanumPoketch_Input(&s,0,-1,-1,1,177,&x,&y);
VitanumPoketch_Input(&s,0,420,330,1,180,&x,&y);assert(s.transparent&&x<0);VitanumPoketch_Input(&s,0,420,330,1,181,&x,&y);assert(s.transparent&&x<0);VitanumPoketch_Input(&s,0,600,300,1,182,&x,&y);assert(x<0);VitanumPoketch_Input(&s,0,-1,-1,1,183,&x,&y);VitanumPoketch_Input(&s,0,420,330,1,184,&x,&y);assert(!s.transparent);VitanumPoketch_Input(&s,0,-1,-1,1,185,&x,&y);
VitanumPoketch_Input(&s,0,396,120,1,186,&x,&y);assert(x<0);VitanumPoketch_Input(&s,0,600,300,1,187,&x,&y);assert(x<0);VitanumPoketch_Input(&s,0,-1,-1,1,188,&x,&y);
VitanumPoketch_Input(&s,0x212,-1,-1,1,200,&x,&y);assert(!s.open);VitanumPoketch_Input(&s,0x12,-1,-1,1,360,&x,&y);assert(!s.gate);VitanumPoketch_Input(&s,0x212,-1,-1,1,361,&x,&y);assert(s.open);VitanumPoketch_Input(&s,0,-1,-1,0,400,&x,&y);assert(!s.open);
VitanumDevState d={0};VitanumDev_Step(&d,0x208,1);assert(d.active);VitanumDev_Step(&d,0,1);d.cursor=DEV_ROOM-1;assert(VitanumDev_Step(&d,1,1)==DEV_ROOM);VitanumDev_Step(&d,0,1);assert(VitanumDev_Step(&d,1,2)==0);assert(DEV_ACTION_COUNT==11 && DEV_TEST_RUN==10);
VitanumDev_Step(&d,0,1);d.cursor=DEV_TEST_RUN-1;assert(VitanumDev_Step(&d,1,1)==DEV_TEST_RUN);
puts("New watch geometry: native LCD corners and both raised button hit regions, one-shot LCD transparency, rejected casing drags, 160ms slide and walking toggle; developer menu with Test Run and field-only teleport passed.");return 0;}
'''
with tempfile.TemporaryDirectory(prefix='watch-input-') as td:
 p=Path(td);(p/'check.c').write_text(code);subprocess.run(['cc','-std=c11','-O1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(R/'runtime/platform'),str(p/'check.c'),'-lm','-o',str(p/'check')],check=True);subprocess.run([str(p/'check')],check=True)
(out/'watch-input-tests.json').write_text(json.dumps({'actual_input_state':True,'lcd_geometry':True,'raised_native_buttons':True,'one_shot_lcd_transparency':True,'touch_gesture_isolation':True,'walking_toggle_and_easing':True,'field_only_dev_teleport':True,'asan_ubsan':True},indent=2)+'\n')
