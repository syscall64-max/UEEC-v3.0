#ifndef UEEC_IR_PAYLOAD_H
#define UEEC_IR_PAYLOAD_H

#include "ir_status.h"

#include <stddef.h>
#include <stdint.h>

#define UEEC_IR_MAX_PAYLOAD_SIZE \
    (64u * 1024u * 1024u)

typedef enum {
    UEEC_IR_PAYLOAD_NONE = 0,
    UEEC_IR_PAYLOAD_FILE,
    UEEC_IR_PAYLOAD_ZERO_FILL
} ueec_ir_payload_kind;

typedef struct ueec_ir_payload ueec_ir_payload;

typedef struct {

    ueec_ir_payload_kind kind;

    const uint8_t *data;

    size_t file_size;
    uint64_t logical_size;

} ueec_ir_payload_view;

/*
 * The output slot must contain NULL.
 * FILE payload bytes are copied.
 * On failure, the output slot is unchanged.
 */
ueec_ir_status ueec_ir_payload_create(
    ueec_ir_payload_kind kind,
    const uint8_t *data,
    size_t file_size,
    uint64_t logical_size,
    ueec_ir_payload **result
);

ueec_ir_status ueec_ir_payload_get(
    const ueec_ir_payload *payload,
    ueec_ir_payload_view *result
);

void ueec_ir_payload_destroy(
    ueec_ir_payload **payload
);

#endif
