#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <pspkernel.h>
#include <pspsysevent.h>
#include <psputilsforkernel.h>
#include <pspthreadman_kernel.h>
#include <pspsysmem_kernel.h>

#include <systemctrl.h>
#include <systemctrl_ark.h>
#include <cfwmacros.h>

#include <payload.h>

PSP_MODULE_INFO("TimeMachine_Helper", PSP_MODULE_KERNEL | PSP_MODULE_SINGLE_START | PSP_MODULE_SINGLE_LOAD | PSP_MODULE_NO_STOP, 1, 0);


void pspTimeMachineGetRebootex(void** buf, unsigned int* size)
{
    *buf = rebootbuffer_ms_psp;
    *size = size_rebootbuffer_ms_psp;
}

char* pspTimeMachineGetPath(){
    return ARK_DC_PATH;
}

char* pspTimeMachineGetName(){
    return "ARK";
}

int module_start(SceSize args, void *argp)
{
    sceKernelDevkitVersion();
    return 0;
}
