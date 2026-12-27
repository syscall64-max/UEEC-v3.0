#include "ueec_reloc_flat16.h"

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
    const ueec_flat16_record record = {
        .target_section = 3,
        .source_section = 2,
        .offset = 0,
        .type = 1
    };

    const uint8_t expected_le[] = {
        0x00, 0x00,
        0x00, 0x00,
        0x22, 0x00,
        0x01, 0x00,
        0x00, 0x10
    };

    const uint8_t expected_be[] = {
        0x00, 0x00,
        0x00, 0x00,
        0x00, 0x22,
        0x00, 0x01,
        0x10, 0x00
    };

    uint8_t data[64];
    size_t written = 0;

    report("Little-endian ABS64 record",
        ueec_flat16_encode(
            &record, 1,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_le) &&
        memcmp(data, expected_le, written) == 0
    );

    report("Big-endian ABS64 record",
        ueec_flat16_encode(
            &record, 1,
            UEEC_ENDIAN_BIG,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_be) &&
        memcmp(data, expected_be, written) == 0
    );

    ueec_flat16_record records[] = {
        record,
        {3, 2, 8, 1},
        {3, 2, 16, 1},
        {4, 2, 0, 1}
    };

    report("Multiple records and couples",
        ueec_flat16_size(records, 4, &written) &&
        written == 20
    );

    const uint8_t expected_multiple[] = {
        0, 0, 0, 0,
        0x22, 0, 3, 0,
        0, 0x10, 8, 0x10, 16, 0x10,
        0x23, 0, 1, 0,
        0, 0x10
    };

    report("Multiple couple serialization",
        ueec_flat16_encode(
            records, 4,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        ) &&
        written == sizeof(expected_multiple) &&
        memcmp(data, expected_multiple, written) == 0
    );

    ueec_flat16_record boundary = {
        32, 32, 4095, 15
    };

    report("Maximum encodable record",
        ueec_flat16_encode(
            &boundary, 1,
            UEEC_ENDIAN_LITTLE,
            data, sizeof(data), &written
        ) &&
        written == 10 &&
        data[4] == 0xff &&
        data[5] == 0x03 &&
        data[8] == 0xff &&
        data[9] == 0xff
    );

    boundary = record;
    boundary.offset = 4096;

    report("Unrepresentable offset rejected",
        !ueec_flat16_size(&boundary, 1, &written)
    );

    boundary = record;
    boundary.target_section = 33;

    report("Invalid target section rejected",
        !ueec_flat16_size(&boundary, 1, &written)
    );

    boundary = record;
    boundary.source_section = 0;

    report("HEADER source rejected",
        !ueec_flat16_size(&boundary, 1, &written)
    );

    boundary = record;
    boundary.type = 16;

    report("Invalid type rejected",
        !ueec_flat16_size(&boundary, 1, &written)
    );

    report("Empty record collection rejected",
        !ueec_flat16_size(&record, 0, &written)
    );

    report("Invalid byte order rejected",
        !ueec_flat16_encode(
            &record, 1, 2,
            data, sizeof(data), &written
        )
    );

    memset(data, 0x55, sizeof(data));
    written = 123;

    bool rejected = !ueec_flat16_encode(
        &record, 1,
        UEEC_ENDIAN_LITTLE,
        data, 9, &written
    );

    bool preserved = written == 123;

    for (size_t i = 0; i < sizeof(data); ++i)
        preserved = preserved && data[i] == 0x55;

    report("Insufficient capacity preserves output",
           rejected && preserved);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
