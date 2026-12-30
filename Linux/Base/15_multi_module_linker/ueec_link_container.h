#ifndef UEEC_LINK_CONTAINER_H
#define UEEC_LINK_CONTAINER_H

#include "ueec_link_mapping.h"
#include "ueec_link_names.h"

typedef enum {
    UEEC_LINK_CONTAINER_OK = 0,
    UEEC_LINK_CONTAINER_INVALID_ARGUMENT,
    UEEC_LINK_CONTAINER_INVALID_INPUT,
    UEEC_LINK_CONTAINER_ENDIAN_MISMATCH,
    UEEC_LINK_CONTAINER_DUPLICATE_NAME,
    UEEC_LINK_CONTAINER_OVERFLOW,
    UEEC_LINK_CONTAINER_OUT_OF_MEMORY,
    UEEC_LINK_CONTAINER_INVALID_OUTPUT
} ueec_link_container_status;

typedef struct {
    uint8_t *data;

    size_t size;

} ueec_link_container;

/*
 * Inputs must have been validated independently.
 *
 * All inputs must use the same metadata byte order.
 *
 * The output format is at least as wide as the
 * widest input format and is promoted if necessary.
 *
 * Package order and local section order are preserved.
 *
 * The output owns its complete serialized container.
 *
 * Result must be zero-initialized.
 * Output remains unchanged on failure.
 *
 * No runtime addresses or payload execution.
 */

ueec_link_container_status ueec_link_container_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_container *result
);

void ueec_link_container_destroy(
    ueec_link_container *container
);

#endif
