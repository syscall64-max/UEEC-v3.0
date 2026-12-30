#include "ueec_link_mapping.h"

#include <stdio.h>
#include <string.h>

#define FIXTURE_COUNT 6u
#define BUFFER_CAPACITY 1024u

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-52s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool load_fixture(
    const char *path,
    uint8_t *data,
    size_t capacity,
    ueec_link_input *input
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

    return ok &&
        ueec_link_input_read(
            data, size, input
        ) == UEEC_LINK_INPUT_OK;
}

static bool empty(
    const ueec_link_mapping *mapping
)
{
    return
        mapping->package_count == 0 &&
        mapping->packages == NULL &&
        mapping->mapping_count == 0 &&
        mapping->mappings == NULL &&
        mapping->section_count == 0 &&
        mapping->sections == NULL;
}

static bool matches(
    const ueec_link_input *inputs,
    size_t count,
    const ueec_link_mapping *mapping
)
{
    if (mapping->package_count != count ||
        !mapping->packages ||
        !mapping->sections ||
        mapping->section_count !=
            mapping->mapping_count + 1 ||
        mapping->sections[0].header.type !=
            UEEC_SECTION_HEADER ||
        mapping->sections[0].header.data_size != 0 ||
        mapping->sections[0].header.section_size != 0 ||
        mapping->sections[0].payload != NULL ||
        mapping->sections[0].payload_size != 0)
        return false;

    size_t next = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_package_view *package =
            &inputs[i].package;

        if (memcmp(
                &mapping->packages[i],
                &package->package,
                sizeof(ueec_package_hdr)
            ) != 0)
            return false;

        ueec_package_section_map local;

        if (ueec_get_package_sections(
                mapping->packages,
                mapping->package_count,
                mapping->mappings,
                mapping->mapping_count,
                (uint16_t)i,
                &local
            ) != UEEC_WIRE_OK ||
            local.count != package->section_count ||
            local.sections[0] != 0)
            return false;

        for (size_t j = 1;
             j < package->section_count;
             ++j) {

            size_t global = next + 1;

            if (next >= mapping->mapping_count ||
                global >= mapping->section_count ||
                local.sections[j] != global ||
                mapping->mappings[next].package != i ||
                mapping->mappings[next].section != global)
                return false;

            const ueec_reader_section *source =
                &package->sections[j];

            const ueec_writer_section *destination =
                &mapping->sections[global];

            if (destination->header.type !=
                    source->header.type ||
                destination->header.data_size !=
                    source->header.data_size ||
                destination->header.section_size !=
                    source->header.section_size ||
                destination->payload_size !=
                    source->storage.file_data_size)
                return false;

            if (destination->payload_size != 0) {

                if (destination->payload !=
                        source->payload ||
                    memcmp(
                        destination->payload,
                        source->payload,
                        destination->payload_size
                    ) != 0)
                    return false;

            } else if (destination->payload != NULL) {

                return false;
            }

            ++next;
        }
    }

    return next == mapping->mapping_count;
}

static bool check_mapping(
    const ueec_link_input *inputs,
    size_t count
)
{
    ueec_link_mapping mapping = {0};

    bool ok =
        ueec_link_mapping_build(
            inputs, count, &mapping
        ) == UEEC_LINK_MAPPING_OK &&
        matches(inputs, count, &mapping);

    ueec_link_mapping_destroy(&mapping);

    return ok && empty(&mapping);
}

static bool reject_input(
    const ueec_link_input *input
)
{
    ueec_link_mapping result = {0};

    ueec_link_mapping_status status =
        ueec_link_mapping_build(
            input, 1, &result
        );

    bool ok =
        status == UEEC_LINK_MAPPING_INVALID_INPUT &&
        empty(&result);

    ueec_link_mapping_destroy(&result);

    return ok;
}

