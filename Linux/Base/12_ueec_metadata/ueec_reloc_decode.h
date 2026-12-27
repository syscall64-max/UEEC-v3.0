#ifndef UEEC_RELOC_DECODE_H
#define UEEC_RELOC_DECODE_H

#include "ueec_meta_status.h"
#include "ueec_reloc_flat16.h"

/*
 * Validate and count all relocation records.
 *
 * The input must remain immutable during decoding.
 * Output storage must not overlap input storage.
 */

ueec_meta_status ueec_flat16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    size_t *count
);

ueec_meta_status ueec_flat16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_flat16_record *records,
    size_t capacity,
    size_t *written
);

#endif
