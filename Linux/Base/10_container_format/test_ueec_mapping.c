#include "ueec_mapping.h"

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

int main(void)
{
    const ueec_package_hdr packages[] = {
        { .section_count = 2 },
        { .section_count = 1 },
        { .section_count = 2 }
    };

    const ueec_package_info mappings[] = {
        { .package = 2, .section = 3 },
        { .package = 0, .section = 1 },
        { .package = 2, .section = 2 },
        { .package = 1, .section = 1 },
        { .package = 0, .section = 4 }
    };

    size_t count = 0;

    report("Mapping count",
        ueec_count_mappings(
            packages, 3, &count
        ) == UEEC_WIRE_OK &&
        count == 5
    );

    report("Shared global sections",
        ueec_validate_mappings(
            packages, 3, mappings, 5, &count
        ) == UEEC_WIRE_OK &&
        count == 5
    );

    ueec_package_section_map map;

    report("Package 0 local mapping",
        ueec_get_package_sections(
            packages, 3, mappings, 5, 0, &map
        ) == UEEC_WIRE_OK &&
        map.count == 3 &&
        map.sections[0] == 0 &&
        map.sections[1] == 1 &&
        map.sections[2] == 4
    );

    report("Package 1 local mapping",
        ueec_get_package_sections(
            packages, 3, mappings, 5, 1, &map
        ) == UEEC_WIRE_OK &&
        map.count == 2 &&
        map.sections[0] == 0 &&
        map.sections[1] == 1
    );

    report("Package 2 local mapping",
        ueec_get_package_sections(
            packages, 3, mappings, 5, 2, &map
        ) == UEEC_WIRE_OK &&
        map.count == 3 &&
        map.sections[0] == 0 &&
        map.sections[1] == 3 &&
        map.sections[2] == 2
    );

    ueec_package_info invalid[5];

    memcpy(invalid, mappings, sizeof(invalid));
    invalid[0].package = 3;

    report("Invalid package index",
        ueec_validate_mappings(
            packages, 3, invalid, 5, &count
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    memcpy(invalid, mappings, sizeof(invalid));
    invalid[0].section = 0;

    report("Explicit HEADER mapping rejected",
        ueec_validate_mappings(
            packages, 3, invalid, 5, &count
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    memcpy(invalid, mappings, sizeof(invalid));
    invalid[0].section = UINT32_MAX;

    report("Excessive global section index",
        ueec_validate_mappings(
            packages, 3, invalid, 5, &count
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    memcpy(invalid, mappings, sizeof(invalid));
    invalid[4].section = 5;

    report("Missing global section index",
        ueec_validate_mappings(
            packages, 3, invalid, 5, &count
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    memcpy(invalid, mappings, sizeof(invalid));
    invalid[3].package = 0;

    report("Incorrect package section count",
        ueec_validate_mappings(
            packages, 3, invalid, 5, &count
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    report("Incorrect total mapping count",
        ueec_validate_mappings(
            packages, 3, mappings, 4, &count
        ) == UEEC_WIRE_INVALID_COUNTS
    );

    report("Invalid package selection",
        ueec_get_package_sections(
            packages, 3, mappings, 5, 3, &map
        ) == UEEC_WIRE_INVALID_MAPPING
    );

    const ueec_package_hdr header_only = {0};

    report("HEADER-only package",
        ueec_get_package_sections(
            &header_only, 1, NULL, 0, 0, &map
        ) == UEEC_WIRE_OK &&
        map.count == 1 &&
        map.sections[0] == 0
    );

    const ueec_package_hdr maximum = {
        .section_count = 63
    };

    ueec_package_info full[63];

    for (size_t i = 0; i < 63; ++i) {
        full[i].package = 0;
        full[i].section = (uint32_t)(i + 1);
    }

    report("Maximum 64 local sections",
        ueec_get_package_sections(
            &maximum, 1, full, 63, 0, &map
        ) == UEEC_WIRE_OK &&
        map.count == 64 &&
        map.sections[0] == 0 &&
        map.sections[63] == 63
    );

    report("NULL package collection",
        ueec_count_mappings(
            NULL, 1, &count
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL mapping collection",
        ueec_validate_mappings(
            packages, 3, NULL, 5, &count
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL mapping output",
        ueec_validate_mappings(
            packages, 3, mappings, 5, NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
