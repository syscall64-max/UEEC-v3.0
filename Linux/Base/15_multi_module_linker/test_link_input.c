#include "ueec_link_input.h"
#include "ueec_writer.h"

#include <stdio.h>
#include <string.h>

#define BUFFER_CAPACITY 1024u

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-50s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool read_file(
    const char *path,
    uint8_t *data,
    size_t capacity,
    size_t *result
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    size_t size = fread(
        data, 1, capacity, file
    );

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    *result = size;

    return true;
}

static bool rejected(
    const uint8_t *data,
    size_t size,
    ueec_link_input_status expected
)
{
    ueec_link_input result;

    uint8_t original[sizeof(result)];

    memset(&result, 0xa5, sizeof(result));

    memcpy(
        original, &result,
        sizeof(result)
    );

    return
        ueec_link_input_read(
            data, size, &result
        ) == expected &&
        memcmp(
            &result, original,
            sizeof(result)
        ) == 0;
}

static void check_fixture(
    const char *path,
    const char *expected_name,
    size_t expected_sections
)
{
    uint8_t data[BUFFER_CAPACITY];
    uint8_t original[BUFFER_CAPACITY];

    size_t size;

    if (!read_file(
            path, data,
            sizeof(data), &size
        )) {

        report(path, false);
        return;
    }

    memcpy(original, data, size);

    ueec_link_input input;

    bool ok =
        ueec_link_input_read(
            data, size, &input
        ) == UEEC_LINK_INPUT_OK &&
        input.container.data == data &&
        input.container.size == size &&
        input.container.metadata.header.packages == 1 &&
        input.package.package_index == 0 &&
        input.package.section_count ==
            input.container.metadata.section_count &&
        input.package.global_sections[0] == 0 &&
        input.package.sections[0].header.type ==
            UEEC_SECTION_HEADER;

    if (ok && expected_name) {

        size_t length = strlen(expected_name);

        ok =
            input.package.name.length == length &&
            memcmp(
                input.package.name.data,
                expected_name,
                length
            ) == 0;
    }

    if (ok && expected_sections != 0)
        ok =
            input.package.section_count ==
                expected_sections;

    report(path, ok);

    bool truncations_ok = true;

    for (size_t i = 0; i < size; ++i) {

        if (!rejected(
                data,
                i,
                UEEC_LINK_INPUT_INVALID_CONTAINER
            )) {

            truncations_ok = false;
            break;
        }
    }

    report(
        "All truncated prefixes rejected",
        truncations_ok
    );

    report(
        "Original fixture bytes unchanged",
        memcmp(data, original, size) == 0
    );
}

static bool build_fixture(
    uint8_t format,
    uint8_t endian,
    uint16_t machine,
    bool shared,
    const uint8_t *name,
    uint8_t name_length,
    uint8_t *output,
    size_t capacity,
    size_t *written
)
{
    ueec_package_hdr package = {
        .user_mode = 1,
        .program = 1,
        .machine_type = 0,
        .machine = machine,
        .system_type = 2,
        .system = 2,
        .section_count = shared ? 2 : 1
    };

    ueec_package_info mappings[] = {
        {.package = 0, .section = 1},
        {.package = 0, .section = 1}
    };

    const uint8_t code[] = {0x90};

    ueec_writer_section sections[] = {
        {
            .header = {
                .type = UEEC_SECTION_HEADER
            }
        },
        {
            .header = {
                .type = UEEC_SECTION_CODE,
                .data_size = sizeof(code),
                .section_size = sizeof(code)
            },
            .payload = code,
            .payload_size = sizeof(code)
        }
    };

    const uint16_t name_index = 0;

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = endian,
            .format = format,
            .packages = 1,
            .names = 1
        },

        .packages = &package,
        .package_count = 1,

        .mappings = mappings,
        .mapping_count = shared ? 2 : 1,

        .sections = sections,
        .section_count = 2,

        .name_lengths = &name_length,
        .name_count = 1,

        .name_indexes = &name_index,
        .name_index_count = 1,

        .name_data = name,
        .name_data_size = name_length
    };

    ueec_container_layout layout;

    if (ueec_calculate_layout(
            format,
            1,
            input.mapping_count,
            input.section_count,
            1,
            name_length,
            &layout
        ) != UEEC_WIRE_OK)
        return false;

    sections[0].header.data_size =
        layout.metadata_size;

    sections[0].header.section_size =
        layout.metadata_size;

    return ueec_write_container(
        &input,
        output,
        capacity,
        written
    ) == UEEC_WIRE_OK;
}

static bool wire_valid(
    const uint8_t *data,
    size_t size
)
{
    ueec_reader_view view;

    return ueec_read_container(
        data, size, &view
    ) == UEEC_WIRE_OK;
}

