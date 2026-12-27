#ifndef UEEC_EXPORT_DECODE_H
#define UEEC_EXPORT_DECODE_H

#include "ueec_meta_status.h"
#include "ueec_export_flat16.h"

/*
 * Decoded names are non-owning views into the input.
 *
 * The caller must preserve the input buffer
 * for the lifetime of the decoded records.
 *
 * Output storage must not overlap input storage.
 */

ueec_meta_status ueec_export_flat16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    size_t *count
);

ueec_meta_status ueec_export_flat16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_export_record16 *records,
    size_t capacity,
    size_t *written
);

#endif
