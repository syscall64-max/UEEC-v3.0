#ifndef UEEC_LINK_NAMES_H
#define UEEC_LINK_NAMES_H

#include "ueec_link_input.h"

typedef enum {
    UEEC_LINK_NAMES_OK = 0,
    UEEC_LINK_NAMES_INVALID_ARGUMENT,
    UEEC_LINK_NAMES_INVALID_NAME,
    UEEC_LINK_NAMES_DUPLICATE_NAME,
    UEEC_LINK_NAMES_OVERFLOW,
    UEEC_LINK_NAMES_OUT_OF_MEMORY
} ueec_link_names_status;

typedef struct {
    size_t name_count;

    uint8_t *lengths;

    size_t index_count;

    uint16_t *indexes;

    size_t data_size;

    uint8_t *data;

} ueec_link_names;

/*
 * Package order is preserved.
 *
 * Names must be unique, nonempty and NUL-free.
 * Comparisons are exact and case-sensitive.
 *
 * The name table owns all output arrays.
 * Input names are copied into owned storage.
 *
 * Result must be zero-initialized.
 * Output remains unchanged on failure.
 */

ueec_link_names_status ueec_link_names_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_names *result
);

void ueec_link_names_destroy(
    ueec_link_names *names
);

#endif
