#include "ueec_wire.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-42s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool same_section(
    const ueec_sh64 *a,
    const ueec_sh64 *b
)
{
    return
        a->type == b->type &&
        a->section_size == b->section_size &&
        a->data_size == b->data_size;
}

static void test_info(void)
{
    const ueec_package_info info = {
        .package = 0x1234,
        .section = 0x56789abc
    };

    const uint8_t reference[2][6] = {
        {0x34, 0x12, 0xbc, 0x9a, 0x78, 0x56},
        {0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc}
    };

    for (uint8_t endian = 0; endian < 2; ++endian) {

        uint8_t data[6];

        report("Package Info encoding",
            ueec_wire_encode_package_info(
                data, sizeof(data), endian, &info
            ) == UEEC_WIRE_OK &&
            memcmp(data, reference[endian], 6) == 0
        );

        ueec_package_info decoded = {0};

        report("Package Info decoding",
            ueec_wire_decode_package_info(
                reference[endian], 6,
                endian, &decoded
            ) == UEEC_WIRE_OK &&
            decoded.package == info.package &&
            decoded.section == info.section
        );

        for (size_t i = 0; i < 6; ++i) {

            report("Truncated Package Info encoding",
                ueec_wire_encode_package_info(
                    data, i, endian, &info
                ) == UEEC_WIRE_TRUNCATED
            );

            report("Truncated Package Info decoding",
                ueec_wire_decode_package_info(
                    reference[endian], i,
                    endian, &decoded
                ) == UEEC_WIRE_TRUNCATED
            );
        }
    }
}

static void test_section(
    uint8_t format,
    uint8_t endian,
    const ueec_sh64 *header,
    const uint8_t *reference,
    size_t size
)
{
    uint8_t data[UEEC_SH64_SIZE];
    ueec_sh64 decoded = {0};

    size_t calculated = 0;

    report("Section Header size",
        ueec_wire_section_header_size(
            format, &calculated
        ) == UEEC_WIRE_OK &&
        calculated == size
    );

    report("Section Header encoding",
        ueec_wire_encode_section_header(
            data, sizeof(data),
            endian, format, header
        ) == UEEC_WIRE_OK &&
        memcmp(data, reference, size) == 0
    );

    report("Section Header decoding",
        ueec_wire_decode_section_header(
            reference, size,
            endian, format, &decoded
        ) == UEEC_WIRE_OK &&
        same_section(header, &decoded)
    );

    for (size_t i = 0; i < size; ++i) {

        report("Truncated Section Header encoding",
            ueec_wire_encode_section_header(
                data, i, endian, format, header
            ) == UEEC_WIRE_TRUNCATED
        );

        report("Truncated Section Header decoding",
            ueec_wire_decode_section_header(
                reference, i,
                endian, format, &decoded
            ) == UEEC_WIRE_TRUNCATED
        );
    }
}

int main(void)
{
    test_info();

    const ueec_sh64 sh16 = {
        .type = 0x1234,
        .section_size = 0x4567,
        .data_size = 0x0123
    };

    const ueec_sh64 sh32 = {
        .type = 0x1234,
        .section_size = 0x89abcdef,
        .data_size = 0x01234567
    };

    const ueec_sh64 sh64 = {
        .type = 0x1234,
        .section_size = UINT64_C(0xfedcba9876543210),
        .data_size = UINT64_C(0x0123456789abcdef)
    };

    const uint8_t le16[] = {
        0x34, 0x12,
        0x67, 0x45,
        0x23, 0x01
    };

    const uint8_t be16[] = {
        0x12, 0x34,
        0x45, 0x67,
        0x01, 0x23
    };

    const uint8_t le32[] = {
        0x34, 0x12,
        0xef, 0xcd, 0xab, 0x89,
        0x67, 0x45, 0x23, 0x01
    };

    const uint8_t be32[] = {
        0x12, 0x34,
        0x89, 0xab, 0xcd, 0xef,
        0x01, 0x23, 0x45, 0x67
    };

    const uint8_t le64[] = {
        0x34, 0x12,
        0x10, 0x32, 0x54, 0x76,
        0x98, 0xba, 0xdc, 0xfe,
        0xef, 0xcd, 0xab, 0x89,
        0x67, 0x45, 0x23, 0x01
    };

    const uint8_t be64[] = {
        0x12, 0x34,
        0xfe, 0xdc, 0xba, 0x98,
        0x76, 0x54, 0x32, 0x10,
        0x01, 0x23, 0x45, 0x67,
        0x89, 0xab, 0xcd, 0xef
    };

    test_section(0, 0, &sh16, le16, sizeof(le16));
    test_section(0, 1, &sh16, be16, sizeof(be16));

    test_section(1, 0, &sh32, le32, sizeof(le32));
    test_section(1, 1, &sh32, be32, sizeof(be32));

    test_section(2, 0, &sh64, le64, sizeof(le64));
    test_section(2, 1, &sh64, be64, sizeof(be64));

    uint8_t data[UEEC_SH64_SIZE];

    report("SH16 overflow",
        ueec_wire_encode_section_header(
            data, sizeof(data), 0, 0, &sh32
        ) == UEEC_WIRE_VALUE_OVERFLOW
    );

    report("SH32 overflow",
        ueec_wire_encode_section_header(
            data, sizeof(data), 0, 1, &sh64
        ) == UEEC_WIRE_VALUE_OVERFLOW
    );

    const ueec_sh64 invalid = {
        .type = 0,
        .section_size = 1,
        .data_size = 2
    };

    report("Invalid section size encoding",
        ueec_wire_encode_section_header(
            data, sizeof(data), 0, 2, &invalid
        ) == UEEC_WIRE_INVALID_SECTION_SIZE
    );

    const uint8_t invalid16[] = {
        0, 0, 1, 0, 2, 0
    };

    ueec_sh64 decoded = {0};

    report("Invalid section size decoding",
        ueec_wire_decode_section_header(
            invalid16, sizeof(invalid16),
            0, 0, &decoded
        ) == UEEC_WIRE_INVALID_SECTION_SIZE
    );

    report("Unsupported section format",
        ueec_wire_encode_section_header(
            data, sizeof(data), 0, 255, &sh16
        ) == UEEC_WIRE_UNSUPPORTED_FORMAT
    );

    report("Invalid section endian",
        ueec_wire_decode_section_header(
            le16, sizeof(le16), 2, 0, &decoded
        ) == UEEC_WIRE_INVALID_ENDIAN
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
