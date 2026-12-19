#ifndef TM_FIRMWARE420_ZIP_H
#define TM_FIRMWARE420_ZIP_H

#include <stddef.h>

typedef void (*Firmware420ZipProgressCallback)(unsigned int percentage);

int extractFirmwareZip(const char *archive, const char *destination, const char *version,
                       char *error, size_t error_size,
                       Firmware420ZipProgressCallback progress_callback);
int extractFirmware420Zip(const char *archive, const char *destination,
                          char *error, size_t error_size,
                          Firmware420ZipProgressCallback progress_callback);

#endif
