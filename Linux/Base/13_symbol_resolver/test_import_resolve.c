#include "ueec_import_resolve.h"
#include "ueec_import_decode.h"

#include <stdio.h>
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

static bool read_package(
    const char *path,
    uint8_t *data,
    size_t capacity,
    ueec_package_view *package
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    size_t size = fread(data, 1, capacity, file);

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    ueec_reader_view container;

    ueec_package_validation_summary summary;

    return ueec_read_container(
               data, size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, package
           ) == UEEC_WIRE_OK &&
           ueec_validate_package_metadata(
               package, &summary
           ) == UEEC_META_OK;
}

static bool decode_imports(
    const ueec_package_view *package,
    ueec_import_library16 *library,
    ueec_import_record16 *records
)
{
    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type != UEEC_SECTION_IMPORT)
            continue;

        ueec_import16_counts counts;

        size_t size =
            (size_t)section->header.data_size;

        if (ueec_import16_measure(
                section->payload,
                size,
                package->endian,
                &counts
            ) != UEEC_META_OK ||
            counts.library_count != 1 ||
            counts.record_count != 2)
            return false;

        return ueec_import16_decode(
                   section->payload,
                   size,
                   package->endian,
                   library, 1,
                   records, 2,
                   &counts
               ) == UEEC_META_OK &&
               counts.library_count == 1 &&
               counts.record_count == 2;
    }

    return false;
}

static bool resolve_expected(
    const ueec_registry *registry,
    const ueec_import_library16 *library,
    const ueec_import_record16 *record,
    const char *expected_name,
    uint16_t destination_section,
    uint16_t destination_offset,
    uint64_t symbol_offset
)
{
    size_t length = strlen(expected_name);

    ueec_resolved_import result;

    return library->name_length == 4 &&
           memcmp(library->name, "math", 4) == 0 &&
           record->kind == UEEC_IMPORT_BY_NAME &&
           record->section == destination_section &&
           record->offset == destination_offset &&
           record->name_length == length &&
           memcmp(
               record->name, expected_name, length
           ) == 0 &&
           ueec_resolve_import_symbol(
               registry,
               library->name,
               library->name_length,
               record,
               &result
           ) == UEEC_RESOLVE_OK &&
           result.library_id == 1 &&
           result.symbol.local_section == 1 &&
           result.symbol.global_section == 1 &&
           result.symbol.section_type == UEEC_SECTION_CODE &&
           result.symbol.offset == symbol_offset;
}

static void reject(
    const char *label,
    const ueec_registry *registry,
    const uint8_t *library_name,
    size_t length,
    const ueec_import_record16 *record,
    ueec_resolve_status expected
)
{
    ueec_resolved_import result = {
        .library_id = UINT16_MAX,
        .symbol = {
            .local_section = UINT16_MAX,
            .global_section = UINT32_MAX,
            .offset = UINT64_MAX,
            .section_type = UINT16_MAX
        }
    };

    ueec_resolve_status status =
        ueec_resolve_import_symbol(
            registry,
            library_name, length,
            record, &result
        );

    report(label,
        status == expected &&
        result.library_id == UINT16_MAX &&
        result.symbol.local_section == UINT16_MAX &&
        result.symbol.global_section == UINT32_MAX &&
        result.symbol.offset == UINT64_MAX &&
        result.symbol.section_type == UINT16_MAX
    );
}

