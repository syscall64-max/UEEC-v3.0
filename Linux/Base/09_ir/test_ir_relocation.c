#include "ir_relocation.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-44s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void check(
    const char *name,
    const ueec_ir_relocation_desc *desc,
    ueec_ir_status expected
)
{
    ueec_ir_relocation *relocation = NULL;

    ueec_ir_status status =
        ueec_ir_relocation_create(
            desc, &relocation
        );

    bool ok = status == expected;

    if (expected == UEEC_IR_OK)
        ok = ok && relocation != NULL;
    else
        ok = ok && relocation == NULL;

    report(name, ok);

    ueec_ir_relocation_destroy(&relocation);
}

int main(void)
{
    const ueec_ir_relocation_desc base = {
        .id = 1,

        .table_section_id = 4,
        .source_table_index = 3,
        .source_index = 0,

        .target_section_id = 2,
        .source_target_section_index = 1,

        .symbol_table_section_id = 6,
        .source_symbol_table_index = 5,

        .symbol_id = 7,
        .source_symbol_index = 3,

        .offset = 15,

        .source_namespace = {
            .format = UEEC_IR_SOURCE_ELF,
            .machine = EM_X86_64,
            .object_class = ELFCLASS64,
            .encoding = ELFDATA2LSB
        },

        .type = R_X86_64_PLT32,

        .field_size = 0,

        .addend_kind =
            UEEC_IR_RELOC_ADDEND_EXPLICIT,

        .addend = -4,

        .source_info =
            (UINT64_C(3) << 32) |
            R_X86_64_PLT32
    };

    ueec_ir_relocation_desc desc = base;

    check("RELA negative addend",
          &desc, UEEC_IR_OK);

    desc.addend_kind =
        UEEC_IR_RELOC_ADDEND_IMPLICIT;

    desc.addend = 0;

    check("REL unresolved implicit addend",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.addend = 0;

    check("RELA explicit zero addend",
          &desc, UEEC_IR_OK);

    desc.addend = INT64_MIN;

    check("Minimum signed addend",
          &desc, UEEC_IR_OK);

    desc.addend = INT64_MAX;

    check("Maximum signed addend",
          &desc, UEEC_IR_OK);

    desc = base;

    check("Unknown relocation field size",
          &desc, UEEC_IR_OK);

    desc.field_size = 4;

    check("Four-byte field representation",
          &desc, UEEC_IR_OK);

    desc.field_size = 8;

    check("Eight-byte field representation",
          &desc, UEEC_IR_OK);

    desc.field_size = 16;

    check("Larger field representation",
          &desc, UEEC_IR_OK);

    desc.offset = UINT64_MAX - 3;
    desc.field_size = 4;

    check("Exact field offset boundary",
          &desc, UEEC_IR_OK);

    desc.offset = UINT64_MAX - 2;

    check("Relocation field offset overflow",
          &desc, UEEC_IR_OVERFLOW);

    desc.offset = UINT64_MAX;
    desc.field_size = 0;

    check("Unknown field at maximum offset",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.source_index = 0;

    check("Source relocation index zero",
          &desc, UEEC_IR_OK);

    desc.type = 0;
    desc.source_info = UINT64_C(3) << 32;

    check("Relocation type zero",
          &desc, UEEC_IR_OK);

    desc.source_namespace.machine = UINT16_MAX;
    desc.type = UINT32_MAX;
    desc.source_info =
        (UINT64_C(3) << 32) | UINT32_MAX;

    check("Unknown machine and relocation type",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.source_namespace.machine = EM_386;
    desc.source_namespace.object_class = ELFCLASS32;
    desc.type = R_386_PC32;
    desc.source_info =
        (UINT64_C(3) << 8) | R_386_PC32;
    desc.addend_kind =
        UEEC_IR_RELOC_ADDEND_IMPLICIT;
    desc.addend = 0;

    check("ELF32 little-endian namespace",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.source_namespace.machine = EM_AARCH64;
    desc.source_namespace.encoding = ELFDATA2MSB;

    check("ELF64 big-endian namespace",
          &desc, UEEC_IR_OK);

    desc.source_namespace.machine = EM_ARM;
    desc.source_namespace.object_class = ELFCLASS32;
    desc.type = 1;
    desc.source_info = (UINT64_C(3) << 8) | 1;

    check("ELF32 big-endian namespace",
          &desc, UEEC_IR_OK);

    /* Identifier validation. */

    desc = base;
    desc.id = 0;

    check("Zero relocation identifier",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.table_section_id = 0;

    check("Zero relocation table identifier",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.target_section_id = 0;

    check("Zero target section identifier",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.symbol_table_section_id = 0;

    check("Zero symbol table identifier",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.symbol_id = 0;

    check("Zero referenced symbol identifier",
          &desc, UEEC_IR_INVALID_RELOCATION);

    /* Addend and source validation. */

    desc = base;
    desc.addend_kind =
        (ueec_ir_relocation_addend_kind)999;

    check("Invalid addend representation",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.addend_kind =
        UEEC_IR_RELOC_ADDEND_IMPLICIT;

    check("Nonzero unresolved implicit addend",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.source_namespace.format =
        UEEC_IR_SOURCE_UNKNOWN;

    check("Unknown source format",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc.source_namespace.format =
        (ueec_ir_source_format)999;

    check("Invalid source format",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc.source_namespace.format =
        UEEC_IR_SOURCE_COFF;

    check("COFF namespace unsupported",
          &desc, UEEC_IR_UNSUPPORTED_SOURCE);

    desc.source_namespace.format =
        UEEC_IR_SOURCE_PE;

    check("PE namespace unsupported",
          &desc, UEEC_IR_UNSUPPORTED_SOURCE);

    desc = base;
    desc.source_namespace.object_class = 0;

    check("Invalid source object class",
          &desc, UEEC_IR_INVALID_RELOCATION);

    desc = base;
    desc.source_namespace.encoding = 0;

    check("Invalid source byte order",
          &desc, UEEC_IR_INVALID_RELOCATION);

    check("NULL relocation descriptor",
          NULL, UEEC_IR_INVALID_ARGUMENT);

    report("NULL output rejected",
           ueec_ir_relocation_create(&base, NULL)
               == UEEC_IR_INVALID_ARGUMENT);

    /* Memory ownership. */

    desc = base;

    ueec_ir_relocation *relocation = NULL;

    ueec_ir_status status =
        ueec_ir_relocation_create(
            &desc, &relocation
        );

    report("Create owned relocation",
           status == UEEC_IR_OK &&
           relocation != NULL);

    if (!relocation)
        return 1;

    desc.id = 999;
    desc.offset = 999;
    desc.addend = 999;

    const ueec_ir_relocation_desc *stored =
        ueec_ir_relocation_get_desc(relocation);

    report("Independent descriptor copy",
           stored &&
           stored->id == 1 &&
           stored->offset == 15 &&
           stored->addend == -4);

    report("Source metadata preservation",
           stored->source_info == base.source_info &&
           stored->source_table_index == 3 &&
           stored->source_target_section_index == 1 &&
           stored->source_symbol_table_index == 5 &&
           stored->source_symbol_index == 3 &&
           stored->source_namespace.machine == EM_X86_64);

    ueec_ir_relocation *original = relocation;

    report("Occupied output rejected",
           ueec_ir_relocation_create(
               &base, &relocation
           ) == UEEC_IR_INVALID_ARGUMENT &&
           relocation == original);

    report("NULL relocation getter",
           ueec_ir_relocation_get_desc(NULL) == NULL);

    ueec_ir_relocation_destroy(&relocation);

    report("Destroy clears relocation pointer",
           relocation == NULL);

    ueec_ir_relocation_destroy(&relocation);
    ueec_ir_relocation_destroy(NULL);

    report("Repeated relocation destruction",
           relocation == NULL);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
