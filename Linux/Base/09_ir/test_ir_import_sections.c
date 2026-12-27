#include "ir_elf_import.h"

#include "elf_header.h"
#include "elf_section.h"
#include "elf_payload.h"
#include "elf_string.h"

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
        fprintf(stderr, "Importer test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static uint8_t *read_file(
    const char *path,
    size_t *size
)
{
    FILE *file = fopen(path, "rb");

    require(file != NULL);
    require(fseek(file, 0, SEEK_END) == 0);

    long length = ftell(file);

    require(length >= 0);
    require(
        (unsigned long)length <=
        UEEC_IR_MAX_ELF_INPUT_SIZE
    );

    require(fseek(file, 0, SEEK_SET) == 0);

    *size = (size_t)length;

    uint8_t *data = malloc(*size ? *size : 1);

    require(data != NULL);
    require(fread(data, 1, *size, file) == *size);
    require(!ferror(file));
    require(fclose(file) == 0);

    return data;
}

static bool compare_sections(
    const uint8_t *data,
    size_t size,
    const ueec_ir_module *module
)
{
    ueec_elf_section_table table;

    if (ueec_elf_get_section_table(
            data, size, &table
        ) != UEEC_ELF_OK)
        return false;

    if (table.count !=
        ueec_ir_module_section_count(module))
        return false;

    for (uint64_t i = 0; i < table.count; ++i) {

        ueec_elf_section raw;

        ueec_elf_payload raw_payload;

        ueec_elf_string_view raw_name = {0};

        if (ueec_elf_parse_section(
                data, size, i, &raw
            ) != UEEC_ELF_OK ||
            ueec_elf_get_section_payload(
                data, size, i, &raw_payload
            ) != UEEC_ELF_OK)
            return false;

        if (table.name_table_index != SHN_UNDEF &&
            ueec_elf_get_section_name(
                data, size, i, &raw_name
            ) != UEEC_ELF_OK)
            return false;

        const ueec_ir_section *section =
            ueec_ir_module_find_source_section(
                module, i
            );

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if (!desc ||
            desc->id != i + 1 ||
            desc->source_index != i ||
            desc->source_name_offset != raw.name ||
            desc->source_type != raw.type ||
            desc->source_flags != raw.flags ||
            desc->source_address != raw.address ||
            desc->source_file_offset != raw.offset ||
            desc->source_size != raw.size ||
            desc->source_link != raw.link ||
            desc->source_info != raw.info ||
            desc->alignment != raw.alignment ||
            desc->source_entry_size != raw.entry_size)
            return false;

        ueec_ir_name_view name =
            ueec_ir_section_get_name(section);

        if (name.length != raw_name.length)
            return false;

        if (raw_name.data) {

            if (!name.data ||
                name.data == raw_name.data ||
                memcmp(
                    name.data,
                    raw_name.data,
                    name.length
                ) != 0)
                return false;

        } else if (name.data) {

            return false;
        }

        ueec_ir_payload_view payload;

        if (ueec_ir_payload_get(
                ueec_ir_section_get_payload(section),
                &payload
            ) != UEEC_IR_OK)
            return false;

        if (payload.file_size != raw_payload.file_size ||
            payload.logical_size !=
                raw_payload.logical_size)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_NONE &&
            payload.kind != UEEC_IR_PAYLOAD_NONE)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_FILE &&
            payload.kind != UEEC_IR_PAYLOAD_FILE)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_ZERO_FILL &&
            payload.kind != UEEC_IR_PAYLOAD_ZERO_FILL)
            return false;

        if (payload.file_size != 0 &&
            (!payload.data ||
             payload.data == raw_payload.data ||
             memcmp(
                 payload.data,
                 raw_payload.data,
                 payload.file_size
             ) != 0))
            return false;
    }

    return true;
}

