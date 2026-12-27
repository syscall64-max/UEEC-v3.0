#include "ueec_export_decode.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-48s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void check_valid(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint8_t endian
)
{
    ueec_export_record16 records[2];
    size_t count = 0;
    size_t written = 0;

    bool ok =
        ueec_export_flat16_measure(
            data, size, endian, &count
        ) == UEEC_META_OK &&
        count == 2 &&
        ueec_export_flat16_decode(
            data, size, endian,
            records, 2, &written
        ) == UEEC_META_OK &&
        written == 2 &&
        records[0].section == 1 &&
        records[0].offset == 0 &&
        records[0].name_length == 3 &&
        memcmp(records[0].name, "add", 3) == 0 &&
        records[1].section == 1 &&
        records[1].offset == 16 &&
        records[1].name_length == 8 &&
        memcmp(records[1].name, "multiply", 8) == 0;

    report(name, ok);
}

static void check_invalid(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_meta_status expected
)
{
    ueec_export_record16 records[2];
    unsigned char before[sizeof(records)];

    memset(records, 0x55, sizeof(records));
    memcpy(before, records, sizeof(records));

    size_t count = 123;
    size_t written = 456;

    bool ok =
        ueec_export_flat16_measure(
            data, size, endian, &count
        ) == expected &&
        ueec_export_flat16_decode(
            data, size, endian,
            records, 2, &written
        ) == expected &&
        count == 123 &&
        written == 456 &&
        memcmp(
            records, before, sizeof(records)
        ) == 0;

    report(name, ok);
}

int main(void)
{
    const uint8_t le[] = {
        0, 0, 1, 0, 0, 0, 2, 0,
        0x60, 0, 0, 0, 0, 0,
        0, 1, 16, 0, 3, 0,
        'a', 'd', 'd',
        'm', 'u', 'l', 't',
        'i', 'p', 'l', 'y'
    };

    const uint8_t be[] = {
        0, 0, 0, 1, 0, 0, 0, 2,
        0, 0x60, 0, 0, 0, 0,
        1, 0, 0, 16, 0, 3,
        'a', 'd', 'd',
        'm', 'u', 'l', 't',
        'i', 'p', 'l', 'y'
    };

    check_valid(
        "Little-endian exports",
        le, sizeof(le),
        UEEC_ENDIAN_LITTLE
    );

    check_valid(
        "Big-endian exports",
        be, sizeof(be),
        UEEC_ENDIAN_BIG
    );

    uint8_t reordered[sizeof(le)];

    memcpy(reordered, le, sizeof(le));

    reordered[12] = 8;
    reordered[18] = 0;

    memcpy(reordered + 20, "multiplyadd", 11);

    check_valid(
        "Independent name-data ordering",
        reordered, sizeof(reordered),
        UEEC_ENDIAN_LITTLE
    );

    for (size_t i = 0; i < sizeof(le); ++i) {

        check_invalid(
            "Truncated EXPORT payload",
            le, i,
            UEEC_ENDIAN_LITTLE,
            i < 20
            ? UEEC_META_TRUNCATED
            : UEEC_META_INVALID_NAME_OFFSET
        );
    }

    uint8_t invalid[sizeof(le)];

    memcpy(invalid, le, sizeof(le));
    invalid[0] = 1;

    check_invalid(
        "Unsupported export format",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSUPPORTED_FORMAT
    );

    memcpy(invalid, le, sizeof(le));
    invalid[2] = 0;

    check_invalid(
        "Unsupported export design",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSUPPORTED_DESIGN
    );

    memcpy(invalid, le, sizeof(le));
    invalid[4] = 1;

    check_invalid(
        "Repeated format mismatch",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_FORMAT_MISMATCH
    );

    memcpy(invalid, le, sizeof(le));
    invalid[6] = 0;

    check_invalid(
        "Zero export count",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_COUNT
    );

    memcpy(invalid, le, sizeof(le));
    invalid[8] = 0;

    check_invalid(
        "Zero name length",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_NAME_LENGTH
    );

    memcpy(invalid, le, sizeof(le));
    invalid[12] = 255;

    check_invalid(
        "Invalid name offset",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_NAME_OFFSET
    );

    memcpy(invalid, le, sizeof(le));
    invalid[21] = 0;

    check_invalid(
        "Embedded NUL in export name",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_NAME_DATA
    );

    memcpy(invalid, le, sizeof(le));

    invalid[14] = 0x60;
    invalid[15] = 0;
    invalid[18] = 0;

    check_invalid(
        "Duplicate export name",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_DUPLICATE_NAME
    );

    memcpy(invalid, le, sizeof(le));

    memcpy(invalid + 8, le + 14, 6);
    memcpy(invalid + 14, le + 8, 6);

    check_invalid(
        "Unsorted exports",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSORTED_NAMES
    );

    check_invalid(
        "Invalid byte order",
        le, sizeof(le), 2,
        UEEC_META_INVALID_ENDIAN
    );

    check_invalid(
        "NULL input",
        NULL, sizeof(le),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_ARGUMENT
    );

    ueec_export_record16 records[2];

    memset(records, 0x55, sizeof(records));

    unsigned char before[sizeof(records)];

    memcpy(before, records, sizeof(records));

    size_t written = 123;

    report(
        "Insufficient capacity preserves output",
        ueec_export_flat16_decode(
            le, sizeof(le),
            UEEC_ENDIAN_LITTLE,
            records, 1, &written
        ) == UEEC_META_INSUFFICIENT_CAPACITY &&
        written == 123 &&
        memcmp(
            records, before, sizeof(records)
        ) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
