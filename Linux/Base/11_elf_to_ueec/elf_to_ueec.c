#include "ir_elf_import.h"
#include "ir_validate.h"
#include "ueec_writer.h"
#include "ueec_layout.h"
#include "ueec_elf_plan.h"
#include "ueec_elf_plan.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TARGET_MACHINE_TYPE_CPU = 0,
    TARGET_MACHINE_X86_64 = 10,
    TARGET_SYSTEM_TYPE_GENERAL_OS = 2,
    TARGET_SYSTEM_LINUX = 2
};

static uint8_t *read_file(
    const char *path,
    size_t *size
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return NULL;

    uint8_t *data = NULL;

    if (fseek(file, 0, SEEK_END) != 0)
        goto done;

    long length = ftell(file);

    if (length <= 0 ||
        (uintmax_t)length > UEEC_IR_MAX_ELF_INPUT_SIZE)
        goto done;

    if (fseek(file, 0, SEEK_SET) != 0)
        goto done;

    data = malloc((size_t)length);

    if (!data)
        goto done;

    if (fread(data, 1, (size_t)length, file)
        != (size_t)length) {

        free(data);
        data = NULL;
        goto done;
    }

    *size = (size_t)length;

done:

    if (fclose(file) != 0) {
        free(data);
        data = NULL;
    }

    return data;
}

static bool write_file(
    const char *path,
    const uint8_t *data,
    size_t size
)
{
    /* Never overwrite an existing file. */

    FILE *file = fopen(path, "wbx");

    if (!file)
        return false;

    bool ok = fwrite(data, 1, size, file) == size;

    if (fclose(file) != 0)
        ok = false;

    if (!ok)
        remove(path);

    return ok;
}

static bool name_equals(
    ueec_ir_name_view name,
    const char *expected
)
{
    size_t length = strlen(expected);

    return name.data &&
           name.length == length &&
           memcmp(name.data, expected, length) == 0;
}

static bool supported_target(
    const ueec_ir_module *module
)
{
    const ueec_ir_target *target =
        ueec_ir_module_target(module);

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    return target &&
           source &&
           source->format == UEEC_IR_SOURCE_ELF &&
           source->elf.object_type == ET_REL &&
           source->elf.machine == EM_X86_64 &&
           source->elf.elf_class == ELFCLASS64 &&
           source->elf.encoding == ELFDATA2LSB &&
           source->elf.osabi == ELFOSABI_SYSV &&
           source->elf.abi_version == 0 &&
           source->elf.flags == 0 &&
           target->isa == UEEC_IR_ISA_X86_64 &&
           target->data_endian == UEEC_IR_ENDIAN_LITTLE;
}

static const ueec_ir_section *find_code(
    const ueec_ir_module *module
)
{
    const ueec_ir_section *code = NULL;

    for (size_t i = 0;
         i < ueec_ir_module_section_count(module);
         ++i) {

        const ueec_ir_section *section =
            ueec_ir_module_section_at(module, i);

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if (!(desc->attributes & UEEC_IR_SECTION_ALLOC) ||
            desc->source_size == 0 ||
            desc->kind != UEEC_IR_SECTION_CODE)
            continue;

        if (!name_equals(
                ueec_ir_section_get_name(section),
                ".text"
            ) ||
            code != NULL)
            return NULL;

        code = section;
    }

    return code;
}

static bool valid_entry(
    const ueec_ir_module *module,
    const ueec_ir_section *code
)
{
    const ueec_ir_section_desc *section =
        ueec_ir_section_get_desc(code);

    unsigned entries = 0;

    for (size_t i = 0;
         i < ueec_ir_module_symbol_count(module);
         ++i) {

        const ueec_ir_symbol *symbol =
            ueec_ir_module_symbol_at(module, i);

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(symbol);

        if (!name_equals(
                ueec_ir_symbol_get_name(symbol),
                "_start"
            ))
            continue;

        if (desc->state != UEEC_IR_SYMBOL_SECTION_RELATIVE ||
            desc->binding != UEEC_IR_SYMBOL_BIND_GLOBAL ||
            desc->type != UEEC_IR_SYMBOL_TYPE_FUNC ||
            desc->section_id != section->id ||
            desc->value != 0 ||
            desc->size == 0 ||
            desc->size > section->source_size)
            return false;

        ++entries;
    }

    return entries == 1;
}