static bool test_profile(
    const char *path,
    ueec_ir_isa isa,
    uint8_t elf_class,
    uint8_t encoding
)
{
    size_t size;

    uint8_t *data = read_file(path, &size);

    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_sections(
            data, size,
            path, strlen(path),
            &module, &diagnostic
        );

    if (status != UEEC_IR_OK || !module) {

        fprintf(stderr,
                "Import error: status=%u ELF=%u "
                "phase=%u\n",
                (unsigned)status,
                (unsigned)diagnostic.elf_status,
                (unsigned)diagnostic.phase);

        free(data);
        ueec_ir_module_destroy(&module);

        return false;
    }

    ueec_elf_header raw_header;

    ueec_elf_section_table raw_table;

    require(
        ueec_elf_parse_header(
            data, size, &raw_header
        ) == UEEC_ELF_OK
    );

    require(
        ueec_elf_get_section_table(
            data, size, &raw_table
        ) == UEEC_ELF_OK
    );

    const ueec_ir_target *target =
        ueec_ir_module_target(module);

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    bool ok =
        diagnostic.status == UEEC_IR_OK &&
        diagnostic.phase == UEEC_IR_IMPORT_NONE &&
        target->isa == isa &&
        target->pointer_bits == 0 &&
        target->address_bits == 0 &&
        target->data_model == UEEC_IR_MODEL_UNKNOWN &&
        target->instruction_endian == UEEC_IR_ENDIAN_UNKNOWN &&
        source->file_size == size &&
        source->elf.elf_class == elf_class &&
        source->elf.encoding == encoding &&
        source->elf.machine == raw_header.machine &&
        source->elf.flags == raw_header.flags &&
        source->elf.object_type == raw_header.type &&
        source->elf.osabi == raw_header.ident.osabi &&
        source->elf.abi_version ==
            raw_header.ident.abi_version &&
        source->elf.section_table_offset ==
            raw_table.offset &&
        source->elf.section_count ==
            raw_table.count &&
        source->elf.section_name_table_index ==
            raw_table.name_table_index &&
        source->elf.section_entry_size ==
            raw_table.entry_size &&
        ueec_ir_module_symbol_count(module) == 0 &&
        ueec_ir_module_relocation_count(module) == 0 &&
        compare_sections(data, size, module);

    free(data);

    /*
     * The original ELF buffer no longer exists.
     * Validate the independently owned IR data.
     */

    ueec_ir_name_view name =
        ueec_ir_module_source_name(module);

    ok = ok &&
        name.data &&
        name.length == strlen(path) &&
        memcmp(name.data, path, name.length) == 0 &&
        ueec_ir_validate_elf_sections(
            module, NULL
        ) == UEEC_IR_OK;

    ueec_ir_module_destroy(&module);

    return ok;
}

static void check_failure(
    const char *name,
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t name_length,
    ueec_ir_status expected,
    ueec_elf_status expected_elf,
    ueec_ir_import_phase phase,
    uint64_t section_index
)
{
    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_sections(
            data, size,
            source_name, name_length,
            &module, &diagnostic
        );

    report(name,
           status == expected &&
           module == NULL &&
           diagnostic.status == expected &&
           diagnostic.elf_status == expected_elf &&
           diagnostic.phase == phase &&
           diagnostic.source_section_index ==
               section_index);

    ueec_ir_module_destroy(&module);
}

