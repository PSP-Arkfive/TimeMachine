#ifndef TM_TARGET_REBOOT_H
#define TM_TARGET_REBOOT_H

#include <pspiofilemgr.h>

#define TM_STRINGIFY_INNER(value) #value
#define TM_STRINGIFY(value) TM_STRINGIFY_INNER(value)
#define TM_TARGET_DIR "/TM/" TM_STRINGIFY(TM_FIRMWARE) TM_CFW

#ifdef TM_INCLUDE_REBOOT_LOADER
static unsigned char *target_reboot;
static int target_reboot_size;
static SceUID target_reboot_block = -1;

static int targetRebootFits(void *destination, unsigned int capacity)
{
    return destination && target_reboot && target_reboot_size > 0 &&
           (unsigned int)target_reboot_size <= capacity;
}

static int releaseTargetReboot(void)
{
    if (target_reboot_block < 0)
        return 0;
    int result = sceKernelFreePartitionMemory(target_reboot_block);
    if (result < 0)
        return result;
    target_reboot_block = -1;
    target_reboot = NULL;
    target_reboot_size = 0;
    return 0;
}

static int loadTargetReboot(void)
{
    char path[80];
    int model = sceKernelGetModel();
    if (target_reboot_block >= 0 || model < 0 || model > 10)
        return -1;
    snprintf(path, sizeof(path), "ms0:" TM_TARGET_DIR "/reboot_%02dg.bin", model + 1);
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return fd;
    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    SceUID block = -1;
    unsigned char *buffer = NULL;
    int result = -1;
    if (size > 0 && size <= 0x20000) {
        block = sceKernelAllocPartitionMemory(PSP_MEMORY_PARTITION_USER,
                                             "tm_reboot", PSP_SMEM_Low,
                                             (SceSize)size, NULL);
        if (block < 0) {
            result = block;
        } else {
            buffer = sceKernelGetBlockHeadAddr(block);
            if (buffer && sceIoLseek(fd, 0, PSP_SEEK_SET) == 0) {
                int read = sceIoRead(fd, buffer, (SceSize)size);
                result = read == size ? 0 : (read < 0 ? read : -1);
            }
        }
    }
    int close_result = sceIoClose(fd);
    if (close_result < 0 && result == 0)
        result = close_result;
    if (result == 0) {
        target_reboot = buffer;
        target_reboot_size = size;
        target_reboot_block = block;
    } else if (block >= 0) {
        int free_result = sceKernelFreePartitionMemory(block);
        if (free_result < 0)
            result = free_result;
    }
    return result;
}

#endif

#endif
