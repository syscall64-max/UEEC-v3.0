#include "ueec_export_decode.h"

#include <string.h>

#define EXPORT_HEADER_SIZE 8u
#define EXPORT_ENTRY_SIZE 6u

static uint16_t read_u16(
    const uint8_t *data,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE)
        return (uint16_t)(
            (uint16_t)data[0] |
            ((uint16_t)data[1] << 8)
        );

    return (uint16_t)(
        ((uint16_t)data[0] << 8) |
        (uint16_t)data[1]
    );
}

static int compare_names(
    const uint8_t *a,
    size_t a_length,
    const uint8_t *b,
    size_t b_length
)
{
    size_t minimum =
        a_length < b_length
        ? a_length : b_length;

    int result = memcmp(a, b, minimum);

    if (result != 0)
        return result;

    return (a_length > b_length) -
           (a_length < b_length);
}

static ueec_meta_status walk_exports(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_export_record16 *records,
    size_t *result
)
{
    if (!data || !result)
        return UEEC_META_INVALID_ARGUMENT;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_META_INVALID_ENDIAN;

    if (size < EXPORT_HEADER_SIZE)
        return UEEC_META_TRUNCATED;

    uint16_t format =
        read_u16(data, endian);

    uint16_t design =
        read_u16(data + 2, endian);

    uint16_t repeated_format =
        read_u16(data + 4, endian);

    if (format != UEEC_EXPORT_FORMAT_16)
        return UEEC_META_UNSUPPORTED_FORMAT;

    if (design != UEEC_EXPORT_DESIGN_SIMPLE_FLAT)
        return UEEC_META_UNSUPPORTED_DESIGN;

    if (repeated_format != format)
        return UEEC_META_FORMAT_MISMATCH;

    size_t count =
        read_u16(data + 6, endian);

    if (count == 0)
        return UEEC_META_INVALID_COUNT;

    if (count >
        (size - EXPORT_HEADER_SIZE) / EXPORT_ENTRY_SIZE)
        return UEEC_META_TRUNCATED;

    size_t name_base =
        EXPORT_HEADER_SIZE +
        count * EXPORT_ENTRY_SIZE;

    size_t name_data_size = size - name_base;

    const uint8_t *previous_name = NULL;
    size_t previous_length = 0;

    for (size_t i = 0; i < count; ++i) {

        size_t position =
            EXPORT_HEADER_SIZE +
            i * EXPORT_ENTRY_SIZE;

        uint16_t word = read_u16(
            data + position, endian
        );

        uint16_t offset = read_u16(
            data + position + 2, endian
        );

        size_t name_offset = read_u16(
            data + position + 4, endian
        );

        size_t length = word >> 5;

        uint8_t section =
            (uint8_t)((word & 0x1fu) + 1u);

        if (length == 0)
            return UEEC_META_INVALID_NAME_LENGTH;

        if (name_offset > name_data_size ||
            length > name_data_size - name_offset)
            return UEEC_META_INVALID_NAME_OFFSET;

        const uint8_t *name =
            data + name_base + name_offset;

        if (memchr(name, 0, length))
            return UEEC_META_INVALID_NAME_DATA;

        if (previous_name) {

            int comparison = compare_names(
                previous_name,
                previous_length,
                name,
                length
            );

            if (comparison == 0)
                return UEEC_META_DUPLICATE_NAME;

            if (comparison > 0)
                return UEEC_META_UNSORTED_NAMES;
        }

        if (records) {

            records[i] = (ueec_export_record16) {
                .section = section,
                .offset = offset,
                .name = name,
                .name_length = length
            };
        }

        previous_name = name;
        previous_length = length;
    }

    *result = count;

    return UEEC_META_OK;
}

ueec_meta_status ueec_export_flat16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    size_t *count
)
{
    return walk_exports(
        data, size, endian,
        NULL, count
    );
}

ueec_meta_status ueec_export_flat16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_export_record16 *records,
    size_t capacity,
    size_t *written
)
{
    if (!records || !written)
        return UEEC_META_INVALID_ARGUMENT;

    size_t required;

    ueec_meta_status status =
        ueec_export_flat16_measure(
            data, size, endian,
            &required
        );

    if (status != UEEC_META_OK)
        return status;

    if (capacity < required)
        return UEEC_META_INSUFFICIENT_CAPACITY;

    size_t decoded;

    status = walk_exports(
        data, size, endian,
        records, &decoded
    );

    if (status != UEEC_META_OK)
        return status;

    *written = decoded;

    return UEEC_META_OK;
}
