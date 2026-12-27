#include "ueec_reloc_flat16.h"

#define FLAT16_MAX_OFFSET UINT16_C(0x0fff)
#define FLAT16_MAX_SECTION 32u
#define FLAT16_MAX_TYPE 15u

static bool same_pair(
    const ueec_flat16_record *a,
    const ueec_flat16_record *b
)
{
    return a->target_section == b->target_section &&
           a->source_section == b->source_section;
}

static bool valid_record(
    const ueec_flat16_record *record
)
{
    return record->target_section >= 1 &&
           record->target_section <= FLAT16_MAX_SECTION &&
           record->source_section >= 1 &&
           record->source_section <= FLAT16_MAX_SECTION &&
           record->offset <= FLAT16_MAX_OFFSET &&
           record->type <= FLAT16_MAX_TYPE;
}

static void write_u16(
    uint8_t *output,
    uint16_t value,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE) {
        output[0] = (uint8_t)value;
        output[1] = (uint8_t)(value >> 8);
    } else {
        output[0] = (uint8_t)(value >> 8);
        output[1] = (uint8_t)value;
    }
}

bool ueec_flat16_size(
    const ueec_flat16_record *records,
    size_t count,
    size_t *result
)
{
    if (!records || !result ||
        count == 0 ||
        count > UINT16_MAX ||
        count > (SIZE_MAX - 4u) / 6u)
        return false;

    size_t couples = 0;

    for (size_t i = 0; i < count; ++i) {

        if (!valid_record(&records[i]))
            return false;

        if (i == 0 ||
            !same_pair(&records[i - 1], &records[i]))
            ++couples;
    }

    *result = 4u + 4u * couples + 2u * count;

    return true;
}

bool ueec_flat16_encode(
    const ueec_flat16_record *records,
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

    if (!ueec_flat16_size(
            records, count, &required
        ) ||
        capacity < required)
        return false;

    /*
     * Historical relocation header:
     *
     * format = 0
     * design = FLAT
     */

    write_u16(output, 0, endian);

    write_u16(
        output + 2,
        UEEC_RELOC_DESIGN_FLAT,
        endian
    );

    size_t position = 4;
    size_t first = 0;

    while (first < count) {

        size_t end = first + 1;

        while (end < count &&
               same_pair(
                   &records[first],
                   &records[end]
               ))
            ++end;

        uint16_t pair = (uint16_t)(
            (records[first].target_section - 1u) |
            ((records[first].source_section - 1u) << 5)
        );

        uint16_t entries =
            (uint16_t)(end - first);

        /*
         * Historical Couple16:
         * pair_format : 16 bits
         * count       : 16 bits
         */

        write_u16(output + position, pair, endian);
        write_u16(output + position + 2, entries, endian);

        position += 4;

        for (size_t i = first; i < end; ++i) {

            uint16_t entry = (uint16_t)(
                records[i].offset |
                ((uint16_t)records[i].type << 12)
            );

            write_u16(
                output + position,
                entry,
                endian
            );

            position += 2;
        }

        first = end;
    }

    *written = position;

    return true;
}
