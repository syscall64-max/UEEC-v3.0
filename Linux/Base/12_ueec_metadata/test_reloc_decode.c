#include "ueec_reloc_decode.h"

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

static bool equal_record(
    const ueec_flat16_record *a,
    const ueec_flat16_record *b
)
{
    return a->target_section == b->target_section &&
           a->source_section == b->source_section &&
           a->offset == b->offset &&
           a->type == b->type;
}

static void check_valid(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    const ueec_flat16_record *expected,
    size_t expected_count
)
{
    ueec_flat16_record records[8];
    size_t count = 0;
    size_t written = 0;

    bool ok =
        ueec_flat16_measure(
            data, size, endian, &count
        ) == UEEC_META_OK &&
        count == expected_count &&
        ueec_flat16_decode(
            data, size, endian,
            records, 8, &written
        ) == UEEC_META_OK &&
        written == expected_count;

    for (size_t i = 0; ok && i < written; ++i)
        ok = equal_record(
            &records[i], &expected[i]
        );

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
    ueec_flat16_record records[4];
    unsigned char before[sizeof(records)];

    memset(records, 0x55, sizeof(records));
    memcpy(before, records, sizeof(records));

    size_t count = 123;
    size_t written = 456;

    bool ok =
        ueec_flat16_measure(
            data, size, endian, &count
        ) == expected &&
        ueec_flat16_decode(
            data, size, endian,
            records, 4, &written
        ) == expected &&
        count == 123 &&
        written == 456 &&
        memcmp(
            before, records, sizeof(records)
        ) == 0;

    report(name, ok);
}

int main(void)
{
    const ueec_flat16_record expected = {
        3, 2, 0, 1
    };

    const uint8_t le[] = {
        0, 0, 0, 0,
        0x22, 0x00,
        1, 0,
        0, 0x10
    };

    const uint8_t be[] = {
        0, 0, 0, 0,
        0x00, 0x22,
        0, 1,
        0x10, 0
    };

    check_valid(
        "Little-endian Count16",
        le, sizeof(le), UEEC_ENDIAN_LITTLE,
        &expected, 1
    );

    check_valid(
        "Big-endian Count16",
        be, sizeof(be), UEEC_ENDIAN_BIG,
        &expected, 1
    );

    const uint8_t count32[] = {
        0, 0, 0, 0,
        0x22, 0x04,
        1, 0, 0, 0,
        0, 0x10
    };

    check_valid(
        "Little-endian Count32",
        count32, sizeof(count32),
        UEEC_ENDIAN_LITTLE,
        &expected, 1
    );

    const uint8_t count64[] = {
        0, 0, 0, 0,
        0x22, 0x08,
        1, 0, 0, 0, 0, 0, 0, 0,
        0, 0x10
    };

    check_valid(
        "Little-endian Count64",
        count64, sizeof(count64),
        UEEC_ENDIAN_LITTLE,
        &expected, 1
    );

    const uint8_t count64_be[] = {
        0, 0, 0, 0,
        0x08, 0x22,
        0, 0, 0, 0, 0, 0, 0, 1,
        0x10, 0
    };

    check_valid(
        "Big-endian Count64",
        count64_be, sizeof(count64_be),
        UEEC_ENDIAN_BIG,
        &expected, 1
    );

    const uint8_t multiple[] = {
        0, 0, 0, 0,
        0x22, 0, 2, 0,
        0, 0x10, 8, 0x10,
        0x23, 0, 1, 0,
        0, 0x10
    };

    const ueec_flat16_record expected_multiple[] = {
        {3, 2, 0, 1},
        {3, 2, 8, 1},
        {4, 2, 0, 1}
    };

    check_valid(
        "Multiple couples and records",
        multiple, sizeof(multiple),
        UEEC_ENDIAN_LITTLE,
        expected_multiple, 3
    );

    const uint8_t maximum[] = {
        0, 0, 0, 0,
        0xff, 0x03,
        1, 0,
        0xff, 0xff
    };

    const ueec_flat16_record boundary = {
        32, 32, 4095, 15
    };

    check_valid(
        "Maximum record fields",
        maximum, sizeof(maximum),
        UEEC_ENDIAN_LITTLE,
        &boundary, 1
    );

    for (size_t i = 0; i < sizeof(le); ++i) {

        check_invalid(
            "Truncated relocation payload",
            le, i, UEEC_ENDIAN_LITTLE,
            i == 4
            ? UEEC_META_INVALID_COUNT
            : UEEC_META_TRUNCATED
        );
    }

    uint8_t invalid[sizeof(le)];

    memcpy(invalid, le, sizeof(le));
    invalid[0] = 1;

    check_invalid(
        "Unsupported format",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSUPPORTED_FORMAT
    );

    memcpy(invalid, le, sizeof(le));
    invalid[2] = 1;

    check_invalid(
        "Unsupported relocation design",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSUPPORTED_DESIGN
    );

    memcpy(invalid, le, sizeof(le));
    invalid[5] = 0x0c;

    check_invalid(
        "Unsupported count width",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_UNSUPPORTED_COUNT_WIDTH
    );

    memcpy(invalid, le, sizeof(le));
    invalid[6] = 0;

    check_invalid(
        "Zero record count",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_INVALID_COUNT
    );

    memcpy(invalid, le, sizeof(le));
    invalid[6] = 2;

    check_invalid(
        "Excessive record count",
        invalid, sizeof(invalid),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_TRUNCATED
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

    ueec_flat16_record record = {32, 32, 4095, 15};
    size_t written = 123;

    report(
        "Insufficient capacity preserves output",
        ueec_flat16_decode(
            le, sizeof(le),
            UEEC_ENDIAN_LITTLE,
            &record, 0, &written
        ) == UEEC_META_INSUFFICIENT_CAPACITY &&
        written == 123 &&
        equal_record(&record, &boundary)
    );

    report(
        "NULL measurement output",
        ueec_flat16_measure(
            le, sizeof(le),
            UEEC_ENDIAN_LITTLE,
            NULL
        ) == UEEC_META_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
