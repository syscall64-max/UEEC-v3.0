#include "ueec_import16.h"

#include <stdlib.h>
#include <string.h>

#define IMPORT_MAX_SECTION 32u

static bool valid_name(
    const uint8_t *name,
    size_t length
)
{
    return name &&
           length > 0 &&
           length <= UINT16_MAX &&
           memchr(name, 0, length) == NULL;
}

static bool increase_size(
    size_t *size,
    size_t amount
)
{
    if (amount > UINT16_MAX - *size)
        return false;

    *size += amount;

    return true;
}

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

static void write_name(
    uint8_t *output,
    size_t *position,
    const uint8_t *name,
    size_t length,
    uint8_t endian
)
{
    write_u16(
        output + *position,
        (uint16_t)length,
        endian
    );

    *position += 2;

    memcpy(
        output + *position,
        name,
        length
    );

    *position += length;
}

bool ueec_import16_size(
    const ueec_import_library16 *libraries,
    size_t count,
    size_t *result
)
{
    if (!libraries || !result ||
        count == 0 || count > UINT16_MAX)
        return false;

    /* format, design, library count */
    size_t size = 6;

    for (size_t i = 0; i < count; ++i) {

        const ueec_import_library16 *lib =
            &libraries[i];

        if (!valid_name(
                lib->name, lib->name_length
            ) ||
            !lib->records ||
            lib->record_count == 0 ||
            lib->record_count > UINT16_MAX)
            return false;

        if (!increase_size(&size, 4) ||
            !increase_size(
                &size, lib->name_length
            ))
            return false;

        for (size_t j = 0;
             j < lib->record_count;
             ++j) {

            const ueec_import_record16 *record =
                &lib->records[j];

            if (record->section == 0 ||
                record->section > IMPORT_MAX_SECTION ||
                record->kind > UEEC_IMPORT_BY_ORDINAL)
                return false;

            /*
             * kind:        1 byte
             * section:     2 bytes
             * offset:      2 bytes
             * length/ord:  2 bytes
             */

            if (!increase_size(&size, 7))
                return false;

            if (record->kind == UEEC_IMPORT_BY_NAME) {

                if (!valid_name(
                        record->name,
                        record->name_length
                    ) ||
                    !increase_size(
                        &size, record->name_length
                    ))
                    return false;
            }
        }
    }

    *result = size;

    return true;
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

bool ueec_import16_encode(
    const ueec_import_library16 *libraries,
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

    if (!ueec_import16_size(
            libraries, count, &required
        ) ||
        capacity < required)
        return false;

    size_t slots_count = 0;

    for (size_t i = 0; i < count; ++i)
        slots_count += libraries[i].record_count;

    if (slots_count > SIZE_MAX / sizeof(uint32_t))
        return false;

    uint32_t *slots =
        malloc(slots_count * sizeof(*slots));

    if (!slots)
        return false;

    size_t k = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_import_library16 *lib =
            &libraries[i];

        for (size_t j = 0;
             j < lib->record_count;
             ++j) {

            const ueec_import_record16 *record =
                &lib->records[j];

            slots[k++] =
                ((uint32_t)record->section << 16) |
                record->offset;
        }
    }

    qsort(
        slots, slots_count,
        sizeof(*slots), compare_slots
    );

    for (size_t i = 1; i < slots_count; ++i) {

        if (slots[i] == slots[i - 1]) {
            free(slots);
            return false;
        }
    }

    free(slots);

    write_u16(output, 0, endian);

    write_u16(
        output + 2,
        UEEC_IMPORT_DESIGN_0,
        endian
    );

    write_u16(
        output + 4,
        (uint16_t)count,
        endian
    );

    size_t position = 6;

    for (size_t i = 0; i < count; ++i) {

        const ueec_import_library16 *lib =
            &libraries[i];

        write_name(
            output, &position,
            lib->name, lib->name_length,
            endian
        );

        write_u16(
            output + position,
            (uint16_t)lib->record_count,
            endian
        );

        position += 2;

        for (size_t j = 0;
             j < lib->record_count;
             ++j) {

            const ueec_import_record16 *record =
                &lib->records[j];

            output[position++] = record->kind;

            /*
             * Historical index excludes HEADER.
             */

            write_u16(
                output + position,
                (uint16_t)(record->section - 1u),
                endian
            );

            position += 2;

            write_u16(
                output + position,
                record->offset,
                endian
            );

            position += 2;

            if (record->kind == UEEC_IMPORT_BY_NAME) {

                write_name(
                    output, &position,
                    record->name,
                    record->name_length,
                    endian
                );

            } else {

                write_u16(
                    output + position,
                    record->ordinal,
                    endian
                );

                position += 2;
            }
        }
    }

    *written = position;

    return true;
}
