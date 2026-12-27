#include "ueec_validate_records.h"

#include <stdio.h>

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

int main(void)
{
    uint8_t payload[24] = {2};

    ueec_package_view package = {
        .section_count = 5,
        .global_sections = {0, 1, 2, 3, 4},
        .package = {
            .machine_type = 0,
            .machine = 10,
            .system_type = 2,
            .system = 2,
            .user_mode = 1
        }
    };

    package.sections[0].header.type =
        UEEC_SECTION_HEADER;

    package.sections[1].header.type =
        UEEC_SECTION_CODE;

    package.sections[1].header.data_size = 9;

    package.sections[2].header.type =
        UEEC_SECTION_CONSTANT_DATA;

    package.sections[2].header.data_size = 7;

    package.sections[3].header.type =
        UEEC_SECTION_INIT_DATA;

    package.sections[3].header.data_size = 24;

    package.sections[3].storage.kind =
        UEEC_STORAGE_FILE;

    package.sections[3].storage.file_data_size = 24;

    package.sections[3].payload = payload;

    package.sections[4].header.type =
        UEEC_SECTION_UNINIT_DATA;

    package.sections[4].header.data_size = 4096;

    ueec_patch_span span;

    report(
        "Supported x86-64 target",
        ueec_validate_x86_64_profile(
            &package
        ) == UEEC_META_OK
    );

    const ueec_flat16_record reloc = {
        3, 2, 0, 1
    };

    report(
        "Valid ABS64 reference",
        ueec_validate_abs64_reference(
            &package, &reloc, &span
        ) == UEEC_META_OK &&
        span.global_section == 3 &&
        span.offset == 0 &&
        span.width == 8
    );

    ueec_flat16_record r = reloc;
    r.target_section = 5;

    report(
        "Invalid relocation target index",
        ueec_validate_abs64_reference(
            &package, &r, &span
        ) == UEEC_META_INVALID_SECTION
    );

    r = reloc;
    r.source_section = 0;

    report(
        "HEADER relocation source rejected",
        ueec_validate_abs64_reference(
            &package, &r, &span
        ) == UEEC_META_INVALID_SECTION
    );

    r = reloc;
    r.target_section = 1;

    report(
        "Unsupported CODE patch target",
        ueec_validate_abs64_reference(
            &package, &r, &span
        ) == UEEC_META_INVALID_SECTION_TYPE
    );

    r = reloc;
    r.offset = 17;

    report(
        "Relocation crosses target boundary",
        ueec_validate_abs64_reference(
            &package, &r, &span
        ) == UEEC_META_INVALID_OFFSET
    );

    payload[0] = 7;

    report(
        "Relocation source offset out of bounds",
        ueec_validate_abs64_reference(
            &package, &reloc, &span
        ) == UEEC_META_INVALID_OFFSET
    );

    payload[0] = 2;

    r = reloc;
    r.type = 2;

    report(
        "Unsupported relocation type",
        ueec_validate_abs64_reference(
            &package, &r, &span
        ) == UEEC_META_UNSUPPORTED_RELOCATION_TYPE
    );

    ueec_import_record16 import = {
        .kind = UEEC_IMPORT_BY_NAME,
        .section = 3,
        .offset = 8
    };

    report(
        "Valid INIT_DATA import",
        ueec_validate_import_reference64(
            &package, &import, &span
        ) == UEEC_META_OK &&
        span.global_section == 3 &&
        span.offset == 8 &&
        span.width == 8
    );

    import.section = 4;

    report(
        "Valid UNINIT_DATA import",
        ueec_validate_import_reference64(
            &package, &import, &span
        ) == UEEC_META_OK
    );

    import.section = 3;
    import.offset = 4;

    report(
        "Unaligned import slot",
        ueec_validate_import_reference64(
            &package, &import, &span
        ) == UEEC_META_MISALIGNED_SLOT
    );

    import.offset = 24;

    report(
        "Import outside section",
        ueec_validate_import_reference64(
            &package, &import, &span
        ) == UEEC_META_INVALID_OFFSET
    );

    import.section = 2;
    import.offset = 0;

    report(
        "CONSTANT_DATA import rejected",
        ueec_validate_import_reference64(
            &package, &import, &span
        ) == UEEC_META_INVALID_SECTION_TYPE
    );

    ueec_export_record16 export = {
        .section = 1,
        .offset = 0
    };

    report(
        "Valid CODE export",
        ueec_validate_export_reference(
            &package, &export
        ) == UEEC_META_OK
    );

    export.offset = 9;

    report(
        "Export at end of section",
        ueec_validate_export_reference(
            &package, &export
        ) == UEEC_META_INVALID_OFFSET
    );

    export.section = 4;
    export.offset = 4095;

    report(
        "Valid UNINIT_DATA export",
        ueec_validate_export_reference(
            &package, &export
        ) == UEEC_META_OK
    );

    ueec_patch_span spans[] = {
        {3, 16, 8},
        {3, 0, 8},
        {3, 8, 8},
        {4, 0, 8}
    };

    report(
        "Disjoint patch spans",
        ueec_validate_patch_spans(
            spans, 4
        ) == UEEC_META_OK
    );

    ueec_patch_span overlap[] = {
        {3, 0, 8},
        {3, 4, 8}
    };

    report(
        "Partially overlapping patch spans",
        ueec_validate_patch_spans(
            overlap, 2
        ) == UEEC_META_PATCH_OVERLAP
    );

    overlap[1].offset = 0;

    report(
        "Identical patch spans",
        ueec_validate_patch_spans(
            overlap, 2
        ) == UEEC_META_PATCH_OVERLAP
    );

    overlap[1].global_section = 4;

    report(
        "Same offset in different sections",
        ueec_validate_patch_spans(
            overlap, 2
        ) == UEEC_META_OK
    );

    package.package.machine = 9;

    report(
        "Unsupported target architecture",
        ueec_validate_x86_64_profile(
            &package
        ) == UEEC_META_UNSUPPORTED_TARGET
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
