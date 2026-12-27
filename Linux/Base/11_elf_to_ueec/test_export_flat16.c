#include "ueec_export_flat16.h"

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
    const ueec_export_record16 records[] = {
        {
            .section = 3,
            .offset = 16,
            .name = (const uint8_t *)"z",
            .name_length = 1
        },
        {
            .section = 1,
            .offset = 0x1234,
            .name = (const uint8_t *)"alpha",
            .name_length = 5
        }
    };

    const uint8_t expected_le[] = {
        0x00, 0x00, 0x01, 0x00,
        0x00, 0x00, 0x02, 0x00,

        0xa0, 0x00, 0x34, 0x12, 0x00, 0x00,
        0x22, 0x00, 0x10, 0x00, 0x05, 0x00,

        'a', 'l', 'p', 'h', 'a', 'z'
    };

    const uint8_t expected_be[] = {
        0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x02,

        0x00, 0xa0, 0x12, 0x34, 0x00, 0x00,
        0x00, 0x22, 0x00, 0x10, 0x00, 0x05,

        'a', 'l', 'p', 'h', 'a', 'z'
    };

    uint8_t data[64];
    size_t written = 0;

    report("Export size",
        ueec_export_flat16_size(
            records, 2, &written
        ) &&
        written == 26
    );

    report("Little-endian EXPORT",
        ueec_export_flat16_encode(
            records, 2,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_le) &&
        memcmp(data, expected_le, written) == 0
    );

    report("Big-endian EXPORT",
        ueec_export_flat16_encode(
            records, 2,
            UEEC_ENDIAN_BIG,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_be) &&
        memcmp(data, expected_be, written) == 0
    );

    report("Original record order preserved",
        records[0].section == 3 &&
        records[1].section == 1
    );

    ueec_export_record16 duplicate[] = {
        records[0], records[0]
    };

    report("Duplicate export name rejected",
        !ueec_export_flat16_encode(
            duplicate, 2,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        )
    );

    ueec_export_record16 invalid = records[0];

    invalid.section = 33;

    report("Invalid section rejected",
        !ueec_export_flat16_size(
            &invalid, 1, &written
        )
    );

    invalid = records[0];
    invalid.name_length = 0;

    report("Empty name rejected",
        !ueec_export_flat16_size(
            &invalid, 1, &written
        )
    );

    invalid = records[0];
    invalid.name =
        (const uint8_t *)"a\0b";
    invalid.name_length = 3;

    report("Embedded NUL rejected",
        !ueec_export_flat16_size(
            &invalid, 1, &written
        )
    );

    uint8_t name[2048];

    memset(name, 'a', sizeof(name));

    invalid = records[0];
    invalid.name = name;
    invalid.name_length = 2047;

    report("Maximum name length",
        ueec_export_flat16_size(
            &invalid, 1, &written
        ) &&
        written == 2061
    );

    invalid.name_length = 2048;

    report("Excessive name length rejected",
        !ueec_export_flat16_size(
            &invalid, 1, &written
        )
    );

    report("Invalid byte order rejected",
        !ueec_export_flat16_encode(
            records, 2, 2,
            data, sizeof(data), &written
        )
    );

    memset(data, 0x55, sizeof(data));

    written = 123;

    bool rejected = !ueec_export_flat16_encode(
        records, 2,
        UEEC_ENDIAN_LITTLE,
        data, 25, &written
    );

    bool preserved = written == 123;

    for (size_t i = 0; i < sizeof(data); ++i)
        preserved = preserved && data[i] == 0x55;

    report("Insufficient capacity preserves output",
        rejected && preserved
    );

    report("Empty export collection rejected",
        !ueec_export_flat16_size(
            records, 0, &written
        )
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
