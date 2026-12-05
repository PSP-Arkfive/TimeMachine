#include <stdio.h>
#include <string.h>
#include <pspkernel.h>
#include <psputilsforkernel.h>

#include <systemctrl.h>
#include <systemctrl_ark.h>
#include <rebootexconfig.h>
#include <bootloadex.h>
#include <rebootex.h>

#define TM_CFW "TTARK"
#define TM_INCLUDE_REBOOT_LOADER
#include "../../../Common/target_reboot.h"

PSP_MODULE_INFO("Reboot660TTARK", PSP_MODULE_KERNEL | PSP_MODULE_SINGLE_START | PSP_MODULE_SINGLE_LOAD, 1, 0);

static RebootexConfigARK reboot_config = {
    .magic = ARK_CONFIG_MAGIC,
    .reboot_buffer_size = REBOOTEX_MAX_SIZE,
};

static const ARKConfig ark_config = {
    .magic = ARK_CONFIG_MAGIC,
    .arkpath = DEFAULT_ARK_PATH,
    .exploit_id = "TM",
    .exec_mode = PSP_ORIG,
};

static int LoadTargetReboot(void *destination, unsigned int capacity, void *source, unsigned int unknown)
{
    if (!targetRebootFits(destination, capacity))
        return -1;
    memset(destination, 0, capacity);
    memcpy(destination, target_reboot, target_reboot_size);
    memset((void *)REBOOTEX_CONFIG, 0, sizeof(reboot_config));
    memcpy((void *)REBOOTEX_CONFIG, &reboot_config, sizeof(reboot_config));
    memcpy((void *)ARK_CONFIG, &ark_config, sizeof(ark_config));
    if (sceKernelGzipDecompress((unsigned char *)REBOOTEX_TEXT, REBOOTEX_MAX_SIZE, rebootex, NULL) < 0)
        return -1;
    return target_reboot_size;
}

int module_start(SceSize args, void *argp)
{
    if (sceKernelGetModel() != PSP_1000 || size_rebootex == 0 || loadTargetReboot() < 0)
        return -1;
    reboot_config.boot_from_fw_version = sceKernelDevkitVersion();
    sctrlHENSetLoadRebootOverrideHandler(LoadTargetReboot);
    return 0;
}

int module_stop(void)
{
    sctrlHENSetLoadRebootOverrideHandler(NULL);
    return releaseTargetReboot();
}
