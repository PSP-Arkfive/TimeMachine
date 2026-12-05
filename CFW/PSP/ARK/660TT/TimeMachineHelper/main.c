#include <pspkernel.h>
#include <systemctrl.h>
#include <rebootex.h>

#define TM_CFW "TTARK"
#include "../../../Common/target_reboot.h"

PSP_MODULE_INFO("TimeMachine_Helper", PSP_MODULE_KERNEL | PSP_MODULE_SINGLE_START | PSP_MODULE_SINGLE_LOAD | PSP_MODULE_NO_STOP, 1, 0);

char *pspTimeMachineGetPath(void)
{
    return "ms0:" TM_TARGET_DIR;
}

char *pspTimeMachineGetName(void)
{
    return "ARK";
}

int module_start(SceSize args, void *argp)
{
    sctrlHENSetRebootexOverride(rebootex, size_rebootex);
    return 0;
}
