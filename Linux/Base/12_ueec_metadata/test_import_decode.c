#include "ueec_import_decode.h"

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

static void check_named(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint8_t endian
)
{
    ueec_import_library16 libraries[1];
    ueec_import_record16 records[2];

    ueec_import16_counts count = {0};
    ueec_import16_counts written = {0};

    bool ok =
        ueec_import16_measure(
            data, size, endian, &count
        ) == UEEC_META_OK &&
        count.library_count == 1 &&
        count.record_count == 2 &&
        ueec_import16_decode(
            data, size, endian,
            libraries, 1,
            records, 2,
            &written
        ) == UEEC_META_OK &&
        written.library_count == 1 &&
        written.record_count == 2 &&
        libraries[0].name_length == 4 &&
        memcmp(libraries[0].name, "math", 4) == 0 &&
        libraries[0].records == records &&
        libraries[0].record_count == 2 &&
        records[0].kind == UEEC_IMPORT_BY_NAME &&
        records[0].section == 2 &&
        records[0].offset == 0 &&
        records[0].name_length == 3 &&
        memcmp(records[0].name, "add", 3) == 0 &&
        records[1].kind == UEEC_IMPORT_BY_NAME &&
        records[1].section == 2 &&
        records[1].offset == 8 &&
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
    ueec_import_library16 libraries[2];
    ueec_import_record16 records[4];

    unsigned char before_libs[sizeof(libraries)];
    unsigned char before_records[sizeof(records)];

    memset(libraries, 0x55, sizeof(libraries));
    memset(records, 0x55, sizeof(records));

    memcpy(before_libs, libraries, sizeof(libraries));
    memcpy(before_records, records, sizeof(records));

    ueec_import16_counts count = {123, 456};
    ueec_import16_counts written = {789, 987};

    bool ok =
        ueec_import16_measure(
            data, size, endian, &count
        ) == expected &&
        ueec_import16_decode(
            data, size, endian,
            libraries, 2,
            records, 4,
            &written
        ) == expected &&
        count.library_count == 123 &&
        count.record_count == 456 &&
        written.library_count == 789 &&
        written.record_count == 987 &&
        memcmp(
            libraries, before_libs,
            sizeof(libraries)
        ) == 0 &&
        memcmp(
            records, before_records,
            sizeof(records)
        ) == 0;

    report(name, ok);
}

