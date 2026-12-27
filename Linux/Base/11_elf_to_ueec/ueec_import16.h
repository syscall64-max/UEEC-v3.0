#ifndef UEEC_IMPORT16_H
#define UEEC_IMPORT16_H

#include "ueec_import.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t kind;

    uint16_t section;
    uint16_t offset;

    const uint8_t *name;
    size_t name_length;

    uint16_t ordinal;
} ueec_import_record16;

typedef struct {
    const uint8_t *name;
    size_t name_length;

    const ueec_import_record16 *records;
    size_t record_count;
} ueec_import_library16;

bool ueec_import16_size(
    const ueec_import_library16 *libraries,
    size_t count,
    size_t *result
);

bool ueec_import16_encode(
    const ueec_import_library16 *libraries,
    size_t count,
    uint8_t endian,
    uint8_t *output,
    size_t capacity,
    size_t *written
);

#endif
