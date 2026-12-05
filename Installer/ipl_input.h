#ifndef TM_IPL_INPUT_H
#define TM_IPL_INPUT_H

static int unwrapIpl(u8 *input, u8 *output, int size, int capacity)
{
    if (size <= 0 || size > capacity)
        return -1;
    if (size >= 0x64) {
        u32 mode;
        memcpy(&mode, input + 0x60, sizeof(mode));
        if (mode == 1 || mode == 0x10001)
            return size;
    }

    int decoded = pspDecryptPRX(input, output, size);
    if (decoded <= 0 || decoded > capacity)
        return decoded < 0 ? decoded : -1;
    memcpy(input, output, decoded);
    return decoded;
}

#endif