static bool reordered_fixture(
    uint8_t *data,
    size_t capacity,
    ueec_link_input *result
)
{
    const uint8_t code[] = {0x90};
    const uint8_t init[] = {0x2a};

    const uint8_t name[] = "reordered";

    const uint8_t length = sizeof(name) - 1;

    const uint16_t name_index = 0;

    ueec_package_hdr package = {
        .user_mode = 1,
        .program = 1,
        .machine_type = 0,
        .machine = 10,
        .system_type = 2,
        .system = 2,
        .section_count = 2
    };

    ueec_package_info mappings[] = {
        {.package = 0, .section = 2},
        {.package = 0, .section = 1}
    };

    ueec_writer_section sections[] = {
        {
            .header = {
                .type = UEEC_SECTION_HEADER
            }
        },
        {
            .header = {
                .type = UEEC_SECTION_INIT_DATA,
                .data_size = sizeof(init),
                .section_size = 4
            },
            .payload = init,
            .payload_size = sizeof(init)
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

    ueec_container_layout layout;

    if (ueec_calculate_layout(
            UEEC_FORMAT_16,
            1, 2, 3, 1, length,
            &layout
        ) != UEEC_WIRE_OK)
        return false;

    sections[0].header.data_size =
        layout.metadata_size;

    sections[0].header.section_size =
        layout.metadata_size;

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = UEEC_ENDIAN_LITTLE,
            .format = UEEC_FORMAT_16,
            .packages = 1,
            .names = 1
        },

        .packages = &package,
        .package_count = 1,

        .mappings = mappings,
        .mapping_count = 2,

        .sections = sections,
        .section_count = 3,

        .name_lengths = &length,
        .name_count = 1,

        .name_indexes = &name_index,
        .name_index_count = 1,

        .name_data = name,
        .name_data_size = length
    };

    size_t written;

    return ueec_write_container(
        &input, data, capacity, &written
    ) == UEEC_WIRE_OK &&
        ueec_link_input_read(
            data, written, result
        ) == UEEC_LINK_INPUT_OK;
}

