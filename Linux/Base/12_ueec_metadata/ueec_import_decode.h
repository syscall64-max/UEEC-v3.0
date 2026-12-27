#ifndef UEEC_IMPORT_DECODE_H
#define UEEC_IMPORT_DECODE_H

#include "ueec_meta_status.h"
#include "ueec_import16.h"

typedef struct {
    size_t library_count;
    size_t record_count;
} ueec_import16_counts;

/*
 * Library and symbol names are borrowed input views.
 *
 * Library records reference the caller's record array.
 *
 * Input and output arrays must not overlap.
 */

ueec_meta_status ueec_import16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_import16_counts *result
);

ueec_meta_status ueec_import16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_import_library16 *libraries,
    size_t library_capacity,
    ueec_import_record16 *records,
    size_t record_capacity,
    ueec_import16_counts *written
);

#endif
