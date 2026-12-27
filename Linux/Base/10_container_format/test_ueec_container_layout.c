#include "ueec_layout.h"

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

static void test_format(
    uint8_t format,
    size_t header_size,
    size_t expected
)
{
    ueec_container_layout layout;

    ueec_wire_status status =
        ueec_calculate_layout(
            format, 2, 3, 3, 2, 7, &layout
        );

    report("Container layout",
        status == UEEC_WIRE_OK &&
        layout.package_headers_offset == 10 &&
        layout.package_info_offset == 22 &&
        layout.section_headers_offset == 40 &&
        layout.section_header_size == header_size &&
        layout.name_lengths_offset ==
            40 + 3 * header_size &&
        layout.package_name_indexes_offset ==
            42 + 3 * header_size &&
        layout.name_data_offset ==
            46 + 3 * header_size &&
        layout.metadata_size == expected
    );
}

static void test_error(
    const char *name,
    uint8_t format,
    uint16_t packages,
    uint64_t mappings,
    uint64_t sections,
    uint16_t names,
    uint64_t name_bytes,
    ueec_wire_status expected
)
{
    ueec_container_layout layout;

    uint8_t original[sizeof(layout)];

    memset(&layout, 0xa5, sizeof(layout));
    memcpy(original, &layout, sizeof(layout));

    report(name,
        ueec_calculate_layout(
            format, packages, mappings,
            sections, names, name_bytes, &layout
        ) == expected &&
        memcmp(original, &layout, sizeof(layout)) == 0
    );
}

int main(void)
{
    test_format(UEEC_FORMAT_16, 6, 71);
    test_format(UEEC_FORMAT_32, 10, 83);
    test_format(UEEC_FORMAT_64, 18, 107);

    ueec_container_layout layout;

    report("Minimum metadata layout",
        ueec_calculate_layout(
            0, 1, 0, 1, 0, 0, &layout
        ) == UEEC_WIRE_OK &&
        layout.metadata_size == 24
    );

    report("Maximum count dimensions",
        ueec_calculate_layout(
            2,
            UINT16_MAX,
            UINT64_C(4128705),
            UINT64_C(4128706),
            UINT16_MAX,
            UINT64_C(16711425),
            &layout
        ) == UEEC_WIRE_OK &&
        layout.metadata_size == 116390188
    );

    test_error(
        "Too many mappings",
        2, 1, 64, 1, 0, 0,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Missing HEADER section",
        2, 1, 0, 0, 0, 0,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Mappings without non-HEADER sections",
        2, 1, 1, 1, 0, 0,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Too many global sections",
        2, 1, 1, 3, 0, 0,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Excessive name data size",
        2, 1, 0, 1, 1, 256,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Extreme mapping count",
        2, 1, UINT64_MAX, 1, 0, 0,
        UEEC_WIRE_INVALID_COUNTS
    );

    test_error(
        "Unsupported format",
        255, 1, 0, 1, 0, 0,
        UEEC_WIRE_UNSUPPORTED_FORMAT
    );

    test_error(
        "Metadata exceeds SH16 capacity",
        0, 10000, 0, 1, 0, 0,
        UEEC_WIRE_VALUE_OVERFLOW
    );

    report("NULL layout output",
        ueec_calculate_layout(
            0, 1, 0, 1, 0, 0, NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
