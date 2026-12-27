#ifndef UEEC_EXPORT_FLAT16_H
#define UEEC_EXPORT_FLAT16_H

#include "ueec_export.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t section;
    uint16_t offset;
    const uint8_t *name;
    size_t name_length;
} ueec_export_record16;

bool ueec_export_flat16_size(
    const ueec_export_record16 *records,
    size_t count,
    size_t *result
);

bool ueec_export_flat16_encode(
    const ueec_export_record16 *records,
    size_t count,
    uint8_t endian,
    uint8_t *output,
    size_t capacity,
    size_t *written
);

#endif
