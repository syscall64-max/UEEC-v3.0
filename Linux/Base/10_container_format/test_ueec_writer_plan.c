#include "ueec_writer.h"

#include <stdbool.h>
#include <stdio.h>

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
        {
            .program = 1,
            .user_mode = 1,
            .section_count = 2
        }
    };

    ueec_package_info mappings[] = {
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

    ueec_writer_plan plan;

    report("Valid container plan",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_OK &&
        plan.layout.metadata_size == 53 &&
        plan.file_size == 72
    );

    input.header.endian = UEEC_ENDIAN_BIG;

    report("Big-endian container plan",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_OK &&
        plan.file_size == 72
    );

    input.header.endian = UEEC_ENDIAN_LITTLE;

    sections[0].header.data_size = 52;

    report("Invalid HEADER metadata size",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_HEADER_SECTION
    );

    sections[0].header.data_size = 53;

    sections[1].payload_size = 2;

    report("Incorrect CODE payload size",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_PAYLOAD
    );

    sections[1].payload_size = 3;

    sections[1].payload = NULL;

    report("Missing CODE payload",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_PAYLOAD
    );

    sections[1].payload = code;

    sections[2].payload = code;
    sections[2].payload_size = 3;

    report("Unexpected UNINIT_DATA payload",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_PAYLOAD
    );

    sections[2].payload = NULL;
    sections[2].payload_size = 0;

    mappings[0].section = 2;
    mappings[1].section = 1;

    report("Invalid entry section",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_ENTRY
    );

    mappings[0].section = 1;
    mappings[1].section = 2;

    sections[2].header.type = UEEC_SECTION_HEADER;

    report("Duplicate HEADER section",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_HEADER_SECTION
    );

    sections[2].header.type = UEEC_SECTION_UNINIT_DATA;

    sections[2].header.section_size = 65536;

    report("SH16 logical size overflow",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_VALUE_OVERFLOW
    );

    sections[2].header.section_size = 1024;

    input.section_count = 2;

    report("Incorrect section count",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_INVALID_COUNTS
    );

    input.section_count = 3;

    input.header.format = UEEC_FORMAT_64;

    sections[0].header.data_size = 89;
    sections[0].header.section_size = UINT64_MAX;

    report("Physical file size overflow",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_VALUE_OVERFLOW
    );

    sections[0].header.section_size = 96;

    report("Valid SH64 container plan",
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_OK &&
        plan.layout.metadata_size == 89 &&
        plan.file_size == 104
    );

    report("NULL writer input",
        ueec_prepare_container(
            NULL, &plan
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL writer plan",
        ueec_prepare_container(
            &input, NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
