from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=r'''
#include <assert.h>
#include <stdio.h>
#include "dev_tools_state.h"
static int tap(VitanumDevState *s,unsigned pad,int context) {
    VitanumDev_Step(s,0,context);
    return VitanumDev_Step(s,pad,context);
}
int main(void) {
    VitanumDevState s={0};
    assert(!s.hp && !s.pp && !s.catchRate);
    assert(!tap(&s,520,0) && !s.active);
    assert(!tap(&s,521,1) && s.active); /* L+Start+A opens without applying reset. */
    assert(!VitanumDev_Step(&s,521,1)); /* Held button never repeats. */
    assert(tap(&s,1,1)==DEV_RESET_DEX);
    for (unsigned row=0;row<DEV_ACTION_COUNT;++row) {
        s.cursor=row;
        if (row==DEV_CLOSE-1) continue;
        int a=tap(&s,1,2);
        assert(a==((row<3 || row==6 || row==7 || row==DEV_ROOM-1)?0:(int)row+1));
    }
    s.testPanel=1;
    assert(tap(&s,64,1)==DEV_TEST_PREVIOUS && tap(&s,128,1)==DEV_TEST_NEXT);
    assert(tap(&s,1,1)==DEV_TEST_CONFIRM && tap(&s,0x800,1)==DEV_TEST_FAIL);
    assert(tap(&s,0x400,1)==DEV_TEST_SKIP && tap(&s,0x100,1)==DEV_TEST_RETRY);
    assert(!tap(&s,2,1) && s.active && !s.testPanel);
    assert(s.hp && s.pp && s.catchRate);
    s.cursor=3;assert(tap(&s,1,1)==DEV_HP && !s.hp);
    assert(!VitanumDev_Step(&s,1,1) && !s.hp);
    tap(&s,2,1);assert(!s.active && s.releaseGate);
    assert(!VitanumDev_Step(&s,521,1) && !s.active); /* Close key cannot leak. */
    assert(!VitanumDev_Step(&s,0,1) && !s.releaseGate);
    tap(&s,520,1);s.cursor=0;tap(&s,64,1);assert(s.cursor==DEV_CLOSE-1);
    tap(&s,128,1);assert(s.cursor==0);
    assert(!VitanumDev_Step(&s,0,0) && !s.active); /* Context teardown closes. */
    VitanumDev_Step(&s,0,0);tap(&s,520,1);s.cursor=DEV_CLOSE-1;
    assert(!tap(&s,1,1) && !s.active && s.releaseGate);
    puts("Developer menu: gated opening, all actions, battle restrictions, default-off toggles, wrap navigation, held-key suppression and close-release isolation passed.");
}
'''
with tempfile.TemporaryDirectory(prefix='vitanum-dev-controls-') as td:
    p=Path(td);(p/'test.c').write_text(source)
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'runtime/platform'),str(p/'test.c'),'-o',str(p/'test')],check=True)
    subprocess.run([str(p/'test')],check=True)
# Keep the new native diagnostic stream separate from synchronous legacy logs.
main=(root/'runtime/platform/vita_main.cpp').read_text()
g3=(root/'tools/generate_g3_trace_build.py').read_text()
frontend=(root/'runtime/platform/vita_frontend.inc').read_text()
assert 'profileFlag = fopen("verbose-profile.enabled"' in main
assert 'FILE *f = fopen("profile.enabled"' not in g3
assert 'legacyVerboseProfile=FlagFileExists("verbose-profile.enabled")' in frontend
assert 'if (legacyVerboseProfile)' in frontend
dev=(root/'runtime/platform/dev_tools.inc').read_text()
for forbidden in ('fopen(', 'SaveData_Save', 'SaveData_SaveState', 'save.bin', 'File_Write'):
    assert forbidden not in dev,forbidden
print('Diagnostic-flag separation and absence of direct save/file writes in developer actions confirmed.')
