#include "ir_validate.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-46s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "Validator test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static void check(
    const char *name,
    const ueec_ir_module *module,
    ueec_ir_status expected,
    ueec_ir_validation_entity entity,
    size_t index,
    uint64_t id
)
{
    ueec_ir_validation_result result = {0};

    ueec_ir_status status =
        ueec_ir_validate_module_sections(
            module, &result
        );

    report(name,
           status == expected &&
           result.status == expected &&
           result.entity == entity &&
           result.index == index &&
           result.id == id);
}

static ueec_ir_module *make_module(void)
{
    const ueec_ir_target target = {
        .isa = UEEC_IR_ISA_X86_64,
        .data_endian = UEEC_IR_ENDIAN_LITTLE
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 1024,
        .elf = {
            .elf_class = ELFCLASS64,
            .encoding = ELFDATA2LSB,
            .ident_version = EV_CURRENT,
            .object_type = ET_REL,
            .machine = EM_X86_64,
            .header_version = EV_CURRENT
        }
    };

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_module_create(
            &target, &source,
            "module.o", 8, &module
        ) == UEEC_IR_OK
    );

    return module;
}

static void add_section(
    ueec_ir_module *module,
    uint64_t id,
    uint64_t source_index,
    ueec_ir_section_kind kind,
    const char *name,
    size_t name_length
)
{
    const uint8_t bytes[] = {
        0x11, 0x22, 0x33, 0x44
    };

    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = source_index,
        .kind = kind,
        .alignment = 1
    };

    ueec_ir_payload_kind payload_kind =
        UEEC_IR_PAYLOAD_FILE;

    const uint8_t *data = NULL;
    size_t file_size = 0;
    uint64_t logical_size = 0;

    if (kind == UEEC_IR_SECTION_INACTIVE) {

        payload_kind = UEEC_IR_PAYLOAD_NONE;

    } else if (kind == UEEC_IR_SECTION_CODE) {

        data = bytes;
        file_size = sizeof(bytes);
        logical_size = sizeof(bytes);

    } else if (kind == UEEC_IR_SECTION_BSS) {

        payload_kind = UEEC_IR_PAYLOAD_ZERO_FILL;
        logical_size = 4096;
    }

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    require(
        ueec_ir_payload_create(
            payload_kind, data, file_size,
            logical_size, &payload
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_section_create(
            &desc, name, name_length,
            &payload, &section
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_section(
            module, &section
        ) == UEEC_IR_OK
    );
}

int main(void)
{
    check("NULL module rejected",
          NULL,
          UEEC_IR_INVALID_ARGUMENT,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    report("Optional diagnostic on invalid input",
           ueec_ir_validate_module_sections(
               NULL, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_module *module = make_module();

    check("Valid empty IR module",
          module,
          UEEC_IR_OK,
          UEEC_IR_VALIDATION_NONE,
          SIZE_MAX, 0);

    ueec_ir_validation_result result = {
        .status = UEEC_IR_INVALID_MODULE,
        .entity = UEEC_IR_VALIDATION_SECTION,
        .index = 9,
        .id = 99
    };

    report("Successful validation resets diagnostic",
           ueec_ir_validate_module_sections(
               module, &result
           ) == UEEC_IR_OK &&
           result.status == UEEC_IR_OK &&
           result.entity == UEEC_IR_VALIDATION_NONE &&
           result.index == SIZE_MAX &&
           result.id == 0);

    add_section(
        module, 1, 0,
        UEEC_IR_SECTION_INACTIVE,
        NULL, 0
    );

    add_section(
        module, 2, 1,
        UEEC_IR_SECTION_CODE,
        ".text", 5
    );

    add_section(
        module, 3, 2,
        UEEC_IR_SECTION_BSS,
        "", 0
    );

    const char counted_name[] = {
        'A', '\0', 'B'
    };

    add_section(
        module, 4, 3,
        UEEC_IR_SECTION_METADATA,
        counted_name, sizeof(counted_name)
    );

    check("Valid populated IR module",
          module,
          UEEC_IR_OK,
          UEEC_IR_VALIDATION_NONE,
          SIZE_MAX, 0);

    report("Optional diagnostic on valid input",
           ueec_ir_validate_module_sections(
               module, NULL
           ) == UEEC_IR_OK);

    /*
     * Test-only metadata fault injection.
     * The underlying objects are writable allocations.
     * All modified fields are restored immediately.
     */

    ueec_ir_target *target =
        (ueec_ir_target *)
        ueec_ir_module_target(module);

    ueec_ir_target saved_target = *target;

    target->isa = (ueec_ir_isa)999;

    check("Invalid target metadata detected",
          module,
          UEEC_IR_INVALID_TARGET,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    *target = saved_target;

    ueec_ir_source *source =
        (ueec_ir_source *)
        ueec_ir_module_source(module);

    ueec_ir_source saved_source = *source;

    source->format = UEEC_IR_SOURCE_UNKNOWN;

    check("Invalid source metadata detected",
          module,
          UEEC_IR_INVALID_SOURCE,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    *source = saved_source;

    target->data_endian = UEEC_IR_ENDIAN_BIG;

    check("Source target byte order mismatch",
          module,
          UEEC_IR_INVALID_TARGET,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    *target = saved_target;

    ueec_ir_name_view name =
        ueec_ir_module_source_name(module);

    char *name_bytes = (char *)name.data;

    name_bytes[name.length] = 'X';

    check("Invalid module name termination",
          module,
          UEEC_IR_INVALID_MODULE,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    name_bytes[name.length] = '\0';

    const ueec_ir_section *code_section =
        ueec_ir_module_section_at(module, 1);

    ueec_ir_section_desc *desc =
        (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(code_section);

    ueec_ir_section_desc saved = *desc;

    desc->id = 0;

    check("Invalid section identifier detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 0);

    *desc = saved;

    desc->id = 1;

    check("Duplicate section identifier detected",
          module,
          UEEC_IR_DUPLICATE_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 1);

    *desc = saved;

    desc->source_index = 0;

    check("Duplicate source section index detected",
          module,
          UEEC_IR_DUPLICATE_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *desc = saved;

    desc->kind = (ueec_ir_section_kind)999;

    check("Invalid section category detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *desc = saved;

    desc->alignment = 3;

    check("Invalid section alignment detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *desc = saved;

    desc->attributes = UINT32_C(0x80000000);

    check("Unknown section attributes detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *desc = saved;

    ueec_ir_section_desc *inactive =
        (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(
            ueec_ir_module_section_at(
                module, 0
            )
        );

    inactive->attributes = UEEC_IR_SECTION_ALLOC;

    check("Inactive section attributes detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          0, 1);

    inactive->attributes = 0;

    desc->kind = UEEC_IR_SECTION_BSS;

    check("Incompatible section payload detected",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *desc = saved;

    name = ueec_ir_section_get_name(code_section);
    name_bytes = (char *)name.data;

    name_bytes[name.length] = 'X';

    check("Invalid section name termination",
          module,
          UEEC_IR_INVALID_SECTION,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    name_bytes[name.length] = '\0';

    check("Restored module remains valid",
          module,
          UEEC_IR_OK,
          UEEC_IR_VALIDATION_NONE,
          SIZE_MAX, 0);

    ueec_ir_module_destroy(&module);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
