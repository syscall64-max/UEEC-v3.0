#ifndef UEEC_RELOC_FLAT16_H
#define UEEC_RELOC_FLAT16_H

#include "ueec_reloc.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t target_section;
    uint8_t source_section;
    uint16_t offset;
    uint8_t type;
} ueec_flat16_record;

bool ueec_flat16_size(
    const ueec_flat16_record *records,
    size_t count,
    size_t *result
);

bool ueec_flat16_encode(
    const ueec_flat16_record *records,
    size_t count,
    uint8_t endian,
    uint8_t *output,
    size_t capacity,
    size_t *written
);

#endif
