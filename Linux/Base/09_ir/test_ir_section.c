#include "ir_section.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-38s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static ueec_ir_payload *make_payload(
    ueec_ir_payload_kind kind
)
{
    static const uint8_t code[] = {
        0x48, 0x89, 0xF8, 0xC3
    };

    ueec_ir_payload *payload = NULL;

    const uint8_t *data = NULL;
    size_t size = 0;
    uint64_t logical_size = 0;

    if (kind == UEEC_IR_PAYLOAD_FILE) {

        data = code;
        size = sizeof(code);
        logical_size = sizeof(code);

    } else if (kind == UEEC_IR_PAYLOAD_ZERO_FILL) {

        logical_size = 4096;
    }

    if (ueec_ir_payload_create(
            kind, data, size,
            logical_size, &payload
        ) != UEEC_IR_OK)
        return NULL;

    return payload;
}

static void check_named(
    const char *test_name,
    const ueec_ir_section_desc *desc,
    ueec_ir_payload_kind kind,
    const char *name,
    size_t name_length,
    ueec_ir_status expected
)
{
    ueec_ir_payload *payload =
        make_payload(kind);

    if (!payload) {
        report(test_name, false);
        return;
    }

    ueec_ir_payload *original = payload;

    ueec_ir_section *section = NULL;

    ueec_ir_status status =
        ueec_ir_section_create(
            desc,
            name,
            name_length,
            &payload,
            &section
        );

    bool ok = status == expected;

    if (expected == UEEC_IR_OK) {

        ueec_ir_name_view view =
            ueec_ir_section_get_name(section);

        ok = ok &&
             section != NULL &&
             payload == NULL &&
             ueec_ir_section_get_payload(section)
                 == original;

        if (name) {

            ok = ok &&
                 view.data &&
                 view.data != name &&
                 view.length == name_length &&
                 memcmp(view.data, name,
                        name_length) == 0 &&
                 view.data[name_length] == '\0';

        } else {

            ok = ok &&
                 view.data == NULL &&
                 view.length == 0;
        }

    } else {

        ok = ok &&
             section == NULL &&
             payload == original;
    }

    report(test_name, ok);

    ueec_ir_section_destroy(&section);
    ueec_ir_payload_destroy(&payload);
}

static void check(
    const char *name,
    const ueec_ir_section_desc *desc,
    ueec_ir_payload_kind kind,
    ueec_ir_status expected
)
{
    check_named(
        name, desc, kind,
        ".example", 8,
        expected
    );
}