int main(void)
{
    const char *paths[FIXTURE_COUNT] = {
        "../11_elf_to_ueec/exit.ueec",
        "../11_elf_to_ueec/app.ueec",
        "../11_elf_to_ueec/libmath.ueec",
        "../11_elf_to_ueec/mixed.ueec",
        "../11_elf_to_ueec/fixture_abs64_pair.ueec",
        "../11_elf_to_ueec/fixture_bss_abs64.ueec"
    };

    uint8_t data[FIXTURE_COUNT][BUFFER_CAPACITY] = {{0}};

    uint8_t original[FIXTURE_COUNT][BUFFER_CAPACITY];

    ueec_link_input inputs[FIXTURE_COUNT];

    for (size_t i = 0;
         i < FIXTURE_COUNT;
         ++i) {

        if (!load_fixture(
                paths[i], data[i],
                sizeof(data[i]), &inputs[i]
            )) {

            fprintf(
                stderr,
                "Cannot load %s\n", paths[i]
            );

            return 1;
        }
    }

    memcpy(original, data, sizeof(data));

    report("Single package mapping",
        check_mapping(&inputs[0], 1)
    );

    ueec_link_input pair[] = {
        inputs[1], inputs[2]
    };

    report("Application and library mapping",
        check_mapping(pair, 2)
    );

    ueec_link_mapping mapping = {0};

    bool built = ueec_link_mapping_build(
        pair, 2, &mapping
    ) == UEEC_LINK_MAPPING_OK;

    report("Exact app + math global section count",
        built &&
        mapping.package_count == 2 &&
        mapping.mapping_count == 5 &&
        mapping.section_count == 6
    );

    report("Exact app + math section layout",
        built &&
        mapping.sections[1].header.type ==
            UEEC_SECTION_CODE &&
        mapping.sections[2].header.type ==
            UEEC_SECTION_INIT_DATA &&
        mapping.sections[3].header.type ==
            UEEC_SECTION_IMPORT &&
        mapping.sections[4].header.type ==
            UEEC_SECTION_CODE &&
        mapping.sections[5].header.type ==
            UEEC_SECTION_EXPORT
    );

    ueec_link_mapping_destroy(&mapping);

    report("Destroy resets mapping",
        empty(&mapping)
    );

    ueec_link_mapping_destroy(&mapping);
    ueec_link_mapping_destroy(NULL);

    report("Repeated destroy is safe",
        empty(&mapping)
    );

    ueec_link_input reverse[] = {
        inputs[2], inputs[1]
    };

    report("Reverse package ordering",
        check_mapping(reverse, 2)
    );

    ueec_link_input mixed[] = {
        inputs[3], inputs[2]
    };

    report("Mixed relocation and import metadata",
        check_mapping(mixed, 2)
    );

    report("All six independent packages",
        check_mapping(inputs, FIXTURE_COUNT)
    );

    ueec_link_input repeated[] = {
        inputs[2], inputs[2]
    };

    report("Mapping repeated inputs independently",
        check_mapping(repeated, 2)
    );

    built = ueec_link_mapping_build(
        &inputs[5], 1, &mapping
    ) == UEEC_LINK_MAPPING_OK;

    bool bss_found = false;
    bool bss_ok = true;

    if (built) {

        for (size_t i = 1;
             i < mapping.section_count;
             ++i) {

            const ueec_writer_section *section =
                &mapping.sections[i];

            if (section->header.type !=
                    UEEC_SECTION_UNINIT_DATA)
                continue;

            bss_found = true;

            if (section->header.data_size == 0 ||
                section->payload != NULL ||
                section->payload_size != 0)
                bss_ok = false;
        }
    }

    report("Memory-only section preserved",
        built && bss_found && bss_ok
    );

    ueec_link_mapping_destroy(&mapping);

    uint8_t synthetic[BUFFER_CAPACITY];

    ueec_link_input reordered;

    bool ready = reordered_fixture(
        synthetic, sizeof(synthetic),
        &reordered
    );

    report("Nonsequential source global mapping",
        ready &&
        reordered.package.global_sections[1] == 2 &&
        reordered.package.global_sections[2] == 1
    );

    report("Local section order preserved",
        ready &&
        check_mapping(&reordered, 1)
    );

    report("NULL inputs rejected",
        ueec_link_mapping_build(
            NULL, 1, &mapping
        ) == UEEC_LINK_MAPPING_INVALID_ARGUMENT
    );

    report("NULL result rejected",
        ueec_link_mapping_build(
            inputs, 1, NULL
        ) == UEEC_LINK_MAPPING_INVALID_ARGUMENT
    );

    report("Zero package count rejected",
        ueec_link_mapping_build(
            inputs, 0, &mapping
        ) == UEEC_LINK_MAPPING_INVALID_ARGUMENT
    );

    report("Excessive package count rejected",
        ueec_link_mapping_build(
            inputs,
            (size_t)UINT16_MAX + 1,
            &mapping
        ) == UEEC_LINK_MAPPING_INVALID_ARGUMENT
    );

    ueec_link_input invalid = inputs[1];

    invalid.container.data = NULL;

    report("Invalid source container rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.section_count = 0;

    report("Zero local section count rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.section_count =
        UEEC_MAX_PACKAGE_SECTIONS + 1;

    report("Excessive local section count rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.global_sections[0] = 1;

    report("Invalid HEADER mapping rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.global_sections[1] = 0;

    report("Non-HEADER mapped to zero rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.global_sections[2] =
        invalid.package.global_sections[1];

    report("Duplicate global section rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.global_sections[1] =
        UINT32_MAX;

    report("Out-of-range global section rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.sections[1].payload = NULL;

    report("Missing file-backed payload rejected",
        reject_input(&invalid)
    );

    invalid = inputs[1];

    invalid.package.sections[1].header.type =
        UEEC_SECTION_HEADER;

    report("Unexpected HEADER section rejected",
        reject_input(&invalid)
    );

    built = ueec_link_mapping_build(
        pair, 2, &mapping
    ) == UEEC_LINK_MAPPING_OK;

    report("Nonempty result preserved",
        built &&
        ueec_link_mapping_build(
            reverse, 2, &mapping
        ) == UEEC_LINK_MAPPING_INVALID_ARGUMENT &&
        matches(pair, 2, &mapping)
    );

    ueec_link_mapping_destroy(&mapping);

    report("All source container bytes unchanged",
        memcmp(
            data, original, sizeof(data)
        ) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