int main(void)
{
    const uint8_t le[] = {
        0, 0, 0, 0, 1, 0,
        4, 0, 'm', 'a', 't', 'h',
        2, 0,
        0, 1, 0, 0, 0, 3, 0,
        'a', 'd', 'd',
        0, 1, 0, 8, 0, 8, 0,
        'm', 'u', 'l', 't',
        'i', 'p', 'l', 'y'
    };

    const uint8_t be[] = {
        0, 0, 0, 0, 0, 1,
        0, 4, 'm', 'a', 't', 'h',
        0, 2,
        0, 0, 1, 0, 0, 0, 3,
        'a', 'd', 'd',
        0, 0, 1, 0, 8, 0, 8,
        'm', 'u', 'l', 't',
        'i', 'p', 'l', 'y'
    };

    check_named(
        "Little-endian named imports",
        le, sizeof(le),
        UEEC_ENDIAN_LITTLE
    );

    check_named(
        "Big-endian named imports",
        be, sizeof(be),
        UEEC_ENDIAN_BIG
    );

    uint8_t dual[] = {
        0, 0, 0, 0, 2, 0,
        4, 0, 'm', 'a', 't', 'h',
        1, 0,
        0, 1, 0, 0, 0, 3, 0,
        'a', 'd', 'd',
        2, 0, 'i', 'o',
        1, 0,
        1, 1, 0, 8, 0, 0x34, 0x12
    };

    ueec_import_library16 libraries[2];
    ueec_import_record16 records[2];

    ueec_import16_counts written = {0};

    report(
        "Multiple libraries and ordinal import",
        ueec_import16_decode(
            dual, sizeof(dual),
            UEEC_ENDIAN_LITTLE,
            libraries, 2,
            records, 2,
            &written
        ) == UEEC_META_OK &&
        written.library_count == 2 &&
        written.record_count == 2 &&
        libraries[0].records == records &&
        libraries[1].records == records + 1 &&
        libraries[1].name_length == 2 &&
        memcmp(libraries[1].name, "io", 2) == 0 &&
        records[1].kind == UEEC_IMPORT_BY_ORDINAL &&
        records[1].section == 2 &&
        records[1].offset == 8 &&
        records[1].ordinal == 0x1234 &&
        records[1].name == NULL &&
        records[1].name_length == 0
    );

    dual[33] = 0;

    check_invalid(
        "Duplicate slot across libraries",
        dual, sizeof(dual),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_DUPLICATE_SLOT
    );

    for (size_t i = 0; i < sizeof(le); ++i) {

        check_invalid(
            "Truncated IMPORT payload",
            le, i,
            UEEC_ENDIAN_LITTLE,
            UEEC_META_TRUNCATED
        );
    }

    uint8_t invalid[sizeof(le)];

    struct mutation {
        const char *name;
        size_t position;
        uint8_t value;
        ueec_meta_status status;
    };

    const struct mutation mutations[] = {
        {
            "Unsupported format", 0, 1,
            UEEC_META_UNSUPPORTED_FORMAT
        },
        {
            "Unsupported design", 2, 1,
            UEEC_META_UNSUPPORTED_DESIGN
        },
        {
            "Zero libraries", 4, 0,
            UEEC_META_INVALID_COUNT
        },
        {
            "Empty library name", 6, 0,
            UEEC_META_INVALID_NAME_LENGTH
        },
        {
            "Embedded NUL in library name", 8, 0,
            UEEC_META_INVALID_NAME_DATA
        },
        {
            "Empty library imports", 12, 0,
            UEEC_META_INVALID_COUNT
        },
        {
            "Invalid import kind", 14, 2,
            UEEC_META_INVALID_IMPORT_KIND
        },
        {
            "Invalid section index", 15, 32,
            UEEC_META_INVALID_SECTION
        },
        {
            "Empty symbol name", 19, 0,
            UEEC_META_INVALID_NAME_LENGTH
        },
        {
            "Embedded NUL in symbol name", 21, 0,
            UEEC_META_INVALID_NAME_DATA
        },
        {
            "Excessive symbol length", 19, 255,
            UEEC_META_TRUNCATED
        },
        {
            "Duplicate destination", 27, 0,
            UEEC_META_DUPLICATE_SLOT
        }
    };

    for (size_t i = 0;
         i < sizeof(mutations) / sizeof(mutations[0]);
         ++i) {

        memcpy(invalid, le, sizeof(le));

        invalid[mutations[i].position] =
            mutations[i].value;

        check_invalid(
            mutations[i].name,
            invalid, sizeof(invalid),
            UEEC_ENDIAN_LITTLE,
            mutations[i].status
        );
    }

    uint8_t trailing[sizeof(le) + 1];

    memcpy(trailing, le, sizeof(le));
    trailing[sizeof(le)] = 0;

    check_invalid(
        "Unexpected trailing data",
        trailing, sizeof(trailing),
        UEEC_ENDIAN_LITTLE,
        UEEC_META_TRAILING_DATA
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

    written = (ueec_import16_counts){123, 456};

    report(
        "Insufficient library capacity",
        ueec_import16_decode(
            le, sizeof(le),
            UEEC_ENDIAN_LITTLE,
            libraries, 0,
            records, 2,
            &written
        ) == UEEC_META_INSUFFICIENT_CAPACITY &&
        written.library_count == 123 &&
        written.record_count == 456
    );

    report(
        "Insufficient record capacity",
        ueec_import16_decode(
            le, sizeof(le),
            UEEC_ENDIAN_LITTLE,
            libraries, 2,
            records, 1,
            &written
        ) == UEEC_META_INSUFFICIENT_CAPACITY &&
        written.library_count == 123 &&
        written.record_count == 456
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