int main(void)
{
    uint8_t library_data[256];
    uint8_t app_data[256];
    uint8_t mixed_data[256];

    ueec_package_view library;
    ueec_package_view app;
    ueec_package_view mixed;

    if (!read_package(
            "../11_elf_to_ueec/libmath.ueec",
            library_data, sizeof(library_data),
            &library
        ) ||
        !read_package(
            "../11_elf_to_ueec/app.ueec",
            app_data, sizeof(app_data), &app
        ) ||
        !read_package(
            "../11_elf_to_ueec/mixed.ueec",
            mixed_data, sizeof(mixed_data), &mixed
        )) {

        fprintf(stderr, "Fixture validation failed\n");
        return 1;
    }

    ueec_registry registry = {0};

    const uint8_t math[] = "math";
    const uint8_t alias[] = "libmath";

    ueec_registry_id id = 0;

    report("Register provider library",
        ueec_registry_add(
            &registry, math, 4, &library, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1
    );

    ueec_import_library16 app_library;
    ueec_import_library16 mixed_library;

    ueec_import_record16 app_records[2];
    ueec_import_record16 mixed_records[2];

    bool app_ok = decode_imports(
        &app, &app_library, app_records
    );

    bool mixed_ok = decode_imports(
        &mixed, &mixed_library, mixed_records
    );

    report("Decode app IMPORT section", app_ok);
    report("Decode mixed IMPORT section", mixed_ok);

    if (!app_ok || !mixed_ok)
        return 1;

    report("Resolve app math::add",
        resolve_expected(
            &registry, &app_library,
            &app_records[0], "add",
            2, 0, 0
        )
    );

    report("Resolve app math::multiply",
        resolve_expected(
            &registry, &app_library,
            &app_records[1], "multiply",
            2, 8, 16
        )
    );

    report("Resolve mixed math::add",
        resolve_expected(
            &registry, &mixed_library,
            &mixed_records[0], "add",
            3, 8, 0
        )
    );

    report("Resolve mixed math::multiply",
        resolve_expected(
            &registry, &mixed_library,
            &mixed_records[1], "multiply",
            3, 16, 16
        )
    );

    report("Register explicit provider alias",
        ueec_registry_add(
            &registry, alias, 7, &library, &id
        ) == UEEC_REGISTRY_OK &&
        id == 2
    );

    ueec_resolved_import result;

    report("Resolve symbol through alias",
        ueec_resolve_import_symbol(
            &registry, alias, 7,
            &app_records[1], &result
        ) == UEEC_RESOLVE_OK &&
        result.library_id == 2 &&
        result.symbol.offset == 16
    );

    reject(
        "Missing library",
        &registry,
        (const uint8_t *)"missing", 7,
        &app_records[0],
        UEEC_RESOLVE_LIBRARY_NOT_FOUND
    );

    reject(
        "Case-sensitive library identity",
        &registry,
        (const uint8_t *)"Math", 4,
        &app_records[0],
        UEEC_RESOLVE_LIBRARY_NOT_FOUND
    );

    reject(
        "Empty library name",
        &registry, math, 0,
        &app_records[0],
        UEEC_RESOLVE_INVALID_LIBRARY_NAME
    );

    reject(
        "NULL library name",
        &registry, NULL, 4,
        &app_records[0],
        UEEC_RESOLVE_INVALID_LIBRARY_NAME
    );

    ueec_import_record16 record = app_records[0];

    record.name = (const uint8_t *)"subtract";
    record.name_length = 8;

    reject(
        "Missing exported symbol",
        &registry, math, 4, &record,
        UEEC_RESOLVE_SYMBOL_NOT_FOUND
    );

    record = app_records[0];
    record.name_length = 0;

    reject(
        "Empty symbol name",
        &registry, math, 4, &record,
        UEEC_RESOLVE_INVALID_SYMBOL_NAME
    );

    record = app_records[0];
    record.name = NULL;

    reject(
        "NULL symbol name",
        &registry, math, 4, &record,
        UEEC_RESOLVE_INVALID_SYMBOL_NAME
    );

    record = app_records[0];
    record.kind = UEEC_IMPORT_BY_ORDINAL;
    record.ordinal = 7;

    reject(
        "Unsupported ordinal resolution",
        &registry, math, 4, &record,
        UEEC_RESOLVE_UNSUPPORTED_ORDINAL
    );

    record.kind = 255;

    reject(
        "Invalid import kind",
        &registry, math, 4, &record,
        UEEC_RESOLVE_INVALID_IMPORT_KIND
    );

    reject(
        "NULL registry",
        NULL, math, 4, &app_records[0],
        UEEC_RESOLVE_INVALID_ARGUMENT
    );

    reject(
        "NULL import record",
        &registry, math, 4, NULL,
        UEEC_RESOLVE_INVALID_ARGUMENT
    );

    report("NULL result rejected",
        ueec_resolve_import_symbol(
            &registry, math, 4,
            &app_records[0], NULL
        ) == UEEC_RESOLVE_INVALID_ARGUMENT
    );

    ueec_registry empty = {0};

    reject(
        "Missing dependency in empty registry",
        &empty, math, 4, &app_records[0],
        UEEC_RESOLVE_LIBRARY_NOT_FOUND
    );

    report("Registry remains unchanged",
        registry.count == 2 &&
        registry.entries[0].package == &library &&
        registry.entries[1].package == &library
    );

    report("Repeated resolution",
        resolve_expected(
            &registry, &app_library,
            &app_records[0], "add",
            2, 0, 0
        )
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
