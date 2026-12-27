#include "ueec_wire.h"

#include <stdio.h>
#include <stdbool.h>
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
    ueec_hdr header = {
        .magic = UEEC_MAGIC_INIT,
        .version = UEEC_VERSION,
        .endian = UEEC_ENDIAN_LITTLE,
        .format = UEEC_FORMAT_64,
        .packages = 0x1234,
        .names = 0x5678
    };

    const uint8_t le[] = {
        0x55, 0x45, 0x45, 0x43,
        0x01, 0x02,
        0x34, 0x12,
        0x78, 0x56
    };

    const uint8_t be[] = {
        0x55, 0x45, 0x45, 0x43,
        0x81, 0x02,
        0x12, 0x34,
        0x56, 0x78
    };

    uint8_t data[UEEC_FILE_HEADER_SIZE];
    ueec_hdr decoded = {0};

    report("Little-endian encoding",
        ueec_wire_encode_header(
            data, sizeof(data), &header
        ) == UEEC_WIRE_OK &&
        memcmp(data, le, sizeof(le)) == 0
    );

    report("Little-endian decoding",
        ueec_wire_decode_header(
            le, sizeof(le), &decoded
        ) == UEEC_WIRE_OK &&
        decoded.version == 1 &&
        decoded.endian == 0 &&
        decoded.format == 2 &&
        decoded.packages == 0x1234 &&
        decoded.names == 0x5678
    );

    header.endian = UEEC_ENDIAN_BIG;

    report("Big-endian encoding",
        ueec_wire_encode_header(
            data, sizeof(data), &header
        ) == UEEC_WIRE_OK &&
        memcmp(data, be, sizeof(be)) == 0
    );

    report("Big-endian decoding",
        ueec_wire_decode_header(
            be, sizeof(be), &decoded
        ) == UEEC_WIRE_OK &&
        decoded.version == 1 &&
        decoded.endian == 1 &&
        decoded.format == 2 &&
        decoded.packages == 0x1234 &&
        decoded.names == 0x5678
    );

    for (unsigned i = 0; i < 3; ++i) {
        size_t width = 0;

        report("Supported format width",
            ueec_format_width(
                (uint8_t)i, &width
            ) == UEEC_WIRE_OK &&
            width == ((size_t)2 << i)
        );
    }

    for (size_t i = 0; i < sizeof(le); ++i) {
        report("Truncated header decoding",
            ueec_wire_decode_header(
                le, i, &decoded
            ) == UEEC_WIRE_TRUNCATED
        );

        report("Truncated header encoding",
            ueec_wire_encode_header(
                data, i, &header
            ) == UEEC_WIRE_TRUNCATED
        );
    }

    memcpy(data, le, sizeof(data));
    data[0] = 0;

    report("Invalid magic",
        ueec_wire_decode_header(
            data, sizeof(data), &decoded
        ) == UEEC_WIRE_INVALID_MAGIC
    );

    memcpy(data, le, sizeof(data));
    data[4] = 0x02;

    report("Unsupported version",
        ueec_wire_decode_header(
            data, sizeof(data), &decoded
        ) == UEEC_WIRE_UNSUPPORTED_VERSION
    );

    memcpy(data, le, sizeof(data));
    data[5] = 255;

    report("Unsupported format",
        ueec_wire_decode_header(
            data, sizeof(data), &decoded
        ) == UEEC_WIRE_UNSUPPORTED_FORMAT
    );

    report("NULL input",
        ueec_wire_decode_header(
            NULL, sizeof(data), &decoded
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL output",
        ueec_wire_decode_header(
            le, sizeof(le), NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