int main(void)
{
    check_fixture(
        "../11_elf_to_ueec/exit.ueec",
        "exit", 2
    );

    check_fixture(
        "../11_elf_to_ueec/app.ueec",
        "app", 4
    );

    check_fixture(
        "../11_elf_to_ueec/libmath.ueec",
        "math", 3
    );

    check_fixture(
        "../11_elf_to_ueec/mixed.ueec",
        "mixed", 6
    );

    check_fixture(
        "../11_elf_to_ueec/fixture_abs64_pair.ueec",
        NULL, 0
    );

    check_fixture(
        "../11_elf_to_ueec/fixture_bss_abs64.ueec",
        NULL, 0
    );

    uint8_t data[BUFFER_CAPACITY];

    size_t size;

    report("NULL input rejected",
        rejected(
            NULL, 0,
            UEEC_LINK_INPUT_INVALID_ARGUMENT
        )
    );

    report("NULL output rejected",
        ueec_link_input_read(
            data, 0, NULL
        ) == UEEC_LINK_INPUT_INVALID_ARGUMENT
    );

    report("Empty container rejected",
        rejected(
            data, 0,
            UEEC_LINK_INPUT_INVALID_CONTAINER
        )
    );

    report("Existing multi-package LE input rejected",
        read_file(
            "../10_container_format/roundtrip.16.le.ueec",
            data, sizeof(data), &size
        ) &&
        wire_valid(data, size) &&
        rejected(
            data, size,
            UEEC_LINK_INPUT_UNSUPPORTED_PACKAGE_COUNT
        )
    );

    report("Existing multi-package BE input rejected",
        read_file(
            "../10_container_format/roundtrip.16.be.ueec",
            data, sizeof(data), &size
        ) &&
        wire_valid(data, size) &&
        rejected(
            data, size,
            UEEC_LINK_INPUT_UNSUPPORTED_PACKAGE_COUNT
        )
    );

    const uint8_t name[] = "demo";

    const uint8_t formats[] = {
        UEEC_FORMAT_16,
        UEEC_FORMAT_32,
        UEEC_FORMAT_64
    };

    const uint8_t endians[] = {
        UEEC_ENDIAN_LITTLE,
        UEEC_ENDIAN_BIG
    };

    for (size_t i = 0; i < 3; ++i) {

        for (size_t j = 0; j < 2; ++j) {

            char label[80];

            snprintf(
                label, sizeof(label),
                "Synthetic %u-bit %s input",
                16u << formats[i],
                j == 0 ? "LE" : "BE"
            );

            ueec_link_input input;

            report(label,
                build_fixture(
                    formats[i],
                    endians[j],
                    10,
                    false,
                    name, 4,
                    data, sizeof(data), &size
                ) &&
                ueec_link_input_read(
                    data, size, &input
                ) == UEEC_LINK_INPUT_OK &&
                input.container.metadata.header.format ==
                    formats[i] &&
                input.package.endian == endians[j] &&
                input.package.section_count == 2
            );
        }
    }

    report("Unsupported machine rejected",
        build_fixture(
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE,
            0, false,
            name, 4,
            data, sizeof(data), &size
        ) &&
        wire_valid(data, size) &&
        rejected(
            data, size,
            UEEC_LINK_INPUT_UNSUPPORTED_TARGET
        )
    );

    report("Shared local section rejected",
        build_fixture(
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE,
            10, true,
            name, 4,
            data, sizeof(data), &size
        ) &&
        wire_valid(data, size) &&
        rejected(
            data, size,
            UEEC_LINK_INPUT_SHARED_SECTIONS
        )
    );

    const uint8_t bad_name[] = {
        'a', 0, 'b'
    };

    report("Embedded NUL in package name rejected",
        build_fixture(
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE,
            10, false,
            bad_name, sizeof(bad_name),
            data, sizeof(data), &size
        ) &&
        wire_valid(data, size) &&
        rejected(
            data, size,
            UEEC_LINK_INPUT_INVALID_NAME
        )
    );

    uint8_t maximum_name[UINT8_MAX];

    memset(
        maximum_name, 'x',
        sizeof(maximum_name)
    );

    ueec_link_input maximum_input;

    report("Maximum 255-byte package name accepted",
        build_fixture(
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE,
            10, false,
            maximum_name,
            sizeof(maximum_name),
            data, sizeof(data), &size
        ) &&
        ueec_link_input_read(
            data, size, &maximum_input
        ) == UEEC_LINK_INPUT_OK &&
        maximum_input.package.name.length ==
            UINT8_MAX
    );

    bool ok = read_file(
        "../11_elf_to_ueec/mixed.ueec",
        data, sizeof(data), &size
    );

    ueec_link_input mixed;

    ok = ok &&
        ueec_link_input_read(
            data, size, &mixed
        ) == UEEC_LINK_INPUT_OK;

    size_t offset = 0;
    bool found = false;

    if (ok) {

        for (size_t i = 1;
             i < mixed.package.section_count;
             ++i) {

            if (mixed.package.sections[i].header.type ==
                    UEEC_SECTION_RELOCATION) {

                offset =
                    mixed.package.sections[i].file_offset;

                found = true;
                break;
            }
        }
    }

    if (found && offset < size) {

        data[offset] = 0xff;

        report("Invalid relocation metadata rejected",
            wire_valid(data, size) &&
            rejected(
                data, size,
                UEEC_LINK_INPUT_INVALID_METADATA
            )
        );

    } else {

        report(
            "Invalid relocation metadata rejected",
            false
        );
    }

    if (read_file(
            "../11_elf_to_ueec/exit.ueec",
            data, sizeof(data), &size
        ) && size < sizeof(data)) {

        data[size] = 0;

        report("Trailing bytes rejected",
            rejected(
                data, size + 1,
                UEEC_LINK_INPUT_INVALID_CONTAINER
            )
        );

        data[0] = 0;

        report("Invalid UEEC magic rejected",
            rejected(
                data, size,
                UEEC_LINK_INPUT_INVALID_CONTAINER
            )
        );

    } else {

        report("Trailing bytes rejected", false);
        report("Invalid UEEC magic rejected", false);
    }

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
