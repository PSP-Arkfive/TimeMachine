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
    // M33-7 is unfinished: no PRX decrypt hook or IPL seed key is defined yet
    .extraPRXDecrypt = M33PRXDecrypt,
    .seed_key = seed_key_500,
};

// Entry Point
int cfwBoot(int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7)
{
    #ifdef DEBUG
    // set LCD framebuffer in hardware reg so we can do color debbuging
    _sw(0x44000000, 0xBC800100);
    colorDebug(0xff00);
    #endif

    // GPIO enable
    REG32(0xbc10007c) |= 0xc8;
    __asm("sync"::);
    
    syscon_init();
    syscon_ctrl_ms_power(1);

    // Configure
    configureBoot(&bleconfig);

    // scan functions
    findBootFunctions();
    
    // patch sceboot
    patchBootPSP();
    
    // Forward Call
    return sceBoot(arg1, arg2, arg3, arg4, arg5, arg6, arg7);
}
