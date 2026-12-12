#ifndef TM_PSAR_STREAM_H
#define TM_PSAR_STREAM_H

static int preparePsarWindow(u8 *buffer, int buffer_size, int output_size,
                             int file_size, int position, int *window_start,
                             SceUID fd)
{
    int start = *window_start;
    if (start < 0 || start > file_size || position < start ||
        position > file_size || position - start > buffer_size)
        return -1;

    int remaining = file_size - start;
    int available = remaining < buffer_size ? remaining : buffer_size;
    int consumed = position - start;
    if (consumed > available)
        return -1;

    /* The reader may consume a record header, a full output-sized chunk,
       and an extra 16 bytes before it can report a decode error. */
    if (remaining <= buffer_size ||
        available - consumed >= output_size + 0x270)
        return 0;
    if (consumed == 0)
        return -1;

    memmove(buffer, buffer + consumed, buffer_size - consumed);
    int needed = file_size - start - buffer_size;
    if (needed > consumed)
        needed = consumed;
    u8 *refill = buffer + buffer_size - consumed;
    memset(refill, 0, consumed);
    int total_read = 0;
    while (total_read < needed) {
        int read_size = sceIoRead(fd, refill + total_read, needed - total_read);
        if (read_size <= 0)
            return read_size < 0 ? read_size : -1;
        total_read += read_size;
    }

    *window_start = position;
    return pspPSARSetBufferPosition(position);
}

#endif
