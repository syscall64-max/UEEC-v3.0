#include "ueec_abs64.h"

ueec_abs64_status ueec_abs64_read(
    const uint8_t *data,
    size_t size,
    size_t offset,
    uint64_t *result
)
{
    if (!data || !result)
        return UEEC_ABS64_INVALID_ARGUMENT;

    if (offset > size ||
        UEEC_ABS64_WIDTH > size - offset)
        return UEEC_ABS64_INVALID_TARGET_OFFSET;

    uint64_t value = 0;

    for (size_t i = 0;
         i < UEEC_ABS64_WIDTH;
         ++i) {

        value |=
            (uint64_t)data[offset + i] << (8u * i);
    }

    *result = value;

    return UEEC_ABS64_OK;
}

ueec_abs64_status ueec_abs64_calculate(
    uint64_t source_address,
    uint64_t source_data_size,
    uint64_t source_offset,
    uint64_t *result
)
{
    if (!result)
        return UEEC_ABS64_INVALID_ARGUMENT;

    if (source_offset >= source_data_size)
        return UEEC_ABS64_INVALID_SOURCE_OFFSET;

    if (source_offset > UINT64_MAX - source_address)
        return UEEC_ABS64_OVERFLOW;

    *result = source_address + source_offset;

    return UEEC_ABS64_OK;
}

ueec_abs64_status ueec_abs64_write(
    uint8_t *data,
    size_t size,
    size_t offset,
    uint64_t value
)
{
    if (!data)
        return UEEC_ABS64_INVALID_ARGUMENT;

    if (offset > size ||
        UEEC_ABS64_WIDTH > size - offset)
        return UEEC_ABS64_INVALID_TARGET_OFFSET;

    for (size_t i = 0;
         i < UEEC_ABS64_WIDTH;
         ++i) {

        data[offset + i] = (uint8_t)value;

        value >>= 8;
    }

    return UEEC_ABS64_OK;
}
