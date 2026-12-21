#include <nitro.h>

/* Preserve the portable memory banks and give G3 lookup-table aliases their
 * real shared storage. Independent globals cannot implement halfword aliases
 * or the original bulk table copies, even with declaration order retained. */
#include "vitanum_register_banks.inc"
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
