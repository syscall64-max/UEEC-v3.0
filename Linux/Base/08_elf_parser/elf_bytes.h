#ifndef UEEC_ELF_BYTES_H
#define UEEC_ELF_BYTES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Internal helper.
 * The caller must validate the input range.
 * Supported widths: 2, 4 and 8 bytes.
 */
static inline uint64_t ueec_elf_read_uint(
    const uint8_t *data,
    size_t width,
    bool little_endian
)
{
    uint64_t value = 0;

    for (size_t i = 0; i < width; ++i) {
        size_t index = little_endian
            ? width - 1 - i
            : i;

        value = (value << 8) | data[index];
    }

    return value;
}

#endif
