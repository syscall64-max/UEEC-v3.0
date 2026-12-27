#include "ir_elf_import.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
        (unsigned long)length >
            UEEC_IR_MAX_ELF_INPUT_SIZE ||
        fseek(file, 0, SEEK_SET) != 0) {

        fclose(file);
        return NULL;
    }

    *size = (size_t)length;

    uint8_t *data = malloc(*size ? *size : 1);

    if (!data) {
        fclose(file);
        return NULL;
    }

    bool ok =
        fread(data, 1, *size, file) == *size &&
        !ferror(file);

    if (fclose(file) != 0)
        ok = false;

    if (!ok) {
        free(data);
        return NULL;
    }

    return data;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {

        fprintf(stderr, "Usage: %s <elf-object>\n",
                argv[0]);

        return EXIT_FAILURE;
    }

    size_t size;

    uint8_t *data = read_file(argv[1], &size);

    if (!data)
        return EXIT_FAILURE;

    ueec_ir_module *module = NULL;
    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            argv[1], strlen(argv[1]),
            &module, &diagnostic
        );

    free(data);

    if (status != UEEC_IR_OK || !module) {

        fprintf(stderr,
                "Import failed: status=%u phase=%u\n",
                (unsigned)status,
                (unsigned)diagnostic.phase);

        return EXIT_FAILURE;
    }

    if (ueec_ir_validate_elf_module(
            module, NULL
        ) != UEEC_IR_OK) {

        ueec_ir_module_destroy(&module);
        return EXIT_FAILURE;
    }

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    const ueec_ir_target *target =
        ueec_ir_module_target(module);

    size_t section_count =
        ueec_ir_module_section_count(module);

    size_t symbol_count =
        ueec_ir_module_symbol_count(module);

    size_t relocation_count =
        ueec_ir_module_relocation_count(module);

    size_t explicit_count = 0;
    size_t implicit_count = 0;

    for (size_t i = 0; i < relocation_count; ++i) {

        const ueec_ir_relocation_desc *desc =
            ueec_ir_relocation_get_desc(
                ueec_ir_module_relocation_at(module, i)
            );

        if (desc->addend_kind ==
            UEEC_IR_RELOC_ADDEND_EXPLICIT)
            ++explicit_count;
        else
            ++implicit_count;
    }

    printf("source_size=%" PRIu64 "\n",
           source->file_size);

    printf("elf_class=%u\n",
           (unsigned)source->elf.elf_class);

    printf("encoding=%u\n",
           (unsigned)source->elf.encoding);

    printf("machine=%u\n",
           (unsigned)source->elf.machine);

    printf("object_type=%u\n",
           (unsigned)source->elf.object_type);

    printf("ident_version=%u\n",
           (unsigned)source->elf.ident_version);

    printf("header_version=%" PRIu32 "\n",
           source->elf.header_version);

    printf("osabi=%u\n",
           (unsigned)source->elf.osabi);

    printf("abi_version=%u\n",
           (unsigned)source->elf.abi_version);

    printf("flags=%" PRIu32 "\n",
           source->elf.flags);

    printf("entry=%" PRIu64 "\n",
           source->elf.entry);

    printf("section_table_offset=%" PRIu64 "\n",
           source->elf.section_table_offset);

    printf("section_entry_size=%u\n",
           (unsigned)source->elf.section_entry_size);

    printf("section_name_table_index=%" PRIu64 "\n",
           source->elf.section_name_table_index);

    printf("isa=%u\n", (unsigned)target->isa);

    printf("data_endian=%u\n",
           (unsigned)target->data_endian);

    printf("sections=%zu\n", section_count);
    printf("symbols=%zu\n", symbol_count);
    printf("relocations=%zu\n", relocation_count);
    printf("explicit_addends=%zu\n", explicit_count);
    printf("implicit_addends=%zu\n", implicit_count);

    printf("file_bytes=%" PRIu64 "\n",
           (uint64_t)ueec_ir_module_section_file_bytes(
               module
           ));

    printf("logical_bytes=%" PRIu64 "\n",
           (uint64_t)ueec_ir_module_section_logical_bytes(
               module
           ));

    ueec_ir_module_destroy(&module);

    return EXIT_SUCCESS;
}
