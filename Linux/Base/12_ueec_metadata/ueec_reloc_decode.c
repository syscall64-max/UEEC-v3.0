#include "ueec_reloc_decode.h"

static uint64_t read_uint(
    const uint8_t *data,
    size_t width,
    uint8_t endian
)
{
    uint64_t value = 0;

    for (size_t i = 0; i < width; ++i) {

        size_t index =
            endian == UEEC_ENDIAN_LITTLE
            ? width - 1u - i
            : i;

        value = (value << 8) | data[index];
    }

    return value;
}

static ueec_meta_status walk_records(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_flat16_record *records,
    size_t *result
)
{
    if (!data || !result)
        return UEEC_META_INVALID_ARGUMENT;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_META_INVALID_ENDIAN;

    if (size < 4u)
        return UEEC_META_TRUNCATED;

    uint64_t format =
        read_uint(data, 2, endian);

    uint64_t design =
        read_uint(data + 2, 2, endian);

    if (format != 0)
        return UEEC_META_UNSUPPORTED_FORMAT;

    if (design != UEEC_RELOC_DESIGN_FLAT)
        return UEEC_META_UNSUPPORTED_DESIGN;

    size_t position = 4;
    size_t total = 0;

    while (position < size) {

        if (size - position < 2u)
            return UEEC_META_TRUNCATED;

        uint16_t pair = (uint16_t)
            read_uint(
                data + position,
                2, endian
            );

        position += 2;

        unsigned count_format = pair >> 10;

        if (count_format > 2)
            return UEEC_META_UNSUPPORTED_COUNT_WIDTH;

        size_t width = (size_t)2u << count_format;

        if (size - position < width)
            return UEEC_META_TRUNCATED;

        uint64_t count = read_uint(
            data + position,
            width,
            endian
        );

        position += width;

        if (count == 0)
            return UEEC_META_INVALID_COUNT;

        if (count > (size - position) / 2u)
            return UEEC_META_TRUNCATED;

        if (count > SIZE_MAX - total)
            return UEEC_META_OVERFLOW;

        uint8_t target = (uint8_t)(
            (pair & 0x1fu) + 1u
        );

        uint8_t source = (uint8_t)(
            ((pair >> 5) & 0x1fu) + 1u
        );

        size_t entries = (size_t)count;

        for (size_t i = 0; i < entries; ++i) {

            if (records) {

                uint16_t entry = (uint16_t)
                    read_uint(
                        data + position,
                        2, endian
                    );

                records[total + i] =
                    (ueec_flat16_record) {
                        .target_section = target,
                        .source_section = source,
                        .offset = entry & 0x0fffu,
                        .type = (uint8_t)(entry >> 12)
                    };
            }

            position += 2;
        }

        total += entries;
    }

    if (total == 0)
        return UEEC_META_INVALID_COUNT;

    *result = total;

    return UEEC_META_OK;
}

ueec_meta_status ueec_flat16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    size_t *count
)
{
    return walk_records(
        data, size, endian,
        NULL, count
    );
}

ueec_meta_status ueec_flat16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_flat16_record *records,
    size_t capacity,
    size_t *written
)
{
    if (!records || !written)
        return UEEC_META_INVALID_ARGUMENT;

    size_t required;

    ueec_meta_status status =
        ueec_flat16_measure(
            data, size, endian,
            &required
        );

    if (status != UEEC_META_OK)
        return status;

    if (capacity < required)
        return UEEC_META_INSUFFICIENT_CAPACITY;

    size_t decoded;

    status = walk_records(
        data, size, endian,
        records, &decoded
    );

    if (status != UEEC_META_OK)
        return status;

    *written = decoded;

    return UEEC_META_OK;
}
