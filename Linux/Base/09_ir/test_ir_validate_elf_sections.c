#include "ir_elf_validate.h"

#include <elf.h>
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

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "ELF validation test setup failed\n");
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
        ueec_ir_validate_elf_sections(
            module, &result
        );

    report(name,
           status == expected &&
           result.status == expected &&
           result.entity == entity &&
           result.index == index &&
           result.id == id);
}

static void check_valid(
    const char *name,
    const ueec_ir_module *module
)
{
    check(name, module,
          UEEC_IR_OK,
          UEEC_IR_VALIDATION_NONE,
          SIZE_MAX, 0);
}

static void check_module(
    const char *name,
    const ueec_ir_module *module
)
{
    check(name, module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);
}

static void check_section(
    const char *name,
    const ueec_ir_module *module,
    size_t index,
    uint64_t id
)
{
    check(name, module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_SECTION,
          index, id);
}

static void add_section(
    ueec_ir_module *module,
    uint64_t id,
    uint64_t source_index,
    uint32_t source_type,
    uint64_t source_flags,
    uint64_t source_offset,
    uint64_t source_size,
    uint32_t source_name_offset,
    const char *name,
    const uint8_t *data
)
{
    ueec_ir_section_desc desc = {
        .id = id,
        .source_index = source_index,

        .kind = ueec_ir_elf_section_kind(
            source_type, source_flags
        ),

        .attributes = ueec_ir_elf_section_attributes(
            source_type, source_flags
        ),

        .alignment = 1,

        .source_type = source_type,
        .source_flags = source_flags,
        .source_file_offset = source_offset,
        .source_size = source_size,
        .source_name_offset = source_name_offset
    };

    ueec_ir_payload_kind kind =
        UEEC_IR_PAYLOAD_FILE;

    size_t file_size = (size_t)source_size;
    uint64_t logical_size = source_size;

    if (source_type == SHT_NULL) {

        kind = UEEC_IR_PAYLOAD_NONE;
        file_size = 0;
        logical_size = 0;

    } else if (source_type == SHT_NOBITS) {

        kind = UEEC_IR_PAYLOAD_ZERO_FILL;
        file_size = 0;
    }

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    require(
        ueec_ir_payload_create(
            kind, data, file_size,
            logical_size, &payload
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_section_create(
            &desc,
            name,
            name ? strlen(name) : 0,
            &payload, &section
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_section(
            module, &section
        ) == UEEC_IR_OK
    );
}

static ueec_ir_module *make_module(
    uint8_t elf_class,
    uint8_t encoding,
    bool with_sections,
    bool named
)
{
    const ueec_ir_target target = {
        .data_endian =
            encoding == ELFDATA2LSB
            ? UEEC_IR_ENDIAN_LITTLE
            : UEEC_IR_ENDIAN_BIG
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 512,

        .elf = {
            .elf_class = elf_class,
            .encoding = encoding,
            .ident_version = EV_CURRENT,

            .object_type = ET_REL,

            .machine =
                elf_class == ELFCLASS32
                ? EM_386
                : encoding == ELFDATA2MSB
                    ? EM_AARCH64 : EM_X86_64,

            .header_version = EV_CURRENT,

            .section_table_offset =
                with_sections ? 256 : 0,

            .section_count =
                with_sections ? 4 : 0,

            .section_name_table_index =
                with_sections && named ? 3 : 0,

            .section_entry_size =
                with_sections
                ? (elf_class == ELFCLASS64 ? 64 : 40)
                : 0
        }
    };

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_module_create(
            &target, &source,
            "elf.o", 5, &module
        ) == UEEC_IR_OK
    );

    if (!with_sections)
        return module;

    const uint8_t code[] = {
        0x11, 0x22, 0x33, 0x44
    };

    const uint8_t strings[] =
        "\0.text\0.bss\0.shstrtab\0";

    add_section(
        module, 1, 0,
        SHT_NULL, 0,
        0, 0, 0,
        named ? "" : NULL,
        NULL
    );

    add_section(
        module, 2, 1,
        SHT_PROGBITS,
        SHF_ALLOC | SHF_EXECINSTR,
        64, sizeof(code),
        named ? 1 : 0,
        named ? ".text" : NULL,
        code
    );

    add_section(
        module, 3, 2,
        SHT_NOBITS,
        SHF_ALLOC | SHF_WRITE,
        65536, 4096,
        named ? 7 : 0,
        named ? ".bss" : NULL,
        NULL
    );

    add_section(
        module, 4, 3,
        SHT_STRTAB, 0,
        80, sizeof(strings),
        named ? 12 : 0,
        named ? ".shstrtab" : NULL,
        strings
    );

    return module;
}

/* Test-only metadata fault injection. */

static ueec_ir_section_desc *mutable_section(
    ueec_ir_module *module,
    uint64_t id
)
{
    return (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(
                module, id
            )
        );
}

int main(void)
{
    ueec_ir_module *module = make_module(
        ELFCLASS64, ELFDATA2LSB, true, true
    );

    check_valid("Valid ELF64 little-endian metadata",
                module);

    ueec_ir_module *elf32 = make_module(
        ELFCLASS32, ELFDATA2LSB, true, true
    );

    check_valid("Valid ELF32 little-endian metadata",
                elf32);

    ueec_ir_module *big = make_module(
        ELFCLASS64, ELFDATA2MSB, true, true
    );

    check_valid("Valid ELF64 big-endian metadata",
                big);

    ueec_ir_module *empty = make_module(
        ELFCLASS64, ELFDATA2LSB, false, false
    );

    check_valid("Valid absent section table",
                empty);

    ueec_ir_module *unnamed = make_module(
        ELFCLASS64, ELFDATA2LSB, true, false
    );

    check_valid("Valid absent section name table",
                unnamed);

    check("NULL module rejected",
          NULL,
          UEEC_IR_INVALID_ARGUMENT,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    ueec_ir_source *source =
        (ueec_ir_source *)
        ueec_ir_module_source(module);

    ueec_ir_source saved_source = *source;

    source->file_size = 63;

    check_module("Truncated source ELF header",
                 module);

    *source = saved_source;

    source->elf.section_count = 3;

    check_module("Source section count mismatch",
                 module);

    *source = saved_source;

    source->elf.section_entry_size = 40;

    check_module("Invalid section header entry size",
                 module);

    *source = saved_source;

    source->elf.section_table_offset = 63;

    check_module("Section table overlaps ELF header",
                 module);

    *source = saved_source;

    source->elf.section_table_offset = 257;

    check_module("Section table exceeds source file",
                 module);

    *source = saved_source;

    source->elf.section_name_table_index = 4;

    check_module("Invalid section name table index",
                 module);

    *source = saved_source;

    ueec_ir_section_desc *code =
        mutable_section(module, 2);

    ueec_ir_section_desc saved_code = *code;

    code->source_index = 99;

    check_section("Source section index out of range",
                  module, 1, 2);

    *code = saved_code;

    ueec_ir_section_desc *inactive =
        mutable_section(module, 1);

    ueec_ir_section_desc saved_inactive =
        *inactive;

    inactive->source_type = SHT_PROGBITS;

    check_section("Invalid source null section type",
                  module, 0, 1);

    *inactive = saved_inactive;

    code->source_flags = SHF_ALLOC;

    check_section("Source flags mismatch",
                  module, 1, 2);

    *code = saved_code;

    code->kind = UEEC_IR_SECTION_DATA;

    check_section("Normalized section category mismatch",
                  module, 1, 2);

    *code = saved_code;

    code->source_flags |= SHF_COMPRESSED;

    check("Compressed section unsupported",
          module,
          UEEC_IR_UNSUPPORTED_SOURCE,
          UEEC_IR_VALIDATION_SECTION,
          1, 2);

    *code = saved_code;

    code->source_file_offset = 513;

    check_section("Source payload offset beyond file",
                  module, 1, 2);

    *code = saved_code;

    code->source_size = 5;

    check_section("Source payload size mismatch",
                  module, 1, 2);

    *code = saved_code;

    ueec_ir_section_desc *bss =
        mutable_section(module, 3);

    ueec_ir_section_desc saved_bss = *bss;

    bss->source_file_offset = UINT64_MAX;

    check_valid("NOBITS does not consume source file bytes",
                module);

    *bss = saved_bss;

    bss->source_size = 8192;

    check_section("NOBITS logical size mismatch",
                  module, 2, 3);

    *bss = saved_bss;

    code->source_name_offset = 99;

    check_section("Source section name offset out of range",
                  module, 1, 2);

    *code = saved_code;

    code->source_name_offset = 7;

    check_section("Imported section name mismatch",
                  module, 1, 2);

    *code = saved_code;

    ueec_ir_section_desc *strings =
        mutable_section(module, 4);

    ueec_ir_section_desc saved_strings =
        *strings;

    strings->source_type = SHT_PROGBITS;

    check_module("Invalid section name table type",
                 module);

    *strings = saved_strings;

    ueec_ir_payload_view view;

    require(
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(
                ueec_ir_module_find_section(
                    module, 4
                )
            ),
            &view
        ) == UEEC_IR_OK
    );

    uint8_t *bytes = (uint8_t *)view.data;

    bytes[0] = 1;

    check_module("Malformed section name string table",
                 module);

    bytes[0] = 0;

    ueec_ir_section_desc *code32 =
        mutable_section(elf32, 2);

    ueec_ir_section_desc saved_code32 =
        *code32;

    code32->source_address = UINT64_MAX;

    check_section("ELF32 metadata width overflow",
                  elf32, 1, 2);

    *code32 = saved_code32;

    ueec_ir_section_desc *unnamed_code =
        mutable_section(unnamed, 2);

    unnamed_code->source_name_offset = 1;

    check_section("Name offset without name table",
                  unnamed, 1, 2);

    unnamed_code->source_name_offset = 0;

    check_valid("Restored ELF metadata remains valid",
                module);

    ueec_ir_module_destroy(&unnamed);
    ueec_ir_module_destroy(&empty);
    ueec_ir_module_destroy(&big);
    ueec_ir_module_destroy(&elf32);
    ueec_ir_module_destroy(&module);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
