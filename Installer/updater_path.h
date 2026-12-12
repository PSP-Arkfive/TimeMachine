#ifndef TM_UPDATER_PATH_H
#define TM_UPDATER_PATH_H

static SceUID openFirmwareUpdater(const char *name, const char *go_name,
                                  int is_go, int allow_fallback,
                                  char *path, size_t path_size)
{
    const char *names[] = { is_go ? go_name : name, name };
    const char *devices[] = { "ms0:", "ef0:" };
    int name_count = is_go && allow_fallback && strcmp(name, go_name) != 0 ? 2 : 1;
    int device_count = is_go ? 2 : 1;
    SceUID fd = -1;

    for (int i = 0; i < name_count; i++) {
        for (int j = 0; j < device_count; j++) {
            if (snprintf(path, path_size, "%s/%s", devices[j], names[i]) >= (int)path_size)
                return -1;
            fd = sceIoOpen(path, PSP_O_RDONLY, 0);
            if (fd >= 0)
                return fd;
        }
    }
    return fd;
}

#endif
