#include "ueec_export_lookup.h"
#include "ueec_package_validate.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-45s %s\n",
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

static bool same_location(
    const ueec_symbol_location *a,
    const ueec_symbol_location *b
)
{
    return a->local_section == b->local_section &&
           a->global_section == b->global_section &&
           a->offset == b->offset &&
           a->section_type == b->section_type;
}

static void reject(
    const char *label,
    const ueec_package_view *package,
    const uint8_t *name,
    size_t length,
    ueec_lookup_status expected
)
{
    const ueec_symbol_location sentinel = {
        .local_section = UINT16_MAX,
        .global_section = UINT32_MAX,
        .offset = UINT64_MAX,
        .section_type = UINT16_MAX
    };

    ueec_symbol_location result = sentinel;

    ueec_lookup_status status =
        ueec_export_lookup_name(
            package, name, length, &result
        );

    report(
        label,
        status == expected &&
        same_location(&result, &sentinel)
    );
}

int main(void)
{
    uint8_t library_data[256];
    uint8_t program_data[256];

    ueec_package_view library;
    ueec_package_view program;

    if (!read_package(
            "../11_elf_to_ueec/libmath.ueec",
            library_data, sizeof(library_data),
            &library
        ) ||
        !read_package(
            "../11_elf_to_ueec/app.ueec",
            program_data, sizeof(program_data),
            &program
        )) {

        fprintf(stderr, "Fixture validation failed\n");
        return 1;
    }

    ueec_symbol_location location = {0};

    const uint8_t add[] = {'a', 'd', 'd'};

    const uint8_t multiply[] = "multiply";

    report("Resolve add",
        ueec_export_lookup_name(
            &library, add, sizeof(add), &location
        ) == UEEC_LOOKUP_OK &&
        location.local_section == 1 &&
        location.global_section == 1 &&
        location.offset == 0 &&
        location.section_type == UEEC_SECTION_CODE
    );

    report("Resolve multiply",
        ueec_export_lookup_name(
            &library, multiply, 8, &location
        ) == UEEC_LOOKUP_OK &&
        location.local_section == 1 &&
        location.global_section == 1 &&
        location.offset == 16 &&
        location.section_type == UEEC_SECTION_CODE
    );

    reject(
        "Missing symbol",
        &library,
        (const uint8_t *)"subtract", 8,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Case-sensitive symbol name",
        &library,
        (const uint8_t *)"Add", 3,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Incomplete symbol name",
        &library, multiply, 3,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Longer symbol name",
        &library,
        (const uint8_t *)"addition", 8,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Name before first export",
        &library,
        (const uint8_t *)"aaa", 3,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Name after last export",
        &library,
        (const uint8_t *)"zzz", 3,
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Package without EXPORT section",
        &program, add, sizeof(add),
        UEEC_LOOKUP_NOT_FOUND
    );

    reject(
        "Empty symbol name",
        &library, add, 0,
        UEEC_LOOKUP_INVALID_NAME
    );

    reject(
        "NULL symbol name",
        &library, NULL, 3,
        UEEC_LOOKUP_INVALID_NAME
    );

    const uint8_t invalid_name[] = {'a', 0, 'd'};

    reject(
        "Embedded NUL rejected",
        &library,
        invalid_name, sizeof(invalid_name),
        UEEC_LOOKUP_INVALID_NAME
    );

    reject(
        "Excessive name length rejected",
        &library,
        add, (size_t)UINT16_MAX + 1,
        UEEC_LOOKUP_INVALID_NAME
    );

    reject(
        "NULL package rejected",
        NULL, add, sizeof(add),
        UEEC_LOOKUP_INVALID_ARGUMENT
    );

    report("NULL output rejected",
        ueec_export_lookup_name(
            &library, add, sizeof(add), NULL
        ) == UEEC_LOOKUP_INVALID_ARGUMENT
    );

    size_t export_index = 0;

    for (size_t i = 1;
         i < library.section_count;
         ++i) {

        if (library.sections[i].header.type ==
            UEEC_SECTION_EXPORT) {

            export_index = i;
            break;
        }
    }

    if (!export_index ||
        library.section_count >=
            UEEC_MAX_PACKAGE_SECTIONS) {

        fprintf(stderr, "Unexpected fixture layout\n");
        return 1;
    }

    /*
     * Defensive tests use modified in-memory views.
     * Original container bytes remain unchanged.
     */

    ueec_package_view invalid = library;

    invalid.sections[export_index].header.data_size = 1;

    reject(
        "Truncated EXPORT metadata rejected",
        &invalid, add, sizeof(add),
        UEEC_LOOKUP_INVALID_METADATA
    );

    invalid = library;

    invalid.sections[export_index].payload = NULL;

    reject(
        "Missing EXPORT payload rejected",
        &invalid, add, sizeof(add),
        UEEC_LOOKUP_INVALID_METADATA
    );

    invalid = library;

    invalid.sections[1].header.data_size = 0;

    reject(
        "Invalid symbol offset rejected",
        &invalid, add, sizeof(add),
        UEEC_LOOKUP_INVALID_METADATA
    );

    invalid = library;

    size_t next = invalid.section_count++;

    invalid.sections[next] =
        invalid.sections[export_index];

    invalid.global_sections[next] =
        invalid.global_sections[export_index];

    reject(
        "Ambiguous symbol rejected",
        &invalid, add, sizeof(add),
        UEEC_LOOKUP_AMBIGUOUS
    );

    report("Original library remains usable",
        ueec_export_lookup_name(
            &library, multiply, 8, &location
        ) == UEEC_LOOKUP_OK &&
        location.offset == 16
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
