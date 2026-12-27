#include "ueec_names.h"

ueec_wire_status ueec_name_data_size(
    const uint8_t *lengths,
    size_t name_count,
    size_t *result
)
{
    if (!result || (!lengths && name_count != 0))
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (name_count > UINT16_MAX)
        return UEEC_WIRE_INVALID_COUNTS;

    size_t total = 0;

    for (size_t i = 0; i < name_count; ++i) {

        if (lengths[i] == 0)
            return UEEC_WIRE_INVALID_NAME_LENGTH;

        if (lengths[i] > SIZE_MAX - total)
            return UEEC_WIRE_VALUE_OVERFLOW;

        total += lengths[i];
    }

    *result = total;

    return UEEC_WIRE_OK;
}

static ueec_wire_status validate_name_data(
    const uint8_t *lengths,
    size_t name_count,
    const uint8_t *name_data,
    size_t name_data_size
)
{
    if (!name_data && name_data_size != 0)
        return UEEC_WIRE_INVALID_ARGUMENT;

    size_t expected;

    ueec_wire_status status =
        ueec_name_data_size(
            lengths, name_count, &expected
        );

    if (status != UEEC_WIRE_OK)
        return status;

    if (name_data_size < expected)
        return UEEC_WIRE_TRUNCATED;

    if (name_data_size > expected)
        return UEEC_WIRE_INVALID_NAME_DATA;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_validate_names(
    const uint8_t *lengths,
    size_t name_count,
    const uint16_t *indexes,
    size_t package_count,
    const uint8_t *name_data,
    size_t name_data_size
)
{
    if (!indexes && package_count != 0)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (package_count > UINT16_MAX)
        return UEEC_WIRE_INVALID_COUNTS;

    ueec_wire_status status = validate_name_data(
        lengths, name_count,
        name_data, name_data_size
    );

    if (status != UEEC_WIRE_OK)
        return status;

    for (size_t i = 0; i < package_count; ++i) {

        if (indexes[i] >= name_count)
            return UEEC_WIRE_INVALID_NAME_INDEX;
    }

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_get_name(
    const uint8_t *lengths,
    size_t name_count,
    const uint8_t *name_data,
    size_t name_data_size,
    uint16_t index,
    ueec_name_view *result
)
{
    if (!result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    ueec_wire_status status = validate_name_data(
        lengths, name_count,
        name_data, name_data_size
    );

    if (status != UEEC_WIRE_OK)
        return status;

    if (index >= name_count)
        return UEEC_WIRE_INVALID_NAME_INDEX;

    size_t offset = 0;

    for (size_t i = 0; i < index; ++i)
        offset += lengths[i];

    ueec_name_view view = {
        .data = name_data + offset,
        .length = lengths[index]
    };

    *result = view;

    return UEEC_WIRE_OK;
}
