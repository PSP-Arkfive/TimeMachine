#ifndef TM_CIPL_PACKAGE_H
#define TM_CIPL_PACKAGE_H

#include <stdio.h>
#include <string.h>

#define CIPL_REQUIRED_FILE_COUNT 3

static int ciplFileIndex(const char *name, int model)
{
    if (strcmp(name, "msipl.bin") == 0)
        return 0;
    if (strcmp(name, "msipl.raw") == 0)
        return 1;

    char expected[16];
    if (model < 0 || model > 98)
        return -1;
    snprintf(expected, sizeof(expected), "msipl_%02dg.bin", model + 1);
    return strcmp(name, expected) == 0 ? 2 : -1;
}

#endif
