#include "ir_payload.h"

#include <stdlib.h>
#include <string.h>

struct ueec_ir_payload {

    ueec_ir_payload_kind kind;

    uint8_t *data;

    size_t file_size;
    uint64_t logical_size;

};

ueec_ir_status ueec_ir_payload_create(
    ueec_ir_payload_kind kind,
    const uint8_t *data,
    size_t file_size,
    uint64_t logical_size,
    ueec_ir_payload **result
)
{
    if (!result || *result != NULL)
        return UEEC_IR_INVALID_ARGUMENT;

    switch (kind) {

    case UEEC_IR_PAYLOAD_NONE:

        if (data || file_size || logical_size)
            return UEEC_IR_INVALID_PAYLOAD;

        break;

    case UEEC_IR_PAYLOAD_FILE:

        if (file_size > UEEC_IR_MAX_PAYLOAD_SIZE)
            return UEEC_IR_LIMIT_EXCEEDED;

        if (file_size != 0 && !data)
            return UEEC_IR_INVALID_PAYLOAD;

        if (logical_size != (uint64_t)file_size)
            return UEEC_IR_INVALID_PAYLOAD;

        break;

    case UEEC_IR_PAYLOAD_ZERO_FILL:

        if (data || file_size)
            return UEEC_IR_INVALID_PAYLOAD;

        break;

    default:
        return UEEC_IR_INVALID_PAYLOAD;
    }

    ueec_ir_payload *payload =
        malloc(sizeof(*payload));

    if (!payload)
        return UEEC_IR_OUT_OF_MEMORY;

    *payload = (ueec_ir_payload){
        .kind = kind,
        .data = NULL,
        .file_size = file_size,
        .logical_size = logical_size
    };

    if (kind == UEEC_IR_PAYLOAD_FILE &&
        file_size != 0) {

        payload->data = malloc(file_size);

        if (!payload->data) {
            free(payload);
            return UEEC_IR_OUT_OF_MEMORY;
        }

        memcpy(payload->data, data, file_size);
    }

    *result = payload;

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_payload_get(
    const ueec_ir_payload *payload,
    ueec_ir_payload_view *result
)
{
    if (!payload || !result)
        return UEEC_IR_INVALID_ARGUMENT;

    *result = (ueec_ir_payload_view){
        .kind = payload->kind,
        .data = payload->data,
        .file_size = payload->file_size,
        .logical_size = payload->logical_size
    };

    return UEEC_IR_OK;
}

void ueec_ir_payload_destroy(
    ueec_ir_payload **payload
)
{
    if (!payload || !*payload)
        return;

    free((*payload)->data);

    free(*payload);

    *payload = NULL;
}
