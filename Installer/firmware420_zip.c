#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <pspiofilemgr.h>
#include <psppower.h>
#include <zlib.h>

#include "firmware420_zip.h"

#define MAX_ZIP_ENTRIES 1024
#define MAX_ZIP_FILE_SIZE (8 * 1024 * 1024)
#define MAX_ZIP_TOTAL_SIZE (64 * 1024 * 1024)
#define MAX_ZIP_NAME 208
#define ZIP_END_SIZE 22
#define ZIP_MAX_COMMENT 65535

typedef struct {
    char name[MAX_ZIP_NAME + 1];
    uint32_t crc;
    uint32_t compressed_size;
    uint32_t size;
    uint32_t local_offset;
    uint32_t data_offset;
    uint16_t flags;
    uint16_t method;
    int flash_file;
} ZipEntry;

static uint16_t get16(const unsigned char *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static int readAt(SceUID fd, SceOff position, void *buffer, unsigned int size)
{
    if (sceIoLseek(fd, position, PSP_SEEK_SET) != position)
        return -1;
    unsigned char *p = buffer;
    while (size) {
        int read = sceIoRead(fd, p, size);
        if (read <= 0 || (unsigned int)read > size)
            return -1;
        p += read;
        size -= read;
    }
    return 0;
}

static int safePath(const char *path)
{
    const char *segment = path;
    if (!*path)
        return 0;
    for (const unsigned char *p = (const unsigned char *)path; ; p++) {
        unsigned char c = *p;
        if (c == '/' || c == '\0') {
            size_t length = (const char *)p - segment;
            if (!length || (length == 1 && segment[0] == '.') ||
                (length == 2 && segment[0] == '.' && segment[1] == '.') ||
                segment[length - 1] == '.')
                return 0;
            if (!c)
                return 1;
            segment = (const char *)p + 1;
        } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                     (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) {
            return 0;
        }
    }
}

static int makeParents(char *path, size_t start)
{
    for (char *p = path + start; *p; p++) {
        if (*p != '/')
            continue;
        *p = '\0';
        SceIoStat stat;
        int result = sceIoGetstat(path, &stat);
        if (result < 0)
            result = sceIoMkdir(path, 0777);
        else if (!FIO_S_ISDIR(stat.st_mode))
            result = -1;
        *p = '/';
        if (result < 0)
            return result;
    }
    return 0;
}

static int findDirectory(SceUID fd, SceOff size, uint32_t *offset,
                         uint32_t *directory_size, unsigned int *entries)
{
    if (size < ZIP_END_SIZE || size > INT_MAX)
        return -1;
    unsigned int tail_size = size < ZIP_END_SIZE + ZIP_MAX_COMMENT ?
                             (unsigned int)size : ZIP_END_SIZE + ZIP_MAX_COMMENT;
    unsigned char *tail = malloc(tail_size);
    if (!tail)
        return -2;
    int result = -1;
    SceOff tail_start = size - tail_size;
    if (readAt(fd, tail_start, tail, tail_size) < 0)
        goto done;
    for (int i = (int)tail_size - ZIP_END_SIZE; i >= 0; i--) {
        const unsigned char *end = tail + i;
        if (get32(end) != 0x06054b50 ||
            (unsigned int)i + ZIP_END_SIZE + get16(end + 20) != tail_size)
            continue;
        uint32_t cd_size = get32(end + 12);
        uint32_t cd_offset = get32(end + 16);
        unsigned int count = get16(end + 10);
        if (get16(end + 4) != 0 || get16(end + 6) != 0 ||
            get16(end + 8) != count || count == 0 || count > MAX_ZIP_ENTRIES ||
            (uint64_t)cd_offset + cd_size != (uint64_t)tail_start + i)
            continue;
        *offset = cd_offset;
        *directory_size = cd_size;
        *entries = count;
        result = 0;
        break;
    }
done:
    free(tail);
    return result;
}

static int validateLocalEntry(SceUID fd, ZipEntry *entry, uint32_t directory_offset)
{
    unsigned char header[30];
    char name[MAX_ZIP_NAME + 1];
    if ((uint64_t)entry->local_offset + sizeof(header) > directory_offset ||
        readAt(fd, entry->local_offset, header, sizeof(header)) < 0 ||
        get32(header) != 0x04034b50 || get16(header + 6) != entry->flags ||
        get16(header + 8) != entry->method || get32(header + 14) != entry->crc ||
        get32(header + 18) != entry->compressed_size ||
        get32(header + 22) != entry->size)
        return -1;
    unsigned int name_size = get16(header + 26);
    uint64_t data_offset = (uint64_t)entry->local_offset + sizeof(header) +
                           name_size + get16(header + 28);
    if (!name_size || name_size > MAX_ZIP_NAME ||
        data_offset + entry->compressed_size > directory_offset ||
        readAt(fd, entry->local_offset + sizeof(header), name, name_size) < 0)
        return -1;
    name[name_size] = '\0';
    if (strlen(name) != name_size || strcmp(name, entry->name) != 0)
        return -1;
    entry->data_offset = (uint32_t)data_offset;
    return 0;
}

static int readDirectory(SceUID fd, uint32_t offset, uint32_t size,
                         ZipEntry *entries, unsigned int count)
{
    uint64_t position = offset;
    uint64_t end = (uint64_t)offset + size;
    uint64_t total = 0;
    int found = 0;
    for (unsigned int i = 0; i < count; i++) {
        unsigned char header[46];
        ZipEntry *entry = &entries[i];
        memset(entry, 0, sizeof(*entry));
        if (position + sizeof(header) > end ||
            readAt(fd, position, header, sizeof(header)) < 0 ||
            get32(header) != 0x02014b50)
            return -1;
        unsigned int name_size = get16(header + 28);
        uint64_t next = position + sizeof(header) + name_size +
                        get16(header + 30) + get16(header + 32);
        if (!name_size || name_size > MAX_ZIP_NAME || next > end ||
            get16(header + 34) != 0 ||
            readAt(fd, position + sizeof(header), entry->name, name_size) < 0)
            return -1;
        entry->name[name_size] = '\0';
        if (strlen(entry->name) != name_size)
            return -1;
        entry->flags = get16(header + 8);
        entry->method = get16(header + 10);
        entry->crc = get32(header + 16);
        entry->compressed_size = get32(header + 20);
        entry->size = get32(header + 24);
        entry->local_offset = get32(header + 42);
        if ((entry->flags & ~0x0806) != 0 ||
            (entry->method != 0 && entry->method != 8) ||
            (entry->method == 0 && entry->compressed_size != entry->size))
            return -1;
        int directory = entry->name[name_size - 1] == '/';
        unsigned int file_type = (get32(header + 38) >> 16) & 0170000;
        if ((get16(header + 4) >> 8) == 3 && file_type != 0 &&
            file_type != (directory ? 0040000 : 0100000))
            return -1;
        if (directory) {
            if (strncmp(entry->name, "flash0/", 7) != 0 || entry->size != 0)
                return -1;
            if (name_size > 7) {
                entry->name[name_size - 1] = '\0';
                int safe = safePath(entry->name + 7);
                entry->name[name_size - 1] = '/';
                if (!safe)
                    return -1;
            }
        } else if (strcmp(entry->name, "nandipl_03g.bin") != 0) {
            if (strncmp(entry->name, "flash0/", 7) != 0 ||
                !safePath(entry->name + 7) || strlen(entry->name + 7) > 200 ||
                !entry->size || entry->size > MAX_ZIP_FILE_SIZE ||
                entry->size > MAX_ZIP_TOTAL_SIZE - total)
                return -1;
            entry->flash_file = 1;
            total += entry->size;
            if (strcmp(entry->name, "flash0/vsh/etc/index_03g.dat") == 0)
                found |= 1;
            else if (strcmp(entry->name, "flash0/kd/loadexec_03g.prx") == 0)
                found |= 2;
            else if (strcmp(entry->name, "flash0/vsh/etc/version.txt") == 0)
                found |= 4;
            for (unsigned int j = 0; j < i; j++) {
                if (!entries[j].flash_file)
                    continue;
                size_t other_length = strlen(entries[j].name);
                size_t shorter = other_length < name_size ? other_length : name_size;
                if (strncasecmp(entries[j].name, entry->name, shorter) == 0 &&
                    (other_length == name_size ||
                     (other_length < name_size ? entry->name[shorter] :
                                                 entries[j].name[shorter]) == '/'))
                    return -1;
            }
        }
        if (validateLocalEntry(fd, entry, offset) < 0)
            return -1;
        for (unsigned int j = 0; j < i; j++) {
            uint64_t previous_end = (uint64_t)entries[j].data_offset +
                                    entries[j].compressed_size;
            uint64_t current_end = (uint64_t)entry->data_offset + entry->compressed_size;
            if (entry->local_offset < previous_end &&
                entries[j].local_offset < current_end)
                return -1;
        }
        position = next;
    }
    return position == end && found == 7 ? 0 : -1;
}

static int writeChunk(SceUID output, unsigned char *memory, uint32_t offset,
                      const unsigned char *buffer, unsigned int size)
{
    if (!size)
        return 0;
    if (memory) {
        memcpy(memory + offset, buffer, size);
        return 0;
    }
    return sceIoWrite(output, buffer, size) == (int)size ? 0 : -1;
}

static int extractEntry(SceUID input, const ZipEntry *entry,
                        SceUID output, unsigned char *memory,
                        uint32_t completed, uint32_t total,
                        Firmware420ZipProgressCallback progress_callback)
{
    unsigned char in_buffer[16384], out_buffer[16384];
    uint32_t remaining = entry->compressed_size;
    uint32_t offset = entry->data_offset, written = 0;
    uLong crc = crc32(0, Z_NULL, 0);
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (entry->method == 8 && inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return -1;
    int result = -1;
    for (;;) {
        if (stream.avail_in == 0 && remaining) {
            unsigned int amount = remaining < sizeof(in_buffer) ? remaining : sizeof(in_buffer);
            if (readAt(input, offset, in_buffer, amount) < 0)
                break;
            offset += amount;
            remaining -= amount;
            stream.next_in = in_buffer;
            stream.avail_in = amount;
        }
        unsigned int amount;
        int status = Z_OK;
        if (entry->method == 0) {
            amount = stream.avail_in;
            if (amount)
                memcpy(out_buffer, stream.next_in, amount);
            stream.avail_in = 0;
            if (!remaining)
                status = Z_STREAM_END;
        } else {
            stream.next_out = out_buffer;
            stream.avail_out = sizeof(out_buffer);
            unsigned int before = stream.avail_in;
            status = inflate(&stream, Z_NO_FLUSH);
            amount = sizeof(out_buffer) - stream.avail_out;
            if (status != Z_OK && status != Z_STREAM_END)
                break;
            if (status == Z_OK && before == stream.avail_in && !amount)
                break;
        }
        if (amount > entry->size - written ||
            writeChunk(output, memory, written, out_buffer, amount) < 0)
            break;
        crc = crc32(crc, out_buffer, amount);
        written += amount;
        scePowerTick(0);
        if (progress_callback && total) {
            unsigned int percentage =
                (unsigned int)(((uint64_t)completed + written) * 100 / total);
            if (percentage >= 100)
                percentage = 99;
            progress_callback(percentage);
        }
        if (status == Z_STREAM_END) {
            if (!remaining && !stream.avail_in && written == entry->size &&
                (uint32_t)crc == entry->crc)
                result = 0;
            break;
        }
    }
    if (entry->method == 8 && inflateEnd(&stream) != Z_OK)
        result = -1;
    return result;
}

int extractFirmwareZip(const char *archive_path, const char *destination, const char *version,
                       char *error, size_t error_size,
                       Firmware420ZipProgressCallback progress_callback)
{
    int is421 = strcmp(version, "4.21") == 0;
    const char *message = is421 ? "Could not open 4.21 ZIP" : "Could not open 4.20 ZIP";
    SceUID input = sceIoOpen(archive_path, PSP_O_RDONLY, 0);
    ZipEntry *entries = NULL;
    int result = -1;
    if (input < 0)
        goto report;
    SceOff size = sceIoLseek(input, 0, PSP_SEEK_END);
    uint32_t directory_offset, directory_size;
    unsigned int count;
    message = is421 ? "Invalid 4.21 ZIP directory" : "Invalid 4.20 ZIP directory";
    int directory_result = findDirectory(input, size, &directory_offset, &directory_size, &count);
    if (directory_result < 0) {
        if (directory_result == -2)
            message = is421 ? "Not enough memory for 4.21 ZIP" : "Not enough memory for 4.20 ZIP";
        goto done;
    }
    entries = malloc(count * sizeof(*entries));
    if (!entries) {
        message = is421 ? "Not enough memory for 4.21 ZIP" : "Not enough memory for 4.20 ZIP";
        goto done;
    }
    if (readDirectory(input, directory_offset, directory_size, entries, count) < 0)
        goto done;
    uint32_t total_size = 0;
    for (unsigned int i = 0; i < count; i++) {
        if (!entries[i].flash_file)
            continue;
        if (entries[i].size > MAX_ZIP_TOTAL_SIZE - total_size)
            goto done;
        total_size += entries[i].size;
    }
    if (!total_size)
        goto done;
    for (unsigned int i = 0; i < count; i++) {
        if (strcmp(entries[i].name, "flash0/vsh/etc/version.txt") != 0)
            continue;
        unsigned char version_data[512];
        if (entries[i].size >= sizeof(version_data) ||
            extractEntry(input, &entries[i], -1, version_data, 0, 0, NULL) < 0)
            goto done;
        version_data[entries[i].size] = '\0';
        char expected[32];
        int length = snprintf(expected, sizeof(expected), "release:%s:", version);
        if (length < 0 || (size_t)length >= sizeof(expected) ||
            strncmp((const char *)version_data, expected, length) != 0)
            goto done;
    }
    message = is421 ? "Failed extracting 4.21 ZIP" : "Failed extracting 4.20 ZIP";
    uint32_t completed = 0;
    for (unsigned int i = 0; i < count; i++) {
        if (!entries[i].flash_file)
            continue;
        char path[384];
        int length = snprintf(path, sizeof(path), "%s/%s", destination, entries[i].name + 7);
        if (length < 0 || (size_t)length >= sizeof(path) ||
            makeParents(path, strlen(destination) + 1) < 0)
            goto done;
        SceUID output = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (output < 0)
            goto done;
        int extracted = extractEntry(input, &entries[i], output, NULL,
                                     completed, total_size, progress_callback);
        int closed = sceIoClose(output);
        if (extracted < 0 || closed < 0) {
            sceIoRemove(path);
            goto done;
        }
        completed += entries[i].size;
    }
    result = 0;
done:
    free(entries);
    if (sceIoClose(input) < 0 && result == 0) {
        message = is421 ? "Could not close 4.21 ZIP" : "Could not close 4.20 ZIP";
        result = -1;
    }
    if (result == 0 && progress_callback)
        progress_callback(100);
report:
    if (result < 0 && error && error_size)
        snprintf(error, error_size, "%s", message);
    return result;
}

int extractFirmware420Zip(const char *archive_path, const char *destination,
                          char *error, size_t error_size,
                          Firmware420ZipProgressCallback progress_callback)
{
    return extractFirmwareZip(archive_path, destination, "4.20",
                              error, error_size, progress_callback);
}
