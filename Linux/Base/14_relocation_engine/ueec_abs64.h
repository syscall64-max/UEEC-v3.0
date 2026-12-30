#ifndef UEEC_ABS64_H
#define UEEC_ABS64_H

#include <stddef.h>
#include <stdint.h>

#define UEEC_ABS64_WIDTH 8u

typedef enum {
    UEEC_ABS64_OK = 0,
    UEEC_ABS64_INVALID_ARGUMENT,
    UEEC_ABS64_INVALID_TARGET_OFFSET,
    UEEC_ABS64_INVALID_SOURCE_OFFSET,
    UEEC_ABS64_OVERFLOW
} ueec_abs64_status;

/*
 * x86-64 payload byte order is little-endian.
 * It is independent of container metadata byte order.
 */

ueec_abs64_status ueec_abs64_read(
    const uint8_t *data,
    size_t size,
    size_t offset,
    uint64_t *result
);

ueec_abs64_status ueec_abs64_calculate(
    uint64_t source_address,
    uint64_t source_data_size,
    uint64_t source_offset,
    uint64_t *result
);

ueec_abs64_status ueec_abs64_write(
    uint8_t *data,
    size_t size,
    size_t offset,
    uint64_t value
);

#endif
