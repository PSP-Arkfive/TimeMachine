#ifndef __FLASHEMU_H__
#define __FLASHEMU_H__

#include <pspiofilemgr_kernel.h>
#include <pspkernel.h>

extern char *tm_path;

int InstallFlashEmu();
int UninstallFlashEmu();
void PrepareRebootFlashEmu();
u32 findTargetFunction(SceModule *mod, const u32 *signature, unsigned int words);

#endif