int main(void)
{
    const ueec_ir_payload_kind file =
        UEEC_IR_PAYLOAD_FILE;

    const ueec_ir_payload_kind zero =
        UEEC_IR_PAYLOAD_ZERO_FILL;

    const ueec_ir_payload_kind none =
        UEEC_IR_PAYLOAD_NONE;

    const ueec_ir_section_desc base = {

        .id = 1,
        .source_index = 1,

        .kind = UEEC_IR_SECTION_CODE,

        .attributes =
            UEEC_IR_SECTION_ALLOC |
            UEEC_IR_SECTION_EXEC,

        .alignment = 16,

        .source_type = SHT_PROGBITS,
        .source_flags = SHF_ALLOC | SHF_EXECINSTR,
        .source_file_offset = 64,
        .source_size = 4

    };

    ueec_ir_section_desc desc = base;

    /* Valid section categories. */

    check("CODE with FILE",
          &desc, file, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_RODATA;

    check("RODATA with FILE",
          &desc, file, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_DATA;

    check("DATA with FILE",
          &desc, file, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_BSS;

    check("BSS with ZERO_FILL",
          &desc, zero, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_METADATA;

    check("METADATA with FILE",
          &desc, file, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_INACTIVE;
    desc.source_index = 0;
    desc.attributes = 0;

    check("INACTIVE with NONE",
          &desc, none, UEEC_IR_OK);

    desc.kind = UEEC_IR_SECTION_OTHER;

    check("OTHER with FILE",
          &desc, file, UEEC_IR_OK);

    check("OTHER with ZERO_FILL",
          &desc, zero, UEEC_IR_OK);

    check("OTHER with NONE",
          &desc, none, UEEC_IR_OK);

    /* Invalid metadata. */

    desc = base;
    desc.id = 0;

    check("Zero section ID",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc = base;

    desc.kind = (ueec_ir_section_kind)999;

    check("Invalid section kind",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc = base;
    desc.attributes = UINT32_MAX;

    check("Unknown attribute bits",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc = base;
    desc.alignment = 3;

    check("Invalid alignment",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc.alignment = 0;

    check("Unspecified alignment",
          &desc, file, UEEC_IR_OK);

    desc.alignment = 1;

    check("Single byte alignment",
          &desc, file, UEEC_IR_OK);

    desc.alignment = UINT64_C(1) << 63;

    check("Maximum power of two alignment",
          &desc, file, UEEC_IR_OK);

    /* Incompatible payloads. */

    desc = base;

    check("CODE with ZERO_FILL",
          &desc, zero, UEEC_IR_INVALID_SECTION);

    desc.kind = UEEC_IR_SECTION_BSS;

    check("BSS with FILE",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc.kind = UEEC_IR_SECTION_METADATA;

    check("METADATA with NONE",
          &desc, none, UEEC_IR_INVALID_SECTION);

    desc.kind = UEEC_IR_SECTION_INACTIVE;
    desc.attributes = 0;

    check("INACTIVE with FILE",
          &desc, file, UEEC_IR_INVALID_SECTION);

    desc.attributes = UEEC_IR_SECTION_ALLOC;

    check("INACTIVE with attributes",
          &desc, none, UEEC_IR_INVALID_SECTION);

    check("NULL descriptor",
          NULL, file, UEEC_IR_INVALID_ARGUMENT);

    /* Ownership transfer. */

    desc = base;

    char section_name[] = ".text";

    ueec_ir_payload *payload =
        make_payload(file);

    ueec_ir_payload *original = payload;

    ueec_ir_section *section = NULL;

    ueec_ir_status status =
        ueec_ir_section_create(
            &desc,
            section_name,
            sizeof(section_name) - 1,
            &payload,
            &section
        );

    report("Create owned section",
           status == UEEC_IR_OK &&
           section != NULL);

    report("Payload ownership transferred",
           original &&
           payload == NULL &&
           ueec_ir_section_get_payload(section)
               == original);

    section_name[0] = 'X';
    desc.alignment = 32;

    ueec_ir_name_view name_view =
        ueec_ir_section_get_name(section);

    report("Independent section name",
           name_view.data &&
           name_view.length == 5 &&
           memcmp(name_view.data, ".text", 5) == 0);

    const ueec_ir_section_desc *stored =
        ueec_ir_section_get_desc(section);

    report("Independent section metadata",
           stored &&
           stored->source_index == 1 &&
           stored->alignment == 16 &&
           stored->source_file_offset == 64 &&
           stored->source_size == 4);

    ueec_ir_payload_view view = {0};

    const uint8_t expected[] = {
        0x48, 0x89, 0xF8, 0xC3
    };

    report("Section payload content",
           ueec_ir_payload_get(
               ueec_ir_section_get_payload(section),
               &view
           ) == UEEC_IR_OK &&
           view.file_size == sizeof(expected) &&
           view.data &&
           memcmp(view.data, expected,
                  sizeof(expected)) == 0);

    ueec_ir_payload *second =
        make_payload(file);

    ueec_ir_payload *saved_payload = second;
    ueec_ir_section *saved_section = section;

    status = ueec_ir_section_create(
        &base,
        ".other", 6,
        &second,
        &section
    );

    report("Occupied section output rejected",
           saved_section &&
           saved_payload &&
           status == UEEC_IR_INVALID_ARGUMENT &&
           section == saved_section &&
           second == saved_payload);

    ueec_ir_payload_destroy(&second);
    ueec_ir_section_destroy(&section);
    ueec_ir_payload_destroy(&payload);

    report("Destroy clears section pointer",
           section == NULL);

    ueec_ir_section_destroy(&section);

    report("Repeated section destroy",
           section == NULL);

    ueec_ir_section_destroy(NULL);

    name_view = ueec_ir_section_get_name(NULL);

    report("NULL section getters",
           ueec_ir_section_get_desc(NULL) == NULL &&
           ueec_ir_section_get_payload(NULL) == NULL &&
           name_view.data == NULL &&
           name_view.length == 0);

    /* API arguments. */

    report("NULL payload slot",
           ueec_ir_section_create(
               &base, NULL, 0,
               NULL, &section
           ) == UEEC_IR_INVALID_ARGUMENT);

    report("Empty payload slot",
           ueec_ir_section_create(
               &base, NULL, 0,
               &payload, &section
           ) == UEEC_IR_INVALID_ARGUMENT);

    payload = make_payload(file);

    report("NULL section output",
           payload &&
           ueec_ir_section_create(
               &base, NULL, 0,
               &payload, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_payload_destroy(&payload);

    /* Section name validation. */

    check_named("Absent section name",
                &base, file,
                NULL, 0, UEEC_IR_OK);

    check_named("Empty section name",
                &base, file,
                "", 0, UEEC_IR_OK);

    check_named("Section name exceeds limit",
                &base, file,
                "A", UEEC_IR_MAX_SECTION_NAME + 1,
                UEEC_IR_LIMIT_EXCEEDED);

    check_named("Section name size overflow",
                &base, file,
                "A", SIZE_MAX,
                UEEC_IR_OVERFLOW);

    check_named("NULL name with length",
                &base, file,
                NULL, 1,
                UEEC_IR_INVALID_ARGUMENT);

    char maximum_name[UEEC_IR_MAX_SECTION_NAME];

    memset(maximum_name, 'A', sizeof(maximum_name));

    check_named("Maximum section name",
                &base, file,
                maximum_name, sizeof(maximum_name),
                UEEC_IR_OK);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
