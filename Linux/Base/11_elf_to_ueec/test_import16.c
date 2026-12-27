#include "ueec_import16.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-40s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

int main(void)
{
    ueec_import_record16 records[] = {
        {
            .kind = UEEC_IMPORT_BY_NAME,
            .section = 2,
            .offset = 0,
            .name = (const uint8_t *)"add",
            .name_length = 3
        },
        {
            .kind = UEEC_IMPORT_BY_ORDINAL,
            .section = 2,
            .offset = 8,
            .ordinal = 7
        }
    };

    ueec_import_library16 library = {
        .name = (const uint8_t *)"math",
        .name_length = 4,
        .records = records,
        .record_count = 2
    };

    const uint8_t expected_le[] = {
        0, 0, 0, 0, 1, 0,

        4, 0, 'm', 'a', 't', 'h',
        2, 0,

        0, 1, 0, 0, 0,
        3, 0, 'a', 'd', 'd',

        1, 1, 0, 8, 0,
        7, 0
    };

    const uint8_t expected_be[] = {
        0, 0, 0, 0, 0, 1,

        0, 4, 'm', 'a', 't', 'h',
        0, 2,

        0, 0, 1, 0, 0,
        0, 3, 'a', 'd', 'd',

        1, 0, 1, 0, 8,
        0, 7
    };

    uint8_t data[64];
    size_t written = 0;

    report("IMPORT size",
        ueec_import16_size(
            &library, 1, &written
        ) &&
        written == 31
    );

    report("Little-endian IMPORT",
        ueec_import16_encode(
            &library, 1,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_le) &&
        memcmp(data, expected_le, written) == 0
    );

    report("Big-endian IMPORT",
        ueec_import16_encode(
            &library, 1,
            UEEC_ENDIAN_BIG,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_be) &&
        memcmp(data, expected_be, written) == 0
    );

    records[1].kind = UEEC_IMPORT_BY_NAME;
    records[1].name = (const uint8_t *)"multiply";
    records[1].name_length = 8;

    report("Two named imports",
        ueec_import16_size(
            &library, 1, &written
        ) &&
        written == 39
    );

    records[1].kind = UEEC_IMPORT_BY_ORDINAL;

    records[1].offset = 0;

    report("Duplicate destination slot rejected",
        !ueec_import16_encode(
            &library, 1,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        )
    );

    records[1].offset = 8;

    records[0].section = 0;

    report("HEADER import destination rejected",
        !ueec_import16_size(
            &library, 1, &written
        )
    );

    records[0].section = 2;

    records[0].kind = 2;

    report("Invalid import kind rejected",
        !ueec_import16_size(
            &library, 1, &written
        )
    );

    records[0].kind = UEEC_IMPORT_BY_NAME;

    records[0].name_length = 0;

    report("Empty symbol name rejected",
        !ueec_import16_size(
            &library, 1, &written
        )
    );

    records[0].name_length = 3;

    library.name_length = 0;

    report("Empty library name rejected",
        !ueec_import16_size(
            &library, 1, &written
        )
    );

    library.name_length = 4;

    library.record_count = 0;

    report("Empty import library rejected",
        !ueec_import16_size(
            &library, 1, &written
        )
    );

    library.record_count = 2;

    report("Empty library collection rejected",
        !ueec_import16_size(
            &library, 0, &written
        )
    );

    report("Invalid byte order rejected",
        !ueec_import16_encode(
            &library, 1, 2,
            data, sizeof(data), &written
        )
    );

    memset(data, 0x55, sizeof(data));
    written = 123;

    bool rejected = !ueec_import16_encode(
        &library, 1,
        UEEC_ENDIAN_LITTLE,
        data, 30, &written
    );

    bool preserved = written == 123;

    for (size_t i = 0; i < sizeof(data); ++i)
        preserved = preserved && data[i] == 0x55;

    report("Insufficient capacity preserves output",
        rejected && preserved
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
