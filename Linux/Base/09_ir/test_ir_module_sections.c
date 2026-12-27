#include "ir_module.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "Test setup failed\n");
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
            "test.o", 6, &module
        ) == UEEC_IR_OK
    );

    return module;
}

static ueec_ir_section *make_section(
    uint64_t id,
    uint64_t source_index,
    ueec_ir_payload_kind kind,
    uint64_t logical_size
)
{
    const uint8_t bytes[] = {
        0x11, 0x22, 0x33, 0x44
    };

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = source_index,
        .kind = UEEC_IR_SECTION_OTHER,
        .alignment = 1
    };

    const uint8_t *data =
        kind == UEEC_IR_PAYLOAD_FILE
        ? bytes : NULL;

    size_t file_size =
        kind == UEEC_IR_PAYLOAD_FILE
        ? sizeof(bytes) : 0;

    require(
        ueec_ir_payload_create(
            kind, data, file_size,
            logical_size, &payload
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_section_create(
            &desc, ".test", 5,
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
        ueec_ir_module_add_section(module, section);

    return status == expected &&
        (expected == UEEC_IR_OK
            ? *section == NULL
            : *section == original);
}

int main(void)
{
    ueec_ir_module *module = make_module();

    report("Empty module",
           ueec_ir_module_section_count(module) == 0 &&
           ueec_ir_module_section_file_bytes(module) == 0 &&
           ueec_ir_module_section_logical_bytes(module) == 0);

    report("NULL module queries",
           ueec_ir_module_section_count(NULL) == 0 &&
           ueec_ir_module_section_at(NULL, 0) == NULL &&
           ueec_ir_module_find_section(NULL, 1) == NULL &&
           ueec_ir_module_find_source_section(NULL, 0)
               == NULL &&
           ueec_ir_module_section_file_bytes(NULL) == 0 &&
           ueec_ir_module_section_logical_bytes(NULL) == 0);

    ueec_ir_section *section = make_section(
        1, 0, UEEC_IR_PAYLOAD_FILE, 4
    );

    report("NULL module rejected",
           check_add(
               NULL, &section,
               UEEC_IR_INVALID_ARGUMENT
           ));

    report("NULL section slot rejected",
           ueec_ir_module_add_section(module, NULL)
               == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_section *empty = NULL;

    report("Empty section slot rejected",
           check_add(
               module, &empty,
               UEEC_IR_INVALID_ARGUMENT
           ));

    const ueec_ir_section *first = section;

    report("First section ownership transfer",
           check_add(module, &section, UEEC_IR_OK));

    report("Source index zero lookup",
           ueec_ir_module_find_source_section(module, 0)
               == first);

    report("IR identifier lookup",
           ueec_ir_module_find_section(module, 1)
               == first);

    section = make_section(
        1, 5, UEEC_IR_PAYLOAD_NONE, 0
    );

    report("Duplicate IR identifier",
           check_add(
               module, &section,
               UEEC_IR_DUPLICATE_SECTION
           ));

    ueec_ir_section_destroy(&section);

    section = make_section(
        2, 0, UEEC_IR_PAYLOAD_NONE, 0
    );

    report("Duplicate source index",
           check_add(
               module, &section,
               UEEC_IR_DUPLICATE_SECTION
           ));

    ueec_ir_section_destroy(&section);

    report("Rejected additions leave module unchanged",
           ueec_ir_module_section_count(module) == 1 &&
           ueec_ir_module_section_file_bytes(module) == 4 &&
           ueec_ir_module_section_logical_bytes(module) == 4);

    section = make_section(
        2, 1, UEEC_IR_PAYLOAD_ZERO_FILL, 4096
    );

    const ueec_ir_section *second = section;

    report("Repeated section name accepted",
           check_add(module, &section, UEEC_IR_OK));

    report("Insertion order preserved",
           ueec_ir_module_section_at(module, 0) == first &&
           ueec_ir_module_section_at(module, 1) == second);

    report("FILE and ZERO_FILL totals",
           ueec_ir_module_section_count(module) == 2 &&
           ueec_ir_module_section_file_bytes(module) == 4 &&
           ueec_ir_module_section_logical_bytes(module)
               == 4100);

    report("Missing section queries",
           ueec_ir_module_section_at(module, 2) == NULL &&
           ueec_ir_module_find_section(module, 0) == NULL &&
           ueec_ir_module_find_section(module, 99) == NULL &&
           ueec_ir_module_find_source_section(module, 99)
               == NULL);

    bool growth = true;

    for (uint64_t i = 0; i < 20; ++i) {

        section = make_section(
            i + 3, i + 2,
            UEEC_IR_PAYLOAD_FILE, 4
        );

        if (!check_add(module, &section, UEEC_IR_OK))
            growth = false;

        ueec_ir_section_destroy(&section);
    }

    report("Dynamic collection growth",
           growth &&
           ueec_ir_module_section_count(module) == 22);

    report("Section pointer stability after growth",
           ueec_ir_module_section_at(module, 0) == first &&
           ueec_ir_module_find_section(module, 1) == first &&
           ueec_ir_module_section_at(module, 1) == second);

    report("Payload totals after growth",
           ueec_ir_module_section_file_bytes(module) == 84 &&
           ueec_ir_module_section_logical_bytes(module)
               == 4180);

    ueec_ir_module *independent = make_module();

    section = make_section(
        1, 0, UEEC_IR_PAYLOAD_NONE, 0
    );

    report("Identifiers are module local",
           check_add(independent, &section, UEEC_IR_OK) &&
           ueec_ir_module_find_section(independent, 1)
               != first);

    ueec_ir_section_destroy(&section);
    ueec_ir_module_destroy(&independent);

    /* Logical storage boundary. */

    ueec_ir_module *boundary = make_module();

    section = make_section(
        1, 0,
        UEEC_IR_PAYLOAD_ZERO_FILL,
        UINT64_MAX
    );

    report("Maximum logical storage accepted",
           check_add(boundary, &section, UEEC_IR_OK) &&
           ueec_ir_module_section_logical_bytes(boundary)
               == UINT64_MAX &&
           ueec_ir_module_section_file_bytes(boundary) == 0);

    ueec_ir_section_destroy(&section);

    section = make_section(
        2, 1, UEEC_IR_PAYLOAD_ZERO_FILL, 1
    );

    report("Logical storage overflow rejected",
           check_add(
               boundary, &section,
               UEEC_IR_OVERFLOW
           ));

    report("Overflow leaves module unchanged",
           ueec_ir_module_section_count(boundary) == 1 &&
           ueec_ir_module_section_logical_bytes(boundary)
               == UINT64_MAX);

    ueec_ir_section_destroy(&section);
    ueec_ir_module_destroy(&boundary);

    /* Collection size boundary. */

    ueec_ir_module *limited = make_module();

    bool complete = true;

    for (size_t i = 0;
         i < UEEC_IR_MAX_SECTIONS;
         ++i) {

        section = make_section(
            (uint64_t)i + 1,
            (uint64_t)i,
            UEEC_IR_PAYLOAD_NONE, 0
        );

        if (!check_add(limited, &section, UEEC_IR_OK))
            complete = false;

        ueec_ir_section_destroy(&section);
    }

    report("Maximum section count accepted",
           complete &&
           ueec_ir_module_section_count(limited)
               == UEEC_IR_MAX_SECTIONS);

    section = make_section(
        (uint64_t)UEEC_IR_MAX_SECTIONS + 1,
        UEEC_IR_MAX_SECTIONS,
        UEEC_IR_PAYLOAD_NONE, 0
    );

    report("Section count limit enforced",
           check_add(
               limited, &section,
               UEEC_IR_LIMIT_EXCEEDED
           ));

    report("Limit rejection preserves collection",
           ueec_ir_module_section_count(limited)
               == UEEC_IR_MAX_SECTIONS);

    ueec_ir_section_destroy(&section);
    ueec_ir_module_destroy(&limited);

    ueec_ir_module_destroy(&module);

    report("Module destruction clears pointer",
           module == NULL);

    ueec_ir_module_destroy(&module);
    ueec_ir_module_destroy(NULL);

    report("Repeated module destruction",
           module == NULL);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
