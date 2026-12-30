#include "ueec_abs64.h"

#include <stdbool.h>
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

static bool check_read(
    const uint8_t *data,
    size_t size,
    size_t offset,
    ueec_abs64_status expected,
    uint64_t value
)
{
    uint64_t result = UINT64_C(0x1122334455667788);

    ueec_abs64_status status =
        ueec_abs64_read(
            data, size, offset, &result
        );

    return status == expected &&
           result == (
               expected == UEEC_ABS64_OK
               ? value
               : UINT64_C(0x1122334455667788)
           );
}

static bool check_calculate(
    uint64_t address,
    uint64_t size,
    uint64_t offset,
    ueec_abs64_status expected,
    uint64_t value
)
{
    uint64_t result = UINT64_C(0x1122334455667788);

    ueec_abs64_status status =
        ueec_abs64_calculate(
            address, size, offset, &result
        );

    return status == expected &&
           result == (
               expected == UEEC_ABS64_OK
               ? value
               : UINT64_C(0x1122334455667788)
           );
}

static bool rejected_write(
    size_t size,
    size_t offset
)
{
    uint8_t data[10];
    uint8_t original[10];

    memset(data, 0xa5, sizeof(data));

    memcpy(original, data, sizeof(data));

    return ueec_abs64_write(
               data, size, offset, UINT64_MAX
           ) == UEEC_ABS64_INVALID_TARGET_OFFSET &&
           memcmp(
               data, original, sizeof(data)
           ) == 0;
}

int main(void)
{
    const uint8_t expected[] = {
        0xef, 0xcd, 0xab, 0x89,
        0x67, 0x45, 0x23, 0x01
    };

    const uint64_t value =
        UINT64_C(0x0123456789abcdef);

    uint8_t unaligned[10] = {0};

    memcpy(unaligned + 1, expected, 8);

    uint8_t maximum[8];

    memset(maximum, 0xff, sizeof(maximum));

    report("Read little-endian value",
        check_read(
            expected, 8, 0,
            UEEC_ABS64_OK, value
        )
    );

    report("Read unaligned value",
        check_read(
            unaligned, 10, 1,
            UEEC_ABS64_OK, value
        )
    );

    report("Read maximum uint64 value",
        check_read(
            maximum, 8, 0,
            UEEC_ABS64_OK, UINT64_MAX
        )
    );

    report("Read at last valid position",
        check_read(
            unaligned, 9, 1,
            UEEC_ABS64_OK, value
        )
    );

    report("Truncated read preserves output",
        check_read(
            expected, 7, 0,
            UEEC_ABS64_INVALID_TARGET_OFFSET, 0
        )
    );

    report("Read beyond buffer rejected",
        check_read(
            expected, 8, 9,
            UEEC_ABS64_INVALID_TARGET_OFFSET, 0
        )
    );

    report("Extreme read offset rejected",
        check_read(
            expected, 8, SIZE_MAX,
            UEEC_ABS64_INVALID_TARGET_OFFSET, 0
        )
    );

    report("NULL read buffer rejected",
        check_read(
            NULL, 8, 0,
            UEEC_ABS64_INVALID_ARGUMENT, 0
        )
    );

    report("NULL read output rejected",
        ueec_abs64_read(
            expected, 8, 0, NULL
        ) == UEEC_ABS64_INVALID_ARGUMENT
    );

    report("Zero source offset",
        check_calculate(
            0x402000, 4096, 0,
            UEEC_ABS64_OK, 0x402000
        )
    );

    report("Nonzero source offset",
        check_calculate(
            0x402000, 4096, 31,
            UEEC_ABS64_OK, 0x40201f
        )
    );

    report("Numeric source base zero",
        check_calculate(
            0, 128, 32,
            UEEC_ABS64_OK, 32
        )
    );

    report("Last valid source byte",
        check_calculate(
            0x402000, 4096, 4095,
            UEEC_ABS64_OK, 0x402fff
        )
    );

    report("Maximum representable address",
        check_calculate(
            UINT64_MAX - 3, 4, 3,
            UEEC_ABS64_OK, UINT64_MAX
        )
    );

    report("Address overflow rejected",
        check_calculate(
            UINT64_MAX - 3, 5, 4,
            UEEC_ABS64_OVERFLOW, 0
        )
    );

    report("Source offset at section end rejected",
        check_calculate(
            0x402000, 4096, 4096,
            UEEC_ABS64_INVALID_SOURCE_OFFSET, 0
        )
    );

    report("Extreme source offset rejected",
        check_calculate(
            0x402000, 4096, UINT64_MAX,
            UEEC_ABS64_INVALID_SOURCE_OFFSET, 0
        )
    );

    report("Empty source section rejected",
        check_calculate(
            0x402000, 0, 0,
            UEEC_ABS64_INVALID_SOURCE_OFFSET, 0
        )
    );

    report("NULL calculation output rejected",
        ueec_abs64_calculate(
            0x402000, 4096, 0, NULL
        ) == UEEC_ABS64_INVALID_ARGUMENT
    );

    uint8_t output[8] = {0};

    report("Write exact little-endian bytes",
        ueec_abs64_write(
            output, sizeof(output), 0, value
        ) == UEEC_ABS64_OK &&
        memcmp(
            output, expected, sizeof(output)
        ) == 0
    );

    memset(unaligned, 0xa5, sizeof(unaligned));

    report("Unaligned write preserves adjacent bytes",
        ueec_abs64_write(
            unaligned, sizeof(unaligned), 1, value
        ) == UEEC_ABS64_OK &&
        unaligned[0] == 0xa5 &&
        unaligned[9] == 0xa5 &&
        memcmp(unaligned + 1, expected, 8) == 0
    );

    report("Write maximum uint64 value",
        ueec_abs64_write(
            output, sizeof(output), 0, UINT64_MAX
        ) == UEEC_ABS64_OK &&
        memcmp(output, maximum, 8) == 0
    );

    report("Truncated write preserves buffer",
        rejected_write(7, 0)
    );

    report("Write beyond buffer rejected",
        rejected_write(10, 11)
    );

    report("Extreme write offset rejected",
        rejected_write(10, SIZE_MAX)
    );

    report("NULL write buffer rejected",
        ueec_abs64_write(
            NULL, 8, 0, value
        ) == UEEC_ABS64_INVALID_ARGUMENT
    );

    uint64_t address;

    const uint8_t relocated[] = {
        0x1f, 0x20, 0x40, 0x00,
        0x00, 0x00, 0x00, 0x00
    };

    report("Calculate and encode ABS64 relocation",
        ueec_abs64_calculate(
            0x402000, 4096, 31, &address
        ) == UEEC_ABS64_OK &&
        ueec_abs64_write(
            output, sizeof(output), 0, address
        ) == UEEC_ABS64_OK &&
        memcmp(output, relocated, 8) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
