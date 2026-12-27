#include "ir_module.h"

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
        fprintf(stderr, "Resource test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static ueec_ir_module *make_module(void)
{
    const ueec_ir_target target = {
        .isa = UEEC_IR_ISA_X86_64,
        .data_endian = UEEC_IR_ENDIAN_LITTLE
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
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
            "resource.o", 10, &module
        ) == UEEC_IR_OK
    );

    return module;
}

static ueec_ir_section *make_section(
    uint64_t id,
    ueec_ir_payload_kind kind,
    const uint8_t *data,
    size_t file_size,
    uint64_t logical_size
)
{
    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = id - 1,
        .kind = kind == UEEC_IR_PAYLOAD_ZERO_FILL
            ? UEEC_IR_SECTION_BSS
            : UEEC_IR_SECTION_DATA,
        .alignment = 1,
        .source_size = logical_size
    };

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
            &desc, NULL, 0,
            &payload, &section
        ) == UEEC_IR_OK
    );

    return section;
}

static bool check_add(
    ueec_ir_module *module,
    ueec_ir_section **section,
    ueec_ir_status expected
)
{
    ueec_ir_section *original = *section;

    ueec_ir_status status =
        ueec_ir_module_add_section(
            module, section
        );

    return status == expected &&
        (expected == UEEC_IR_OK
            ? *section == NULL
            : *section == original);
}

int main(void)
{
    const size_t chunk = UEEC_IR_MAX_PAYLOAD_SIZE;

    require(
        chunk * 2 ==
        UEEC_IR_MAX_MODULE_FILE_BYTES
    );

    ueec_ir_module *module = make_module();

    ueec_ir_section *section = NULL;

    uint8_t *input = calloc(1, chunk);

    require(input != NULL);

    input[0] = 0x11;
    input[chunk - 1] = 0x22;

    section = make_section(
        1, UEEC_IR_PAYLOAD_FILE,
        input, chunk, chunk
    );

    report("Maximum individual FILE payload",
           check_add(module, &section, UEEC_IR_OK) &&
           ueec_ir_module_section_file_bytes(module)
               == chunk);

    ueec_ir_section_destroy(&section);

    input[0] = 0x33;
    input[chunk - 1] = 0x44;

    section = make_section(
        2, UEEC_IR_PAYLOAD_FILE,
        input, chunk, chunk
    );

    report("Exact aggregate FILE memory limit",
           check_add(module, &section, UEEC_IR_OK) &&
           ueec_ir_module_section_file_bytes(module)
               == UEEC_IR_MAX_MODULE_FILE_BYTES);

    ueec_ir_section_destroy(&section);

    input[0] = 0;
    input[chunk - 1] = 0;

    free(input);
    input = NULL;

    ueec_ir_payload_view first;
    ueec_ir_payload_view second;

    bool first_ok =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(
                ueec_ir_module_find_section(module, 1)
            ),
            &first
        ) == UEEC_IR_OK;

    bool second_ok =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(
                ueec_ir_module_find_section(module, 2)
            ),
            &second
        ) == UEEC_IR_OK;

    report("Independent large payload copies",
           first_ok && second_ok &&
           first.data && second.data &&
           first.data != second.data &&
           first.file_size == chunk &&
           second.file_size == chunk &&
           first.data[0] == 0x11 &&
           first.data[chunk - 1] == 0x22 &&
           second.data[0] == 0x33 &&
           second.data[chunk - 1] == 0x44);

    const uint8_t extra = 0x55;

    section = make_section(
        3, UEEC_IR_PAYLOAD_FILE,
        &extra, 1, 1
    );

    report("One byte beyond aggregate limit rejected",
           check_add(
               module, &section,
               UEEC_IR_LIMIT_EXCEEDED
           ));

    report("Rejected addition preserves module",
           ueec_ir_module_section_count(module) == 2 &&
           ueec_ir_module_section_file_bytes(module)
               == UEEC_IR_MAX_MODULE_FILE_BYTES);

    ueec_ir_section_destroy(&section);

    section = make_section(
        4, UEEC_IR_PAYLOAD_FILE,
        NULL, 0, 0
    );

    report("Empty FILE accepted at aggregate limit",
           check_add(module, &section, UEEC_IR_OK));

    ueec_ir_section_destroy(&section);

    const uint64_t zero_size = UINT64_C(1) << 32;

    section = make_section(
        5, UEEC_IR_PAYLOAD_ZERO_FILL,
        NULL, 0, zero_size
    );

    report("ZERO_FILL accepted at FILE memory limit",
           check_add(module, &section, UEEC_IR_OK));

    ueec_ir_section_destroy(&section);

    report("Independent FILE and logical size totals",
           ueec_ir_module_section_count(module) == 4 &&
           ueec_ir_module_section_file_bytes(module)
               == UEEC_IR_MAX_MODULE_FILE_BYTES &&
           ueec_ir_module_section_logical_bytes(module)
               == UEEC_IR_MAX_MODULE_FILE_BYTES +
                  zero_size);

    printf("\nFILE payload bytes: %zu\n",
           ueec_ir_module_section_file_bytes(module));

    printf("Logical bytes:      %llu\n",
           (unsigned long long)
           ueec_ir_module_section_logical_bytes(module));

    ueec_ir_module_destroy(&module);

    report("Large module destruction",
           module == NULL);

    ueec_ir_module_destroy(&module);

    report("Repeated large module destruction",
           module == NULL);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