int main(void)
{
    const struct {
        const char *name;
        ueec_ir_isa isa;
        uint8_t elf_class;
        uint8_t encoding;
    } profiles[] = {
        {"x86_64", UEEC_IR_ISA_X86_64,
         ELFCLASS64, ELFDATA2LSB},

        {"i386", UEEC_IR_ISA_X86_32,
         ELFCLASS32, ELFDATA2LSB},

        {"x32", UEEC_IR_ISA_X86_64,
         ELFCLASS32, ELFDATA2LSB},

        {"aarch64", UEEC_IR_ISA_AARCH64,
         ELFCLASS64, ELFDATA2LSB},

        {"aarch64_be", UEEC_IR_ISA_AARCH64,
         ELFCLASS64, ELFDATA2MSB},

        {"armv7", UEEC_IR_ISA_ARM_32,
         ELFCLASS32, ELFDATA2LSB},

        {"rv64", UEEC_IR_ISA_RISCV64,
         ELFCLASS64, ELFDATA2LSB},

        {"rv32", UEEC_IR_ISA_RISCV32,
         ELFCLASS32, ELFDATA2LSB}
    };

    for (size_t i = 0; i < 8; ++i) {

        char path[256];
        char label[80];

        snprintf(
            path, sizeof(path),
            "../07_multi_architecture/storage.%s.o",
            profiles[i].name
        );

        snprintf(
            label, sizeof(label),
            "Section import: %s",
            profiles[i].name
        );

        report(
            label,
            test_profile(
                path,
                profiles[i].isa,
                profiles[i].elf_class,
                profiles[i].encoding
            )
        );
    }

    size_t size;

    uint8_t *data = read_file(
        "../07_multi_architecture/storage.x86_64.o",
        &size
    );

    require(size >= 64);

    uint8_t header[64];

    memcpy(header, data, sizeof(header));

    memset(header + 40, 0, 8);
    memset(header + 60, 0, 4);

    ueec_ir_module *module = NULL;

    report("Sectionless ELF object imported",
           ueec_ir_import_elf_sections(
               header, sizeof(header),
               NULL, 0, &module, NULL
           ) == UEEC_IR_OK &&
           ueec_ir_module_section_count(module) == 0);

    check_failure(
        "Truncated ELF identification",
        data, 15, NULL, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_TRUNCATED,
        UEEC_IR_IMPORT_HEADER,
        UINT64_MAX
    );

    uint8_t saved = data[0];

    data[0] = 0;

    check_failure(
        "Invalid ELF magic",
        data, size, NULL, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_MAGIC,
        UEEC_IR_IMPORT_HEADER,
        UINT64_MAX
    );

    data[0] = saved;

    saved = data[EI_CLASS];
    data[EI_CLASS] = 0;

    check_failure(
        "Invalid ELF class",
        data, size, NULL, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_CLASS,
        UEEC_IR_IMPORT_HEADER,
        UINT64_MAX
    );

    data[EI_CLASS] = saved;

    check_failure(
        "Truncated source section table",
        data, 64, NULL, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_SECTION_TABLE,
        UEEC_IR_IMPORT_SECTION_TABLE,
        UINT64_MAX
    );

    size_t executable_size;

    uint8_t *executable = read_file(
        "../06_multiple_objects/modules.reference.elf",
        &executable_size
    );

    check_failure(
        "ET_EXEC source unsupported",
        executable, executable_size, NULL, 0,
        UEEC_IR_UNSUPPORTED_SOURCE,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_HEADER,
        UINT64_MAX
    );

    free(executable);

    check_failure(
        "NULL input rejected",
        NULL, 0, NULL, 0,
        UEEC_IR_INVALID_ARGUMENT,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_INPUT,
        UINT64_MAX
    );

    report("NULL output slot rejected",
           ueec_ir_import_elf_sections(
               data, size, NULL, 0,
               NULL, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_module *original = module;

    report("Occupied output slot preserved",
           original &&
           ueec_ir_import_elf_sections(
               data, size, NULL, 0,
               &module, NULL
           ) == UEEC_IR_INVALID_ARGUMENT &&
           module == original);

    ueec_ir_module_destroy(&module);

    check_failure(
        "ELF input size limit",
        data,
        (size_t)UEEC_IR_MAX_ELF_INPUT_SIZE + 1,
        NULL, 0,
        UEEC_IR_LIMIT_EXCEEDED,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_INPUT,
        UINT64_MAX
    );

    check_failure(
        "NULL source name with length",
        data, size, NULL, 1,
        UEEC_IR_INVALID_ARGUMENT,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_INPUT,
        UINT64_MAX
    );

    check_failure(
        "Source name length overflow",
        data, size, "A", SIZE_MAX,
        UEEC_IR_OVERFLOW,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_INPUT,
        UINT64_MAX
    );

    check_failure(
        "Source name exceeds limit",
        data, size,
        "A", UEEC_IR_MAX_SOURCE_NAME + 1,
        UEEC_IR_LIMIT_EXCEEDED,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_INPUT,
        UINT64_MAX
    );

    ueec_elf_section_table table;

    require(
        ueec_elf_get_section_table(
            data, size, &table
        ) == UEEC_ELF_OK
    );

    require(table.count > 1);

    size_t section_position =
        (size_t)table.offset + table.entry_size;

    /*
     * ELF64 little-endian sh_flags.
     * Set SHF_COMPRESSED in section header 1.
     */

    saved = data[section_position + 9];

    data[section_position + 9] |= 0x08;

    check_failure(
        "Compressed source section unsupported",
        data, size, NULL, 0,
        UEEC_IR_UNSUPPORTED_SOURCE,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION,
        UEEC_IR_IMPORT_SECTION,
        1
    );

    data[section_position + 9] = saved;

    uint8_t original_name[4];

    memcpy(
        original_name,
        data + section_position,
        sizeof(original_name)
    );

    memset(data + section_position, 0xFF, 4);

    check_failure(
        "Invalid source section name offset",
        data, size, NULL, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_STRING_OFFSET,
        UEEC_IR_IMPORT_SECTION,
        1
    );

    memcpy(
        data + section_position,
        original_name,
        sizeof(original_name)
    );

    free(data);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
