#include <string.h>

#include <cfwmacros.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <bootloadex.h>
#include <bootloadex_m33.h>
#include <pspextratypes.h>

#include <fat.h>
#include <syscon.h>

#define TM_CFW "M33"
#include "../../../Common/target_reboot.h"
#ifdef DEBUG
#include <colordebugger.h>
#endif

BootLoadExConfig bleconfig = {
    .boot_type = TYPE_REBOOTEX,
    .boot_storage = MS_BOOT,
    .extra_io.psp_io = {
        .use_fatms371 = 0,
        .tm_path = TM_TARGET_DIR,
        .FatMount = &MsFatMount,
        .FatOpen = &MsFatOpen,
        .FatRead = &MsFatRead,
        .FatClose = &MsFatClose,
        .BtcnfPathHandler = &BtcnfPathHandlerM33
    },
    .UnpackBootConfig = &UnpackBootConfigM33,
    .extraPRXDecrypt = M33PRXDecrypt,
    .seed_key = seed_key_502tt,
};

int cfwBoot(int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7)
{
#ifdef DEBUG
    _sw(0x44000000, 0xBC800100);
    colorDebug(0xff00);
#endif

    REG32(0xbc10007c) |= 0xc8;
    __asm("sync"::);

    syscon_init();
    syscon_ctrl_ms_power(1);

    configureBoot(&bleconfig);
    findBootFunctions();
    patchBootPSP();
    return sceBoot(arg1, arg2, arg3, arg4, arg5, arg6, arg7);
}
