#include <nitro.h>

/* One definition of the original portable register and memory banks.
 * Keep declaration order: register helpers access adjacent halfwords. */
#include <simulator/simvariables.h>
#include <string.h>

void Vitanum_InitializeRegisters(void)
{
    s_reg_PAD_KEYINPUT = 0x3ff;
    s_reg_PAD_PRESSED = 0;
    s_reg_PAD_EXTRA_KEYINPUT = PAD_EXTRA_BUTTON_MASK;
    s_reg_PAD_EXTRA_PRESSED = 0;
    *(vu16 *)HW_BUTTON_XY_BUF = 0x7c00;
    memset(s_HW_OAM, 0, sizeof(s_HW_OAM));
    memset(s_HW_DB_OAM, 0, sizeof(s_HW_DB_OAM));
    memset((void *)HW_MAIN_MEM_SHARED, 0, 0x160);
    WIN_Init_sTexStartAddrTable();
    WIN_Init_sTexPlttStartAddrTable();
}
