#include "ueec_package_view.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-48s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static uint8_t *read_file(
    const char *path,
    size_t *size
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    long length = ftell(file);

    if (length <= 0 ||
        fseek(file, 0, SEEK_SET) != 0) {

        fclose(file);
        return NULL;
    }

    uint8_t *data = malloc((size_t)length);

    if (!data) {
        fclose(file);
        return NULL;
    }

    bool ok =
        fread(data, 1, (size_t)length, file) ==
        (size_t)length;

    if (fclose(file) != 0)
        ok = false;

    if (!ok) {
        free(data);
        return NULL;
    }

    *size = (size_t)length;

    return data;
}

static void check_package(
    const char *path,
    const uint16_t *types,
    size_t expected_count
)
{
    size_t size = 0;
    uint8_t *data = read_file(path, &size);

    if (!data) {
        report(path, false);
        return;
    }

    ueec_reader_view container;
    ueec_package_view package;

    bool ok =
        ueec_read_container(
            data, size,
            &container
        ) == UEEC_WIRE_OK &&
        ueec_meta_read_package(
            &container, 0,
            &package
        ) == UEEC_WIRE_OK &&
        package.section_count == expected_count &&
        package.package.machine_type == 0 &&
        package.package.machine == 10 &&
        package.package.system_type == 2 &&
        package.package.system == 2;

    for (size_t i = 0;
         ok && i < expected_count;
         ++i) {

        ok =
            package.global_sections[i] == i &&
            package.sections[i].header.type ==
                types[i];
    }

    report(path, ok);

    free(data);
}

static void check_shared(
    const char *path,
    uint8_t endian
)
{
    size_t size;
    uint8_t *data = read_file(path, &size);

    if (!data) {
        report(path, false);
        return;
    }

    ueec_reader_view container;

    ueec_package_view alpha;
    ueec_package_view beta;

    const uint32_t alpha_mapping[] = {
        0, 1, 2, 3, 4
    };

    const uint32_t beta_mapping[] = {
        0, 1, 6, 5
    };

    bool ok =
        ueec_read_container(
            data, size, &container
        ) == UEEC_WIRE_OK &&
        container.metadata.header.packages == 2 &&
        ueec_meta_read_package(
            &container, 0, &alpha
        ) == UEEC_WIRE_OK &&
        ueec_meta_read_package(
            &container, 1, &beta
        ) == UEEC_WIRE_OK &&
        alpha.endian == endian &&
        beta.endian == endian &&
        alpha.section_count == 5 &&
        beta.section_count == 4 &&
        alpha.name.length == 5 &&
        memcmp(alpha.name.data, "alpha", 5) == 0 &&
        beta.name.length == 4 &&
        memcmp(beta.name.data, "beta", 4) == 0 &&
        memcmp(
            alpha.global_sections,
            alpha_mapping,
            sizeof(alpha_mapping)
        ) == 0 &&
        memcmp(
            beta.global_sections,
            beta_mapping,
            sizeof(beta_mapping)
        ) == 0 &&
        alpha.sections[1].payload ==
            beta.sections[1].payload &&
        alpha.sections[1].file_offset ==
            beta.sections[1].file_offset &&
        alpha.sections[1].header.data_size == 5 &&
        alpha.sections[3].storage.kind ==
            UEEC_STORAGE_MEMORY &&
        alpha.sections[3].header.data_size == 1000 &&
        alpha.sections[4].header.type ==
            UEEC_SECTION_STACK &&
        beta.sections[2].header.type ==
            UEEC_SECTION_CONSTANT_DATA &&
        beta.sections[3].header.type ==
            UEEC_SECTION_HEAP;

    report(path, ok);

    free(data);
}

int main(void)
{

    check_shared(
        "../10_container_format/roundtrip.16.le.ueec",
        UEEC_ENDIAN_LITTLE
    );

    check_shared(
        "../10_container_format/roundtrip.16.be.ueec",
        UEEC_ENDIAN_BIG
    );

    const uint16_t exit_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE
    };

    const uint16_t abs64_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE,
        UEEC_SECTION_CONSTANT_DATA,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_RELOCATION
    };

    const uint16_t bss_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_UNINIT_DATA,
        UEEC_SECTION_RELOCATION
    };

    const uint16_t library_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE,
        UEEC_SECTION_EXPORT
    };

    const uint16_t app_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_IMPORT
    };

    const uint16_t mixed_types[] = {
        UEEC_SECTION_HEADER,
        UEEC_SECTION_CODE,
        UEEC_SECTION_CONSTANT_DATA,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_RELOCATION,
        UEEC_SECTION_IMPORT
    };

    check_package(
        "../11_elf_to_ueec/exit.ueec",
        exit_types, 2
    );

    check_package(
        "../11_elf_to_ueec/fixture_abs64_pair.ueec",
        abs64_types, 5
    );

    check_package(
        "../11_elf_to_ueec/fixture_bss_abs64.ueec",
        bss_types, 5
    );

    check_package(
        "../11_elf_to_ueec/libmath.ueec",
        library_types, 3
    );

    check_package(
        "../11_elf_to_ueec/app.ueec",
        app_types, 4
    );

    check_package(
        "../11_elf_to_ueec/mixed.ueec",
        mixed_types, 6
    );

    size_t size;
    uint8_t *data = read_file(
        "../11_elf_to_ueec/mixed.ueec",
        &size
    );

    if (!data)
        return EXIT_FAILURE;

    ueec_reader_view container;

    if (ueec_read_container(
            data, size, &container
        ) != UEEC_WIRE_OK) {

        free(data);
        return EXIT_FAILURE;
    }

    ueec_package_view output;

    memset(&output, 0x55, sizeof(output));

    unsigned char before[sizeof(output)];

    memcpy(before, &output, sizeof(output));

    report(
        "Invalid package index preserves output",
        ueec_meta_read_package(
            &container, 1, &output
        ) == UEEC_WIRE_INVALID_MAPPING &&
        memcmp(
            before, &output, sizeof(output)
        ) == 0
    );

    report(
        "NULL container rejected",
        ueec_meta_read_package(
            NULL, 0, &output
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report(
        "NULL package output rejected",
        ueec_meta_read_package(
            &container, 0, NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    free(data);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
