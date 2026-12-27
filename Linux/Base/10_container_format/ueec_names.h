#ifndef UEEC_NAMES_H
#define UEEC_NAMES_H

#include "ueec_wire.h"

typedef struct {
    const uint8_t *data;
    size_t length;
} ueec_name_view;

ueec_wire_status ueec_name_data_size(
    const uint8_t *lengths,
    size_t name_count,
    size_t *result
);

ueec_wire_status ueec_validate_names(
    const uint8_t *lengths,
    size_t name_count,
    const uint16_t *indexes,
    size_t package_count,
    const uint8_t *name_data,
    size_t name_data_size
);

ueec_wire_status ueec_get_name(
    const uint8_t *lengths,
    size_t name_count,
    const uint8_t *name_data,
    size_t name_data_size,
    uint16_t index,
    ueec_name_view *result
);

#endif
