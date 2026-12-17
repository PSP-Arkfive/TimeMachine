#ifndef TM_FIRMWARE420_ZIP_H
#define TM_FIRMWARE420_ZIP_H

#include <stddef.h>

int extractFirmware420Zip(const char *archive, const char *destination,
                          char *error, size_t error_size);

#endif
