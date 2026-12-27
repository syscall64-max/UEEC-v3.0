#include "ueec_export_flat16.h"

#include <stdlib.h>
#include <string.h>

#define EXPORT_HEADER_SIZE 8u
#define EXPORT_RECORD_SIZE 6u
#define EXPORT_MAX_SECTION 32u
#define EXPORT_MAX_NAME 2047u

static void write_u16(
    uint8_t *data,
    uint16_t value,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE) {
        data[0] = (uint8_t)value;
        data[1] = (uint8_t)(value >> 8);
    } else {
        data[0] = (uint8_t)(value >> 8);
        data[1] = (uint8_t)value;
    }
}

static int compare_names(
    const void *left,
    const void *right
)
{
    const ueec_export_record16 *a = left;
    const ueec_export_record16 *b = right;

    size_t minimum =
        a->name_length < b->name_length
        ? a->name_length
        : b->name_length;

    int result = memcmp(a->name, b->name, minimum);

    if (result != 0)
        return result;

    return (a->name_length > b->name_length) -
           (a->name_length < b->name_length);
}

static bool valid_record(
    const ueec_export_record16 *record
)
{
    return record->section >= 1 &&
           record->section <= EXPORT_MAX_SECTION &&
           record->name != NULL &&
           record->name_length != 0 &&
           record->name_length <= EXPORT_MAX_NAME &&
           memchr(
               record->name, 0,
               record->name_length
           ) == NULL;
}

bool ueec_export_flat16_size(
    const ueec_export_record16 *records,
    size_t count,
    size_t *result
)
{
    if (!records || !result || count == 0 ||
        count > (UINT16_MAX - EXPORT_HEADER_SIZE) /
                EXPORT_RECORD_SIZE)
        return false;

    size_t size =
        EXPORT_HEADER_SIZE +
        count * EXPORT_RECORD_SIZE;

    for (size_t i = 0; i < count; ++i) {

        if (!valid_record(&records[i]) ||
            records[i].name_length > UINT16_MAX - size)
            return false;

        size += records[i].name_length;
    }

    *result = size;

    return true;
}

bool ueec_export_flat16_encode(
    const ueec_export_record16 *records,
    size_t count,
    uint8_t endian,
    uint8_t *output,
    size_t capacity,
    size_t *written
)
{
    if (!output || !written ||
        (endian != UEEC_ENDIAN_LITTLE &&
         endian != UEEC_ENDIAN_BIG))
        return false;

    size_t required;

    if (!ueec_export_flat16_size(
            records, count, &required
        ) ||
        capacity < required ||
        count > SIZE_MAX / sizeof(*records))
        return false;

    ueec_export_record16 *sorted =
        malloc(count * sizeof(*sorted));

    if (!sorted)
        return false;

    memcpy(
        sorted, records,
        count * sizeof(*sorted)
    );

    qsort(
        sorted, count,
        sizeof(*sorted),
        compare_names
    );

    for (size_t i = 1; i < count; ++i) {

        if (compare_names(
                &sorted[i - 1], &sorted[i]
            ) == 0) {

            free(sorted);
            return false;
        }
    }

    /*
     * Historical EXPORT header.
     */

    write_u16(
        output,
        UEEC_EXPORT_FORMAT_16,
        endian
    );

    write_u16(
        output + 2,
        UEEC_EXPORT_DESIGN_SIMPLE_FLAT,
        endian
    );

    write_u16(
        output + 4,
        UEEC_EXPORT_FORMAT_16,
        endian
    );

    write_u16(
        output + 6,
        (uint16_t)count,
        endian
    );

    size_t name_base =
        EXPORT_HEADER_SIZE +
        count * EXPORT_RECORD_SIZE;

    size_t name_offset = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_export_record16 *record =
            &sorted[i];

        size_t position =
            EXPORT_HEADER_SIZE +
            i * EXPORT_RECORD_SIZE;

        /*
         * Historical resident section numbering:
         * encoded zero represents local section one.
         */

        uint16_t word = (uint16_t)(
            (record->section - 1u) |
            (record->name_length << 5)
        );

        write_u16(
            output + position,
            word, endian
        );

        write_u16(
            output + position + 2,
            record->offset, endian
        );

        write_u16(
            output + position + 4,
            (uint16_t)name_offset,
            endian
        );

        memcpy(
            output + name_base + name_offset,
            record->name,
            record->name_length
        );

        name_offset += record->name_length;
    }

    free(sorted);

    *written = required;

    return true;
}
