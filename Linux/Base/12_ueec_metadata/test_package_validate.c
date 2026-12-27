#include "ueec_package_validate.h"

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

static uint8_t *load_package(
    const char *path,
    ueec_package_view *package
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

    ueec_reader_view container;

    if (!ok ||
        ueec_read_container(
            data, (size_t)length,
            &container
        ) != UEEC_WIRE_OK ||
        ueec_meta_read_package(
            &container, 0,
            package
        ) != UEEC_WIRE_OK) {

        free(data);
        return NULL;
    }

    return data;
}

static void check_fixture(
    const char *path,
    size_t relocations,
    size_t exports,
    size_t libraries,
    size_t imports
)
{
    ueec_package_view package;

    uint8_t *data = load_package(
        path, &package
    );

    if (!data) {
        report(path, false);
        return;
    }

    ueec_package_validation_summary summary = {0};

    bool ok =
        ueec_validate_package_metadata(
            &package, &summary
        ) == UEEC_META_OK &&
        summary.relocation_records == relocations &&
        summary.export_records == exports &&
        summary.import_libraries == libraries &&
        summary.import_records == imports &&
        summary.relocation_sections ==
            (relocations != 0) &&
        summary.export_sections ==
            (exports != 0) &&
        summary.import_sections ==
            (imports != 0);

    report(path, ok);

    free(data);
}

static void reject(
    const char *name,
    const ueec_package_view *package,
    ueec_meta_status expected
)
{
    ueec_package_validation_summary summary;

    memset(&summary, 0x55, sizeof(summary));

    unsigned char before[sizeof(summary)];

    memcpy(before, &summary, sizeof(summary));

    report(
        name,
        ueec_validate_package_metadata(
            package, &summary
        ) == expected &&
        memcmp(
            before, &summary,
            sizeof(summary)
        ) == 0
    );
}

int main(void)
{
    check_fixture(
        "../11_elf_to_ueec/exit.ueec",
        0, 0, 0, 0
    );

    check_fixture(
        "../11_elf_to_ueec/fixture_abs64_pair.ueec",
        2, 0, 0, 0
    );

    check_fixture(
        "../11_elf_to_ueec/fixture_bss_abs64.ueec",
        2, 0, 0, 0
    );

    check_fixture(
        "../11_elf_to_ueec/libmath.ueec",
        0, 2, 0, 0
    );

    check_fixture(
        "../11_elf_to_ueec/app.ueec",
        0, 0, 1, 2
    );

    check_fixture(
        "../11_elf_to_ueec/mixed.ueec",
        1, 0, 1, 2
    );

    ueec_package_view package;

    uint8_t *data = load_package(
        "../11_elf_to_ueec/mixed.ueec",
        &package
    );

    if (!data)
        return EXIT_FAILURE;

    struct mutation {
        const char *name;
        size_t section;
        size_t offset;
        uint8_t value;
        ueec_meta_status status;
    };

    const struct mutation mutations[] = {
        {
            "RELOCATION and IMPORT exact overlap",
            5, 17, 0,
            UEEC_META_PATCH_OVERLAP
        },
        {
            "RELOCATION and IMPORT partial overlap",
            4, 8, 4,
            UEEC_META_PATCH_OVERLAP
        },
        {
            "Missing relocation target section",
            4, 4, 0x3f,
            UEEC_META_INVALID_SECTION
        },
        {
            "Unsupported relocation type",
            4, 9, 0x20,
            UEEC_META_UNSUPPORTED_RELOCATION_TYPE
        },
        {
            "Invalid section-relative value",
            3, 0, 7,
            UEEC_META_INVALID_OFFSET
        },
        {
            "IMPORT targets metadata",
            5, 15, 3,
            UEEC_META_INVALID_SECTION_TYPE
        },
        {
            "Misaligned import destination",
            5, 17, 4,
            UEEC_META_MISALIGNED_SLOT
        },
        {
            "Duplicate import slot",
            5, 27, 8,
            UEEC_META_DUPLICATE_SLOT
        }
    };

    for (size_t i = 0;
         i < sizeof(mutations) / sizeof(mutations[0]);
         ++i) {

        ueec_package_view candidate = package;

        size_t index = mutations[i].section;

        size_t size =
            (size_t)candidate.sections[index]
                .header.data_size;

        uint8_t payload[64];

        if (size > sizeof(payload) ||
            mutations[i].offset >= size) {

            free(data);
            return EXIT_FAILURE;
        }

        memcpy(
            payload,
            candidate.sections[index].payload,
            size
        );

        payload[mutations[i].offset] =
            mutations[i].value;

        candidate.sections[index].payload =
            payload;

        reject(
            mutations[i].name,
            &candidate,
            mutations[i].status
        );
    }

    ueec_package_view candidate = package;

    candidate.section_count = 7;
    candidate.package.section_count = 6;
    candidate.global_sections[6] = 6;
    candidate.sections[6] = candidate.sections[4];

    reject(
        "Duplicate patches across relocation tables",
        &candidate,
        UEEC_META_PATCH_OVERLAP
    );

    free(data);

    data = load_package(
        "../11_elf_to_ueec/libmath.ueec",
        &package
    );

    if (!data)
        return EXIT_FAILURE;

    uint8_t export_payload[31];

    memcpy(
        export_payload,
        package.sections[2].payload,
        sizeof(export_payload)
    );

    export_payload[10] = 22;

    candidate = package;

    candidate.sections[2].payload =
        export_payload;

    reject(
        "Export outside CODE section",
        &candidate,
        UEEC_META_INVALID_OFFSET
    );

    candidate = package;

    candidate.section_count = 4;
    candidate.package.section_count = 3;
    candidate.global_sections[3] = 3;
    candidate.sections[3] = candidate.sections[2];

    reject(
        "Duplicate names across export tables",
        &candidate,
        UEEC_META_DUPLICATE_NAME
    );

    candidate = package;

    candidate.package.machine = 9;

    reject(
        "Unsupported architecture",
        &candidate,
        UEEC_META_UNSUPPORTED_TARGET
    );

    free(data);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
