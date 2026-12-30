#include "ueec_link_container.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFFER_CAPACITY 1024u
#define FIXTURE_COUNT 6u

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

static bool same_summary(
    const ueec_package_validation_summary *a,
    const ueec_package_validation_summary *b
)
{
    return
        a->relocation_sections == b->relocation_sections &&
        a->relocation_records == b->relocation_records &&
        a->export_sections == b->export_sections &&
        a->export_records == b->export_records &&
        a->import_sections == b->import_sections &&
        a->import_libraries == b->import_libraries &&
        a->import_records == b->import_records;
}

static bool verify(
    const ueec_link_input *inputs,
    size_t count,
    const ueec_link_container *output,
    uint8_t format,
    uint8_t endian
)
{
    ueec_reader_view container;

    if (ueec_read_container(
            output->data,
            output->size,
            &container
        ) != UEEC_WIRE_OK ||
        container.metadata.header.packages != count ||
        container.metadata.header.names != count ||
        container.metadata.header.format != format ||
        container.metadata.header.endian != endian)
        return false;

    size_t next = 1;

    for (size_t i = 0; i < count; ++i) {

        ueec_package_view package;

        ueec_package_validation_summary summary;

        const ueec_package_view *source =
            &inputs[i].package;

        if (ueec_meta_read_package(
                &container,
                (uint16_t)i,
                &package
            ) != UEEC_WIRE_OK ||
            ueec_validate_package_metadata(
                &package, &summary
            ) != UEEC_META_OK ||
            !same_summary(
                &summary, &inputs[i].summary
            ) ||
            package.section_count != source->section_count ||
            package.global_sections[0] != 0 ||
            package.name.length != source->name.length ||
            memcmp(
                package.name.data,
                source->name.data,
                source->name.length
            ) != 0 ||
            memcmp(
                &package.package,
                &source->package,
                sizeof(ueec_package_hdr)
            ) != 0)
            return false;

        for (size_t j = 1;
             j < package.section_count;
             ++j) {

            const ueec_reader_section *a =
                &source->sections[j];

            const ueec_reader_section *b =
                &package.sections[j];

            if (package.global_sections[j] != next++ ||
                a->header.type != b->header.type ||
                a->header.data_size != b->header.data_size ||
                a->header.section_size != b->header.section_size ||
                a->storage.kind != b->storage.kind ||
                a->storage.file_data_size !=
                    b->storage.file_data_size)
                return false;

            if (a->storage.file_data_size != 0 &&
                memcmp(
                    a->payload,
                    b->payload,
                    (size_t)a->storage.file_data_size
                ) != 0)
                return false;
        }
    }

    return
        container.metadata.section_count == next &&
        container.metadata.mapping_count == next - 1;
}

static bool check(
    const ueec_link_input *inputs,
    size_t count,
    uint8_t format,
    uint8_t endian
)
{
    ueec_link_container output = {0};

    bool ok =
        ueec_link_container_build(
            inputs, count, &output
        ) == UEEC_LINK_CONTAINER_OK &&
        verify(
            inputs, count,
            &output, format, endian
        );

    ueec_link_container_destroy(&output);

    return ok &&
        output.data == NULL &&
        output.size == 0;
}

static bool rejected(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_container_status expected
)
{
    ueec_link_container output = {0};

    ueec_link_container_status status =
        ueec_link_container_build(
            inputs, count, &output
        );

    bool ok =
        status == expected &&
        output.data == NULL &&
        output.size == 0;

    ueec_link_container_destroy(&output);

    return ok;
}

static bool synthetic_input(
    uint8_t format,
    uint8_t endian,
    const uint8_t *name,
    uint8_t length,
    uint8_t *data,
    size_t capacity,
    ueec_link_input *result
)
{
    const uint8_t code[] = {0x90};

    const uint16_t index = 0;

    ueec_package_hdr package = {
        .user_mode = 1,
        .program = 1,
        .machine_type = 0,
        .machine = 10,
        .system_type = 2,
        .system = 2,
        .section_count = 1
    };

    ueec_package_info mapping = {
        .package = 0,
        .section = 1
    };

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
                .section_size = 8
            },
            .payload = code,
            .payload_size = sizeof(code)
        }
    };

    ueec_container_layout layout;

    if (ueec_calculate_layout(
            format,
            1, 1, 2, 1, length,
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
            .endian = endian,
            .format = format,
            .packages = 1,
            .names = 1
        },

        .packages = &package,
        .package_count = 1,

        .mappings = &mapping,
        .mapping_count = 1,

        .sections = sections,
        .section_count = 2,

        .name_lengths = &length,
        .name_count = 1,

        .name_indexes = &index,
        .name_index_count = 1,

        .name_data = name,
        .name_data_size = length
    };

    size_t written;

    return ueec_write_container(
        &input,
        data, capacity,
        &written
    ) == UEEC_WIRE_OK &&
        ueec_link_input_read(
            data, written, result
        ) == UEEC_LINK_INPUT_OK;
}

