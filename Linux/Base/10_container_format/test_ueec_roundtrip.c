#include "ueec_writer.h"
#include "ueec_reader.h"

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

static bool same_package(
    const ueec_package_hdr *a,
    const ueec_package_hdr *b
)
{
    return
        a->encode == b->encode &&
        a->kernel_mode == b->kernel_mode &&
        a->user_mode == b->user_mode &&
        a->program == b->program &&
        a->library == b->library &&
        a->console == b->console &&
        a->service == b->service &&
        a->machine_type == b->machine_type &&
        a->machine == b->machine &&
        a->system_type == b->system_type &&
        a->system == b->system &&
        a->section_count == b->section_count;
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

static void test_roundtrip(
    uint8_t format,
    uint8_t endian
)
{
    const size_t metadata_sizes[] = {
        121, 149, 205
    };

    const size_t expected_offsets[] = {
        0, 224, 240, 248, 248, 248, 248
    };

    const uint64_t expected_spans[] = {
        224, 16, 8, 0, 0, 0, 8
    };

    const ueec_package_hdr packages[] = {
        {
            .program = 1,
            .user_mode = 1,
            .section_count = 4
        },
        {
            .program = 1,
            .user_mode = 1,
            .section_count = 3
        }
    };

    const ueec_package_info mappings[] = {
        {0, 1},
        {1, 1},
        {0, 2},
        {1, 6},
        {0, 3},
        {1, 5},
        {0, 4}
    };

    const uint8_t code[] = {1, 2, 3, 4, 5};
    const uint8_t init[] = {0xa1, 0xa2, 0xa3};
    const uint8_t constant[] = {0xb1, 0xb2, 0xb3, 0xb4};

    ueec_writer_section sections[] = {
        {
            .header = {
                UEEC_SECTION_HEADER, 224,
                metadata_sizes[format]
            }
        },
        {
            .header = {UEEC_SECTION_CODE, 16, 5},
            .payload = code,
            .payload_size = sizeof(code)
        },
        {
            .header = {UEEC_SECTION_INIT_DATA, 8, 3},
            .payload = init,
            .payload_size = sizeof(init)
        },
        {
            .header = {UEEC_SECTION_UNINIT_DATA, 1024, 1000}
        },
        {
            .header = {UEEC_SECTION_STACK, 4096, 4096}
        },
        {
            .header = {UEEC_SECTION_HEAP, 2048, 2048}
        },
        {
            .header = {UEEC_SECTION_CONSTANT_DATA, 8, 4},
            .payload = constant,
            .payload_size = sizeof(constant)
        }
    };

    const uint8_t lengths[] = {5, 4};
    const uint16_t indexes[] = {0, 1};

    const uint8_t names[] = {
        'a', 'l', 'p', 'h', 'a',
        'b', 'e', 't', 'a'
    };

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = endian,
            .format = format,
            .packages = 2,
            .names = 2
        },
        .packages = packages,
        .package_count = 2,
        .mappings = mappings,
        .mapping_count = 7,
        .sections = sections,
        .section_count = 7,
        .name_lengths = lengths,
        .name_count = 2,
        .name_indexes = indexes,
        .name_index_count = 2,
        .name_data = names,
        .name_data_size = sizeof(names)
    };

    ueec_writer_plan plan;

    bool ok =
        ueec_prepare_container(
            &input, &plan
        ) == UEEC_WIRE_OK &&
        plan.file_size == 256 &&
        plan.layout.metadata_size == metadata_sizes[format];

    report("Container plan", ok);

    if (!ok)
        return;

    uint8_t data[256];
    uint8_t rebuilt[256];

    size_t written;

    ok = ueec_write_container(
        &input, data, sizeof(data), &written
    ) == UEEC_WIRE_OK && written == sizeof(data);

    report("Container writing", ok);

    if (!ok)
        return;

    ueec_reader_view view;

    ok = ueec_read_container(
        data, written, &view
    ) == UEEC_WIRE_OK &&
    view.metadata.mapping_count == 7 &&
    view.metadata.section_count == 7 &&
    view.metadata.layout.metadata_size ==
        metadata_sizes[format];

    report("Container reading", ok);

    if (!ok)
        return;

    const ueec_reader_metadata *m = &view.metadata;

    report("File Header reconstruction",
        memcmp(m->header.magic, input.header.magic, 4) == 0 &&
        m->header.version == input.header.version &&
        m->header.endian == endian &&
        m->header.format == format &&
        m->header.packages == 2 &&
        m->header.names == 2
    );

    report("Name tables reconstruction",
        m->name_data_size == sizeof(names) &&
        memcmp(
            data + m->layout.name_lengths_offset,
            lengths, sizeof(lengths)
        ) == 0 &&
        memcmp(
            data + m->layout.name_data_offset,
            names, sizeof(names)
        ) == 0
    );

    ueec_package_hdr restored_packages[2];
    ueec_package_info restored_mappings[7];
    ueec_writer_section restored_sections[7] = {0};
    uint16_t restored_indexes[2];

    for (size_t i = 0; i < 2; ++i) {

        size_t offset =
            m->layout.package_headers_offset + i * 6;

        ok = ueec_wire_decode_package(
            data + offset, sizeof(data) - offset,
            endian, &restored_packages[i]
        ) == UEEC_WIRE_OK;

        report("Package reconstruction",
            ok && same_package(
                &restored_packages[i], &packages[i]
            )
        );

        if (!ok)
            return;

        offset =
            m->layout.package_name_indexes_offset + i * 2;

        ok = ueec_wire_decode_name_index(
            data + offset, sizeof(data) - offset,
            endian, &restored_indexes[i]
        ) == UEEC_WIRE_OK;

        report("Name index reconstruction",
            ok && restored_indexes[i] == indexes[i]
        );

        if (!ok)
            return;
    }

    for (size_t i = 0; i < 7; ++i) {

        size_t offset =
            m->layout.package_info_offset + i * 6;

        ok = ueec_wire_decode_package_info(
            data + offset, sizeof(data) - offset,
            endian, &restored_mappings[i]
        ) == UEEC_WIRE_OK;

        report("Mapping reconstruction",
            ok &&
            restored_mappings[i].package ==
                mappings[i].package &&
            restored_mappings[i].section ==
                mappings[i].section
        );

        if (!ok)
            return;
    }

    ueec_section_iterator iterator = {0};

    for (size_t i = 0; i < 7; ++i) {

        ueec_reader_section section;

        ok = ueec_read_next_section(
            &view, &iterator, &section
        ) == UEEC_WIRE_OK;

        if (!ok) {
            report("Section iterator", false);
            return;
        }

        bool payload_ok = true;

        if (i != 0 && sections[i].payload_size != 0) {

            payload_ok =
                section.payload != NULL &&
                section.storage.file_data_size ==
                    sections[i].payload_size &&
                memcmp(
                    section.payload,
                    sections[i].payload,
                    sections[i].payload_size
                ) == 0;
        }

        if (expected_spans[i] == 0) {

            payload_ok =
                section.payload == NULL &&
                section.storage.file_data_size == 0;

        } else {

            for (uint64_t j = section.header.data_size;
                 j < section.storage.file_size;
                 ++j) {

                if (section.payload[j] != 0)
                    payload_ok = false;
            }
        }

        report("Section iterator",
            same_section(
                &section.header, &sections[i].header
            ) &&
            section.file_offset == expected_offsets[i] &&
            section.storage.file_size == expected_spans[i] &&
            payload_ok
        );

        ueec_reader_section random;

        report("Random-access section",
            ueec_read_section(
                &view, i, &random
            ) == UEEC_WIRE_OK &&
            same_section(&random.header, &section.header) &&
            random.file_offset == section.file_offset &&
            random.payload == section.payload
        );

        restored_sections[i].header = section.header;

        if (i != 0 &&
            section.storage.kind == UEEC_STORAGE_FILE) {

            restored_sections[i].payload = section.payload;

            restored_sections[i].payload_size =
                (size_t)section.storage.file_data_size;
        }
    }

    ueec_reader_section extra;

    report("Iterator boundary",
        ueec_read_next_section(
            &view, &iterator, &extra
        ) == UEEC_WIRE_INVALID_SECTION_INDEX &&
        iterator.next_index == 7 &&
        iterator.file_cursor == 256
    );

    ueec_writer_input restored = {
        .header = m->header,

        .packages = restored_packages,
        .package_count = m->header.packages,

        .mappings = restored_mappings,
        .mapping_count = m->mapping_count,

        .sections = restored_sections,
        .section_count = m->section_count,

        .name_lengths = data + m->layout.name_lengths_offset,
        .name_count = m->header.names,

        .name_indexes = restored_indexes,
        .name_index_count = m->header.packages,

        .name_data = data + m->layout.name_data_offset,
        .name_data_size = m->name_data_size
    };

    size_t rebuilt_size;

    ok = ueec_write_container(
        &restored, rebuilt, sizeof(rebuilt),
        &rebuilt_size
    ) == UEEC_WIRE_OK &&
    rebuilt_size == sizeof(data) &&
    memcmp(data, rebuilt, sizeof(data)) == 0;

    report("Exact binary round-trip", ok);

    char path[64];

    snprintf(
        path, sizeof(path),
        "roundtrip.%u.%s.ueec",
        16u << format,
        endian == UEEC_ENDIAN_LITTLE ? "le" : "be"
    );

    report("Round-trip file generation",
        ok && save_file(path, data, sizeof(data))
    );
}

int main(void)
{
    for (uint8_t format = 0; format < 3; ++format) {

        for (uint8_t endian = 0; endian < 2; ++endian) {

            printf("\n=== Format %u / %s ===\n",
                   (unsigned)format,
                   endian == 0 ? "LE" : "BE");

            test_roundtrip(format, endian);
        }
    }

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