static bool convert(
    const ueec_ir_module *module,
    const char *package_name,
    const char *output_path,
    bool library,
    char *const *export_names,
    size_t export_count,
    const ueec_elf_import_policy *imports
)
{
    if (!supported_target(module)) {
        fprintf(stderr, "Unsupported ELF target\n");
        return false;
    }

    const ueec_ir_section *code = find_code(module);

    if (!code || (!library && !valid_entry(module, code))) {
        fprintf(stderr, "Invalid CODE or _start entry\n");
        return false;
    }

    size_t name_size = strlen(package_name);

    if (name_size == 0 || name_size > UINT8_MAX) {
        fprintf(stderr, "Invalid package name\n");
        return false;
    }

    ueec_elf_plan section_plan = {0};

    if (!ueec_elf_plan_build(
            module, code, imports, &section_plan
        )) {

        fprintf(stderr,
                "Unsupported sections or relocations\n");

        return false;
    }

    if (library &&
        !ueec_elf_plan_add_exports(
            module,
            &section_plan,
            export_names,
            export_count
        )) {

        fprintf(stderr, "Invalid export selection\n");

        ueec_elf_plan_destroy(&section_plan);

        return false;
    }

    bool ok = false;
    uint8_t *output = NULL;

    size_t mapping_count =
        section_plan.section_count - 1;

    ueec_container_layout layout;

    if (ueec_calculate_layout(
            UEEC_FORMAT_16,
            1,
            mapping_count,
            section_plan.section_count,
            1,
            name_size,
            &layout
        ) != UEEC_WIRE_OK) {

        fprintf(stderr, "Layout calculation failed\n");
        goto done;
    }

    section_plan.sections[0].header.type =
        UEEC_SECTION_HEADER;

    section_plan.sections[0].header.section_size =
        layout.metadata_size;

    section_plan.sections[0].header.data_size =
        layout.metadata_size;

    ueec_package_hdr package = {
        .user_mode = 1,
        .program = !library,
        .library = library,
        .machine_type = TARGET_MACHINE_TYPE_CPU,
        .machine = TARGET_MACHINE_X86_64,
        .system_type = TARGET_SYSTEM_TYPE_GENERAL_OS,
        .system = TARGET_SYSTEM_LINUX,
        .section_count = (uint8_t)mapping_count
    };

    ueec_package_info mappings[
        UEEC_PLAN_MAX_SECTIONS - 1
    ];

    for (size_t i = 0; i < mapping_count; ++i) {

        mappings[i] = (ueec_package_info) {
            .package = 0,
            .section = (uint32_t)(i + 1)
        };
    }

    uint8_t name_length = (uint8_t)name_size;
    uint16_t name_index = 0;

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = UEEC_ENDIAN_LITTLE,
            .format = UEEC_FORMAT_16,
            .packages = 1,
            .names = 1
        },

        .packages = &package,
        .package_count = 1,

        .mappings = mappings,
        .mapping_count = mapping_count,

        .sections = section_plan.sections,
        .section_count = section_plan.section_count,

        .name_lengths = &name_length,
        .name_count = 1,

        .name_indexes = &name_index,
        .name_index_count = 1,

        .name_data = (const uint8_t *)package_name,
        .name_data_size = name_size
    };

    ueec_writer_plan writer_plan;

    if (ueec_prepare_container(
            &input, &writer_plan
        ) != UEEC_WIRE_OK) {

        fprintf(stderr, "Writer preparation failed\n");
        goto done;
    }

    output = malloc(writer_plan.file_size);

    if (!output)
        goto done;

    size_t written = 0;

    if (ueec_write_container(
            &input,
            output,
            writer_plan.file_size,
            &written
        ) != UEEC_WIRE_OK ||
        written != writer_plan.file_size ||
        !write_file(output_path, output, written)) {

        fprintf(stderr, "Container output failed\n");
        goto done;
    }

    printf("Packages:       1\n");
    printf("Sections:       %zu\n", section_plan.section_count);
    printf("Relocations:    %zu\n", section_plan.relocation_count);
    if (section_plan.import_count)
        printf("Imports:        %zu\n",
               section_plan.import_count);

    printf("Metadata bytes: %zu\n", layout.metadata_size);

    printf("CODE bytes:     %zu\n",
           section_plan.sections[1].payload_size);

    printf("UEEC bytes:     %zu\n", written);
    printf("Output:         %s\n", output_path);
    printf("Conversion: PASS\n");

    ok = true;

done:

    free(output);

    ueec_elf_plan_destroy(&section_plan);

    return ok;
}

int main(int argc, char *argv[])
{
    bool library =
        argc > 2 &&
        strcmp(argv[2], "--library") == 0;

    bool import_mode =
        argc > 2 &&
        strcmp(argv[2], "--import") == 0;

    if (argc < 2 ||
        strcmp(argv[1], "--linux-x86_64") != 0 ||
        (library && argc < 7) ||
        (import_mode && argc < 8) ||
        (!library && !import_mode && argc != 5)) {

        fprintf(stderr,
                "Usage:\n"
                "  %s --linux-x86_64 "
                "input.o output.ueec package-name\n"
                "  %s --linux-x86_64 --library "
                "input.o output.ueec package-name "
                "export-name...\n"
                "  %s --linux-x86_64 --import library-name "
                "input.o output.ueec package-name "
                "import-name...\n",
                argv[0], argv[0], argv[0]);

        return EXIT_FAILURE;
    }

    int argument =
        library ? 3 : import_mode ? 4 : 2;

    const char *source_path = argv[argument];
    const char *output_path = argv[argument + 1];
    const char *package_name = argv[argument + 2];

    char *const *export_names =
        library ? argv + 6 : NULL;

    size_t export_count =
        library ? (size_t)(argc - 6) : 0;

    ueec_elf_import_policy policy = {
        .library = import_mode ? argv[3] : NULL,
        .names = import_mode ? argv + 7 : NULL,
        .count = import_mode ? (size_t)(argc - 7) : 0
    };

    size_t size = 0;

    uint8_t *data = read_file(source_path, &size);

    if (!data) {
        fprintf(stderr, "Cannot read input file\n");
        return EXIT_FAILURE;
    }

    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            source_path, strlen(source_path),
            &module, &diagnostic
        );

    free(data);

    if (status != UEEC_IR_OK) {
        fprintf(stderr,
                "ELF import failed: %d\n",
                (int)status);

        ueec_ir_module_destroy(&module);

        return EXIT_FAILURE;
    }

    bool ok =
        ueec_ir_validate_module(module, NULL)
            == UEEC_IR_OK &&
        convert(
            module,
            package_name,
            output_path,
            library,
            export_names,
            export_count,
            import_mode ? &policy : NULL
        );

    ueec_ir_module_destroy(&module);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