static bool check_promotion(void)
{
    enum { COUNT = 256 };

    ueec_link_input *inputs = calloc(
        COUNT, sizeof(*inputs)
    );

    uint8_t (*buffers)[BUFFER_CAPACITY] = calloc(
        COUNT, sizeof(*buffers)
    );

    ueec_link_container output = {0};

    bool ok = inputs && buffers;

    if (!ok)
        goto done;

    for (size_t i = 0; i < COUNT; ++i) {

        uint8_t name[UINT8_MAX];

        char prefix[8];

        memset(name, 'x', sizeof(name));

        int length = snprintf(
            prefix, sizeof(prefix),
            "L%03zu", i
        );

        if (length != 4) {

            ok = false;
            goto done;
        }

        memcpy(name, prefix, 4);

        if (!synthetic_input(
                UEEC_FORMAT_16,
                UEEC_ENDIAN_LITTLE,
                name, sizeof(name),
                buffers[i],
                sizeof(buffers[i]),
                &inputs[i]
            )) {

            ok = false;
            goto done;
        }
    }

    ueec_reader_view view;

    ok =
        ueec_link_container_build(
            inputs, COUNT, &output
        ) == UEEC_LINK_CONTAINER_OK &&
        verify(
            inputs, COUNT, &output,
            UEEC_FORMAT_32,
            UEEC_ENDIAN_LITTLE
        ) &&
        ueec_read_container(
            output.data,
            output.size,
            &view
        ) == UEEC_WIRE_OK &&
        view.metadata.layout.metadata_size >
            UINT16_MAX;

    if (ok) {

        printf(
            "Promoted HEADER size: %zu bytes\n",
            view.metadata.layout.metadata_size
        );
    }

done:

    ueec_link_container_destroy(&output);

    free(inputs);
    free(buffers);

    return ok;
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

    for (size_t i = 0; i < FIXTURE_COUNT; ++i) {

        if (!load_fixture(
                paths[i], data[i],
                sizeof(data[i]), &inputs[i]
            )) {

            fprintf(stderr, "Cannot load %s\n", paths[i]);

            return 1;
        }
    }

    memcpy(original, data, sizeof(data));

    for (size_t i = 0; i < FIXTURE_COUNT; ++i) {

        report(paths[i],
            check(
                &inputs[i], 1,
                UEEC_FORMAT_16,
                UEEC_ENDIAN_LITTLE
            )
        );
    }

    ueec_link_input pair[] = {
        inputs[1], inputs[2]
    };

    ueec_link_container output = {0};

    bool built = ueec_link_container_build(
        pair, 2, &output
    ) == UEEC_LINK_CONTAINER_OK;

    report("Application and library combined",
        built &&
        verify(
            pair, 2, &output,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_reader_view view;

    report("Exact app + math container dimensions",
        built &&
        output.size == 218 &&
        ueec_read_container(
            output.data,
            output.size,
            &view
        ) == UEEC_WIRE_OK &&
        view.metadata.header.packages == 2 &&
        view.metadata.header.names == 2 &&
        view.metadata.mapping_count == 5 &&
        view.metadata.section_count == 6 &&
        view.metadata.layout.metadata_size == 101
    );

    ueec_link_container second = {0};

    report("Deterministic serialized output",
        built &&
        ueec_link_container_build(
            pair, 2, &second
        ) == UEEC_LINK_CONTAINER_OK &&
        second.size == output.size &&
        memcmp(
            second.data,
            output.data,
            output.size
        ) == 0
    );

    ueec_link_container_destroy(&second);

    report("Nonempty result preserved",
        built &&
        ueec_link_container_build(
            pair, 2, &output
        ) == UEEC_LINK_CONTAINER_INVALID_ARGUMENT &&
        verify(
            pair, 2, &output,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_link_container_destroy(&output);

    report("Destroy resets output",
        output.data == NULL &&
        output.size == 0
    );

    ueec_link_container_destroy(&output);
    ueec_link_container_destroy(NULL);

    ueec_link_input reverse[] = {
        inputs[2], inputs[1]
    };

    report("Reverse package order",
        check(
            reverse, 2,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_link_input mixed[] = {
        inputs[3], inputs[2]
    };

    report("Mixed relocation and import container",
        check(
            mixed, 2,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    report("Four independent packages",
        check(
            inputs, 4,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_link_input bss[] = {
        inputs[5], inputs[2]
    };

    report("Multi-package memory-only section preserved",
        check(
            bss, 2,
            UEEC_FORMAT_16,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_link_input repeated[] = {
        inputs[2], inputs[2]
    };

    report("Duplicate package names rejected",
        rejected(
            repeated, 2,
            UEEC_LINK_CONTAINER_DUPLICATE_NAME
        )
    );

    uint8_t synthetic[4][BUFFER_CAPACITY];

    ueec_link_input generated[4];

    bool ready =
        synthetic_input(
            UEEC_FORMAT_32,
            UEEC_ENDIAN_LITTLE,
            (const uint8_t *)"wide32", 6,
            synthetic[0],
            sizeof(synthetic[0]),
            &generated[0]
        ) &&
        synthetic_input(
            UEEC_FORMAT_64,
            UEEC_ENDIAN_LITTLE,
            (const uint8_t *)"wide64", 6,
            synthetic[1],
            sizeof(synthetic[1]),
            &generated[1]
        ) &&
        synthetic_input(
            UEEC_FORMAT_16,
            UEEC_ENDIAN_BIG,
            (const uint8_t *)"big16", 5,
            synthetic[2],
            sizeof(synthetic[2]),
            &generated[2]
        ) &&
        synthetic_input(
            UEEC_FORMAT_32,
            UEEC_ENDIAN_BIG,
            (const uint8_t *)"big32", 5,
            synthetic[3],
            sizeof(synthetic[3]),
            &generated[3]
        );

    if (!ready) {

        fprintf(stderr, "Synthetic inputs failed\n");

        return 1;
    }

    ueec_link_input wide32[] = {
        inputs[0], generated[0]
    };

    report("Mixed 16/32-bit input formats",
        check(
            wide32, 2,
            UEEC_FORMAT_32,
            UEEC_ENDIAN_LITTLE
        )
    );

    ueec_link_input wide64[] = {
        inputs[0], generated[0], generated[1]
    };

    report("Mixed 16/32/64-bit input formats",
        check(
            wide64, 3,
            UEEC_FORMAT_64,
            UEEC_ENDIAN_LITTLE
        )
    );

    report("Big Endian multi-package container",
        check(
            &generated[2], 2,
            UEEC_FORMAT_32,
            UEEC_ENDIAN_BIG
        )
    );

    ueec_link_input incompatible[] = {
        inputs[0], generated[2]
    };

    report("Mixed metadata byte order rejected",
        rejected(
            incompatible, 2,
            UEEC_LINK_CONTAINER_ENDIAN_MISMATCH
        )
    );

    report("Automatic 16-to-32-bit HEADER promotion",
        check_promotion()
    );

    report("NULL inputs rejected",
        rejected(
            NULL, 1,
            UEEC_LINK_CONTAINER_INVALID_ARGUMENT
        )
    );

    report("NULL result rejected",
        ueec_link_container_build(
            inputs, 1, NULL
        ) == UEEC_LINK_CONTAINER_INVALID_ARGUMENT
    );

    report("Zero package count rejected",
        rejected(
            inputs, 0,
            UEEC_LINK_CONTAINER_INVALID_ARGUMENT
        )
    );

    report("Excessive package count rejected",
        rejected(
            inputs,
            (size_t)UINT16_MAX + 1,
            UEEC_LINK_CONTAINER_INVALID_ARGUMENT
        )
    );

    ueec_link_input invalid = inputs[0];

    invalid.container.metadata.header.format = 255;

    report("Invalid source format rejected",
        rejected(
            &invalid, 1,
            UEEC_LINK_CONTAINER_INVALID_INPUT
        )
    );

    invalid = inputs[0];

    invalid.package.sections[1].payload = NULL;

    report("Invalid source payload rejected",
        rejected(
            &invalid, 1,
            UEEC_LINK_CONTAINER_INVALID_INPUT
        )
    );

    built = ueec_link_container_build(
        &generated[0], 1, &output
    ) == UEEC_LINK_CONTAINER_OK;

    if (built) {

        memset(
            synthetic[0],
            0,
            sizeof(synthetic[0])
        );
    }

    report("Serialized output owns its storage",
        built &&
        ueec_read_container(
            output.data,
            output.size,
            &view
        ) == UEEC_WIRE_OK
    );

    ueec_link_container_destroy(&output);

    report("All original containers unchanged",
        memcmp(
            data, original,
            sizeof(data)
        ) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
