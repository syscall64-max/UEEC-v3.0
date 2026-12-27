#include "ueec_names.h"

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
    const uint8_t lengths[] = {3, 5};

    const uint16_t indexes[] = {1, 0, 1};

    const uint8_t names[] = {
        'a', 'd', 'd',
        'h', 'e', 'l', 'l', 'o'
    };

    size_t total = 0;

    report("Name data size",
        ueec_name_data_size(
            lengths, 2, &total
        ) == UEEC_WIRE_OK &&
        total == 8
    );

    report("Shared package names",
        ueec_validate_names(
            lengths, 2, indexes, 3,
            names, sizeof(names)
        ) == UEEC_WIRE_OK
    );

    ueec_name_view view;

    report("Name 0",
        ueec_get_name(
            lengths, 2, names, sizeof(names),
            0, &view
        ) == UEEC_WIRE_OK &&
        view.length == 3 &&
        memcmp(view.data, "add", 3) == 0
    );

    report("Name 1",
        ueec_get_name(
            lengths, 2, names, sizeof(names),
            1, &view
        ) == UEEC_WIRE_OK &&
        view.length == 5 &&
        memcmp(view.data, "hello", 5) == 0
    );

    const uint8_t invalid_lengths[] = {0, 5};

    report("Zero name length",
        ueec_name_data_size(
            invalid_lengths, 2, &total
        ) == UEEC_WIRE_INVALID_NAME_LENGTH
    );

    const uint16_t invalid_index[] = {2};

    report("Invalid package name index",
        ueec_validate_names(
            lengths, 2, invalid_index, 1,
            names, sizeof(names)
        ) == UEEC_WIRE_INVALID_NAME_INDEX
    );

    report("Invalid name lookup",
        ueec_get_name(
            lengths, 2, names, sizeof(names),
            UINT16_MAX, &view
        ) == UEEC_WIRE_INVALID_NAME_INDEX
    );

    for (size_t i = 0; i < sizeof(names); ++i) {

        report("Truncated name data",
            ueec_validate_names(
                lengths, 2, indexes, 3, names, i
            ) == UEEC_WIRE_TRUNCATED
        );
    }

    const uint8_t extra_names[] = {
        'a', 'd', 'd',
        'h', 'e', 'l', 'l', 'o',
        'x'
    };

    report("Unexpected extra name data",
        ueec_validate_names(
            lengths, 2, indexes, 3,
            extra_names, sizeof(extra_names)
        ) == UEEC_WIRE_INVALID_NAME_DATA
    );

    const uint8_t maximum_length[] = {255};

    uint8_t maximum_name[255];

    memset(maximum_name, 'a', sizeof(maximum_name));

    report("Maximum name length",
        ueec_get_name(
            maximum_length, 1,
            maximum_name, sizeof(maximum_name),
            0, &view
        ) == UEEC_WIRE_OK &&
        view.length == 255
    );

    report("Empty name tables",
        ueec_validate_names(
            NULL, 0, NULL, 0, NULL, 0
        ) == UEEC_WIRE_OK
    );

    const uint16_t zero_index[] = {0};

    report("Package without an available name",
        ueec_validate_names(
            NULL, 0, zero_index, 1, NULL, 0
        ) == UEEC_WIRE_INVALID_NAME_INDEX
    );

    const uint8_t references[2][2] = {
        {0x34, 0x12},
        {0x12, 0x34}
    };

    for (uint8_t endian = 0; endian < 2; ++endian) {

        uint8_t bytes[2];

        report("Name Index encoding",
            ueec_wire_encode_name_index(
                bytes, sizeof(bytes),
                endian, 0x1234
            ) == UEEC_WIRE_OK &&
            memcmp(bytes, references[endian], 2) == 0
        );

        uint16_t index = 0;

        report("Name Index decoding",
            ueec_wire_decode_name_index(
                references[endian], 2,
                endian, &index
            ) == UEEC_WIRE_OK &&
            index == 0x1234
        );

        report("Truncated Name Index",
            ueec_wire_decode_name_index(
                references[endian], 1,
                endian, &index
            ) == UEEC_WIRE_TRUNCATED
        );

        report("Invalid Name Index endian",
            ueec_wire_decode_name_index(
                references[endian], 2, 2, &index
            ) == UEEC_WIRE_INVALID_ENDIAN
        );
    }

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
