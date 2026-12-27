#include "ueec_import_decode.h"

#include <stdlib.h>
#include <string.h>

static uint16_t read_u16(
    const uint8_t *data,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE)
        return (uint16_t)(
            data[0] |
            ((uint16_t)data[1] << 8)
        );

    return (uint16_t)(
        ((uint16_t)data[0] << 8) |
        data[1]
    );
}

static ueec_meta_status read_name(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    size_t *position,
    const uint8_t **name,
    size_t *length
)
{
    if (size - *position < 2)
        return UEEC_META_TRUNCATED;

    size_t count = read_u16(
        data + *position, endian
    );

    *position += 2;

    if (count == 0)
        return UEEC_META_INVALID_NAME_LENGTH;

    if (count > size - *position)
        return UEEC_META_TRUNCATED;

    const uint8_t *value =
        data + *position;

    if (memchr(value, 0, count))
        return UEEC_META_INVALID_NAME_DATA;

    *name = value;
    *length = count;

    *position += count;

    return UEEC_META_OK;
}

static ueec_meta_status walk_imports(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_import_library16 *libraries,
    ueec_import_record16 *records,
    uint32_t *slots,
    ueec_import16_counts *result
)
{
    if (!data || !result)
        return UEEC_META_INVALID_ARGUMENT;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_META_INVALID_ENDIAN;

    if (size < 6)
        return UEEC_META_TRUNCATED;

    if (read_u16(data, endian) != 0)
        return UEEC_META_UNSUPPORTED_FORMAT;

    if (read_u16(data + 2, endian) !=
        UEEC_IMPORT_DESIGN_0)
        return UEEC_META_UNSUPPORTED_DESIGN;

    size_t library_count =
        read_u16(data + 4, endian);

    if (library_count == 0)
        return UEEC_META_INVALID_COUNT;

    size_t position = 6;
    size_t total = 0;

    for (size_t i = 0;
         i < library_count;
         ++i) {

        const uint8_t *library_name;
        size_t library_length;

        ueec_meta_status status = read_name(
            data, size, endian,
            &position,
            &library_name,
            &library_length
        );

        if (status != UEEC_META_OK)
            return status;

        if (size - position < 2)
            return UEEC_META_TRUNCATED;

        size_t count = read_u16(
            data + position, endian
        );

        position += 2;

        if (count == 0)
            return UEEC_META_INVALID_COUNT;

        if (count > (size - position) / 7u)
            return UEEC_META_TRUNCATED;

        if (count > SIZE_MAX - total)
            return UEEC_META_OVERFLOW;

        if (libraries) {

            libraries[i] = (ueec_import_library16) {
                .name = library_name,
                .name_length = library_length,
                .records = records + total,
                .record_count = count
            };
        }

        for (size_t j = 0; j < count; ++j) {

            if (size - position < 7)
                return UEEC_META_TRUNCATED;

            uint8_t kind = data[position];

            uint16_t wire_section = read_u16(
                data + position + 1, endian
            );

            uint16_t offset = read_u16(
                data + position + 3, endian
            );

            position += 5;

            if (wire_section >= 32)
                return UEEC_META_INVALID_SECTION;

            ueec_import_record16 record = {
                .kind = kind,
                .section =
                    (uint16_t)(wire_section + 1u),
                .offset = offset
            };

            switch (kind) {

            case UEEC_IMPORT_BY_NAME:

                status = read_name(
                    data, size, endian,
                    &position,
                    &record.name,
                    &record.name_length
                );

                if (status != UEEC_META_OK)
                    return status;

                break;

            case UEEC_IMPORT_BY_ORDINAL:

                record.ordinal = read_u16(
                    data + position, endian
                );

                position += 2;

                break;

            default:
                return UEEC_META_INVALID_IMPORT_KIND;
            }

            if (slots) {

                slots[total + j] =
                    ((uint32_t)wire_section << 16) |
                    offset;
            }

            if (records)
                records[total + j] = record;
        }

        total += count;
    }

    if (position != size)
        return UEEC_META_TRAILING_DATA;

    *result = (ueec_import16_counts) {
        .library_count = library_count,
        .record_count = total
    };

    return UEEC_META_OK;
}

static int compare_slots(
    const void *left,
    const void *right
)
{
    uint32_t a = *(const uint32_t *)left;
    uint32_t b = *(const uint32_t *)right;

    return (a > b) - (a < b);
}

ueec_meta_status ueec_import16_measure(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_import16_counts *result
)
{
    if (!result)
        return UEEC_META_INVALID_ARGUMENT;

    ueec_import16_counts counts;

    ueec_meta_status status = walk_imports(
        data, size, endian,
        NULL, NULL, NULL,
        &counts
    );

    if (status != UEEC_META_OK)
        return status;

    /*
     * 32 sections with 65536 possible offsets.
     * More records necessarily contain duplicates.
     */

    if (counts.record_count > UINT32_C(2097152))
        return UEEC_META_DUPLICATE_SLOT;

    if (counts.record_count >
        SIZE_MAX / sizeof(uint32_t))
        return UEEC_META_OVERFLOW;

    uint32_t *slots = malloc(
        counts.record_count * sizeof(*slots)
    );

    if (!slots)
        return UEEC_META_OUT_OF_MEMORY;

    ueec_import16_counts verified;

    status = walk_imports(
        data, size, endian,
        NULL, NULL, slots,
        &verified
    );

    if (status == UEEC_META_OK) {

        qsort(
            slots,
            counts.record_count,
            sizeof(*slots),
            compare_slots
        );

        for (size_t i = 1;
             i < counts.record_count;
             ++i) {

            if (slots[i] == slots[i - 1]) {

                status = UEEC_META_DUPLICATE_SLOT;
                break;
            }
        }
    }

    free(slots);

    if (status != UEEC_META_OK)
        return status;

    *result = counts;

    return UEEC_META_OK;
}

ueec_meta_status ueec_import16_decode(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_import_library16 *libraries,
    size_t library_capacity,
    ueec_import_record16 *records,
    size_t record_capacity,
    ueec_import16_counts *written
)
{
    if (!libraries || !records || !written)
        return UEEC_META_INVALID_ARGUMENT;

    ueec_import16_counts required;

    ueec_meta_status status =
        ueec_import16_measure(
            data, size, endian,
            &required
        );

    if (status != UEEC_META_OK)
        return status;

    if (library_capacity < required.library_count ||
        record_capacity < required.record_count)
        return UEEC_META_INSUFFICIENT_CAPACITY;

    return walk_imports(
        data, size, endian,
        libraries, records, NULL,
        written
    );
}
