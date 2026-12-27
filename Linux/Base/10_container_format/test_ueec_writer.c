#include "ueec_writer.h"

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

static bool save_file(
    const char *path,
    const uint8_t *data,
    size_t size
)
{
    FILE *file = fopen(path, "wb");

    if (!file)
        return false;

    bool ok = fwrite(data, 1, size, file) == size;

    if (fclose(file) != 0)
        ok = false;

    return ok;
}

int main(void)
{
    const ueec_package_hdr packages[] = {
        {
            .program = 1,
            .user_mode = 1,
            .section_count = 2
        }
    };

    const ueec_package_info mappings[] = {
        { .package = 0, .section = 1 },
        { .package = 0, .section = 2 }
    };

    const uint8_t code[] = {0x11, 0x22, 0x33};

    ueec_writer_section sections[] = {
        {
            .header = {
                .type = UEEC_SECTION_HEADER,
                .section_size = 64,
                .data_size = 53
            }
        },
        {
            .header = {
                .type = UEEC_SECTION_CODE,
                .section_size = 8,
                .data_size = 3
            },
            .payload = code,
            .payload_size = sizeof(code)
        },
        {
            .header = {
                .type = UEEC_SECTION_UNINIT_DATA,
                .section_size = 1024,
                .data_size = 1000
            }
        }
    };

    const uint8_t lengths[] = {4};
    const uint16_t indexes[] = {0};
    const uint8_t names[] = {'d', 'e', 'm', 'o'};

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = UEEC_ENDIAN_LITTLE,
            .format = UEEC_FORMAT_16,
            .packages = 1,
            .names = 1
        },
        .packages = packages,
        .package_count = 1,
        .mappings = mappings,
        .mapping_count = 2,
        .sections = sections,
        .section_count = 3,
        .name_lengths = lengths,
        .name_count = 1,
        .name_indexes = indexes,
        .name_index_count = 1,
        .name_data = names,
        .name_data_size = sizeof(names)
    };

    const uint8_t le[72] = {

        /* File Header */
        0x55, 0x45, 0x45, 0x43,
        0x01, 0x00,
        0x01, 0x00,
        0x01, 0x00,

        /* Package Header */
        0x0c, 0x00, 0x00,
        0x00, 0x00, 0x08,

        /* Package Info */
        0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x02, 0x00, 0x00, 0x00,

        /* Section Headers */
        0x00, 0x00, 0x40, 0x00, 0x35, 0x00,
        0x01, 0x00, 0x08, 0x00, 0x03, 0x00,
        0x03, 0x00, 0x00, 0x04, 0xe8, 0x03,

        /* Name Tables */
        0x04,
        0x00, 0x00,
        'd', 'e', 'm', 'o',

        /* CODE */
        [64] = 0x11,
        [65] = 0x22,
        [66] = 0x33
    };

    const uint8_t be[72] = {

        /* File Header */
        0x55, 0x45, 0x45, 0x43,
        0x81, 0x00,
        0x00, 0x01,
        0x00, 0x01,

        /* Package Header */
        0x08, 0x00, 0x00,
        0x00, 0x00, 0x0c,

        /* Package Info */
        0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x02,

        /* Section Headers */
        0x00, 0x00, 0x00, 0x40, 0x00, 0x35,
        0x00, 0x01, 0x00, 0x08, 0x00, 0x03,
        0x00, 0x03, 0x04, 0x00, 0x03, 0xe8,

        /* Name Tables */
        0x04,
        0x00, 0x00,
        'd', 'e', 'm', 'o',

        /* CODE */
        [64] = 0x11,
        [65] = 0x22,
        [66] = 0x33
    };

    const uint8_t *references[] = {le, be};

    const char *paths[] = {
        "fixture.le.ueec",
        "fixture.be.ueec"
    };

    uint8_t data[80];

    for (uint8_t endian = 0; endian < 2; ++endian) {

        input.header.endian = endian;

        memset(data, 0xa5, sizeof(data));

        size_t written = 0;

        ueec_wire_status status =
            ueec_write_container(
                &input, data, sizeof(data), &written
            );

        bool exact =
            status == UEEC_WIRE_OK &&
            written == 72 &&
            memcmp(data, references[endian], 72) == 0;

        report("Exact container binary", exact);

        bool guard = true;

        for (size_t i = 72; i < sizeof(data); ++i) {
            if (data[i] != 0xa5)
                guard = false;
        }

        report("Output boundary preserved", guard);

        report("Container file generation",
            exact && save_file(paths[endian], data, written)
        );
    }

    size_t written = 999;

    uint8_t original[sizeof(data)];

    memset(data, 0xa5, sizeof(data));
    memcpy(original, data, sizeof(data));

    report("Insufficient output capacity",
        ueec_write_container(
            &input, data, 71, &written
        ) == UEEC_WIRE_TRUNCATED &&
        written == 999 &&
        memcmp(data, original, sizeof(data)) == 0
    );

    sections[0].header.data_size = 52;

    report("Invalid model rejected before writing",
        ueec_write_container(
            &input, data, sizeof(data), &written
        ) == UEEC_WIRE_INVALID_HEADER_SECTION &&
        written == 999 &&
        memcmp(data, original, sizeof(data)) == 0
    );

    sections[0].header.data_size = 53;

    report("NULL input",
        ueec_write_container(
            NULL, data, sizeof(data), &written
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL output",
        ueec_write_container(
            &input, NULL, sizeof(data), &written
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL written count",
        ueec_write_container(
            &input, data, sizeof(data), NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
