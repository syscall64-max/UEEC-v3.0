#include "ueec_package_validate.h"

#include <stdio.h>
#include <stdlib.h>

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

    if (length < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {

        fclose(file);
        return NULL;
    }

    uint8_t *data = malloc(
        length ? (size_t)length : 1u
    );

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

static void print_name(
    const uint8_t *name,
    size_t length
)
{
    putchar('"');

    for (size_t i = 0; i < length; ++i) {

        uint8_t c = name[i];

        if (c == '"' || c == '\\') {

            putchar('\\');
            putchar(c);

        } else if (c >= 32 && c <= 126) {

            putchar(c);

        } else {

            printf("\\x%02x", (unsigned)c);
        }
    }

    putchar('"');
}

static void *allocate(
    size_t count,
    size_t width
)
{
    if (count == 0 ||
        count > SIZE_MAX / width)
        return NULL;

    return malloc(count * width);
}

static ueec_meta_status print_relocations(
    const ueec_reader_section *section,
    uint8_t endian
)
{
    size_t size =
        (size_t)section->header.data_size;

    size_t count;

    ueec_meta_status status =
        ueec_flat16_measure(
            section->payload,
            size, endian, &count
        );

    if (status != UEEC_META_OK)
        return status;

    ueec_flat16_record *records = allocate(
        count, sizeof(*records)
    );

    if (!records)
        return UEEC_META_OUT_OF_MEMORY;

    size_t written;

    status = ueec_flat16_decode(
        section->payload,
        size, endian,
        records, count, &written
    );

    if (status == UEEC_META_OK) {

        for (size_t i = 0; i < written; ++i) {

            printf(
                "  ABS64 target=%u offset=%u source=%u\n",
                (unsigned)records[i].target_section,
                (unsigned)records[i].offset,
                (unsigned)records[i].source_section
            );
        }
    }

    free(records);

    return status;
}

static ueec_meta_status print_exports(
    const ueec_reader_section *section,
    uint8_t endian
)
{
    size_t size =
        (size_t)section->header.data_size;

    size_t count;

    ueec_meta_status status =
        ueec_export_flat16_measure(
            section->payload,
            size, endian, &count
        );

    if (status != UEEC_META_OK)
        return status;

    ueec_export_record16 *records = allocate(
        count, sizeof(*records)
    );

    if (!records)
        return UEEC_META_OUT_OF_MEMORY;

    size_t written;

    status = ueec_export_flat16_decode(
        section->payload, size, endian,
        records, count, &written
    );

    if (status == UEEC_META_OK) {

        for (size_t i = 0; i < written; ++i) {

            printf("  EXPORT ");

            print_name(
                records[i].name,
                records[i].name_length
            );

            printf(
                " section=%u offset=%u\n",
                (unsigned)records[i].section,
                (unsigned)records[i].offset
            );
        }
    }

    free(records);

    return status;
}

static ueec_meta_status print_imports(
    const ueec_reader_section *section,
    uint8_t endian
)
{
    size_t size =
        (size_t)section->header.data_size;

    ueec_import16_counts counts;

    ueec_meta_status status =
        ueec_import16_measure(
            section->payload, size,
            endian, &counts
        );

    if (status != UEEC_META_OK)
        return status;

    ueec_import_library16 *libraries =
        allocate(
            counts.library_count,
            sizeof(*libraries)
        );

    ueec_import_record16 *records =
        allocate(
            counts.record_count,
            sizeof(*records)
        );

    if (!libraries || !records) {

        free(libraries);
        free(records);

        return UEEC_META_OUT_OF_MEMORY;
    }

    ueec_import16_counts written;

    status = ueec_import16_decode(
        section->payload, size,
        endian,
        libraries, counts.library_count,
        records, counts.record_count,
        &written
    );

    if (status == UEEC_META_OK) {

        for (size_t i = 0;
             i < written.library_count;
             ++i) {

            const ueec_import_library16 *library =
                &libraries[i];

            printf("  LIBRARY ");

            print_name(
                library->name,
                library->name_length
            );

            putchar('\n');

            for (size_t j = 0;
                 j < library->record_count;
                 ++j) {

                const ueec_import_record16 *record =
                    &library->records[j];

                printf("    IMPORT ");

                if (record->kind ==
                    UEEC_IMPORT_BY_NAME) {

                    print_name(
                        record->name,
                        record->name_length
                    );

                } else {

                    printf(
                        "ordinal=%u",
                        (unsigned)record->ordinal
                    );
                }

                printf(
                    " section=%u offset=%u\n",
                    (unsigned)record->section,
                    (unsigned)record->offset
                );
            }
        }
    }

    free(records);
    free(libraries);

    return status;
}

static ueec_meta_status print_metadata(
    const ueec_package_view *package
)
{
    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        ueec_meta_status status =
            UEEC_META_OK;

        switch (section->header.type) {

        case UEEC_SECTION_RELOCATION:

            printf("RELOCATION section %zu\n", i);

            status = print_relocations(
                section, package->endian
            );

            break;

        case UEEC_SECTION_EXPORT:

            printf("EXPORT section %zu\n", i);

            status = print_exports(
                section, package->endian
            );

            break;

        case UEEC_SECTION_IMPORT:

            printf("IMPORT section %zu\n", i);

            status = print_imports(
                section, package->endian
            );

            break;

        default:
            break;
        }

        if (status != UEEC_META_OK)
            return status;
    }

    return UEEC_META_OK;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {

        fprintf(
            stderr,
            "Usage: %s file.ueec\n",
            argv[0]
        );

        return 1;
    }

    size_t size;

    uint8_t *data = read_file(
        argv[1], &size
    );

    if (!data) {

        fprintf(
            stderr,
            "UEEC file error: unable to read input\n"
        );

        return 1;
    }

    ueec_reader_view container;

    ueec_wire_status wire_status =
        ueec_read_container(
            data, size, &container
        );

    if (wire_status != UEEC_WIRE_OK) {

        fprintf(
            stderr,
            "UEEC base error: status=%d\n",
            (int)wire_status
        );

        free(data);
        return 1;
    }

    printf("File: %s\n", argv[1]);

    printf(
        "Packages: %u\n",
        (unsigned)container.metadata.header.packages
    );

    printf(
        "Byte order: %s\n",
        container.metadata.header.endian ==
            UEEC_ENDIAN_LITTLE
        ? "Little Endian"
        : "Big Endian"
    );

    bool unsupported = false;

    for (size_t i = 0;
         i < container.metadata.header.packages;
         ++i) {

        ueec_package_view package;

        wire_status = ueec_meta_read_package(
            &container,
            (uint16_t)i,
            &package
        );

        if (wire_status != UEEC_WIRE_OK) {

            fprintf(
                stderr,
                "UEEC package error: status=%d\n",
                (int)wire_status
            );

            free(data);
            return 1;
        }

        printf("\n=== Package %zu: ", i);

        print_name(
            package.name.data,
            package.name.length
        );

        printf(" ===\n");

        printf(
            "Machine: %u:%u\n",
            (unsigned)package.package.machine_type,
            (unsigned)package.package.machine
        );

        printf(
            "System: %u:%u\n",
            (unsigned)package.package.system_type,
            (unsigned)package.package.system
        );

        printf(
            "Local sections: %zu\n",
            package.section_count
        );

        ueec_package_validation_summary summary;

        ueec_meta_status status =
            ueec_validate_package_metadata(
                &package, &summary
            );

        if (status == UEEC_META_UNSUPPORTED_TARGET) {

            printf(
                "Metadata validation: UNSUPPORTED TARGET\n"
            );

            unsupported = true;
            continue;
        }

        if (status == UEEC_META_OK)
            status = print_metadata(&package);

        if (status != UEEC_META_OK) {

            fprintf(
                stderr,
                "UEEC metadata error: package %zu: %s\n",
                i,
                ueec_meta_status_string(status)
            );

            free(data);
            return 1;
        }

        printf(
            "Relocations:      %zu\n",
            summary.relocation_records
        );

        printf(
            "Exports:          %zu\n",
            summary.export_records
        );

        printf(
            "Import libraries: %zu\n",
            summary.import_libraries
        );

        printf(
            "Imports:          %zu\n",
            summary.import_records
        );

        printf("Metadata validation: PASS\n");
    }

    free(data);

    if (unsupported) {

        printf(
            "\nContainer metadata validation: "
            "UNSUPPORTED PROFILE\n"
        );

        return 2;
    }

    printf(
        "\nContainer metadata validation: PASS\n"
    );

    return 0;
}
