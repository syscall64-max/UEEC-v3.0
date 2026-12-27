#include "ir_module.h"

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

static void check_create(
    const char *test_name,
    const ueec_ir_target *target,
    const ueec_ir_source *source,
    const char *name,
    size_t length,
    ueec_ir_status expected
)
{
    ueec_ir_module *module = NULL;

    ueec_ir_status status =
        ueec_ir_module_create(
            target, source,
            name, length,
            &module
        );

    bool ok = status == expected;

    if (expected == UEEC_IR_OK)
        ok = ok && module != NULL;
    else
        ok = ok && module == NULL;

    report(test_name, ok);

    ueec_ir_module_destroy(&module);
}

int main(void)
{
    const ueec_ir_target reference_target = {
        .isa = UEEC_IR_ISA_X86_64,
        .data_endian = UEEC_IR_ENDIAN_LITTLE,
        .data_model = UEEC_IR_MODEL_LP64,
        .pointer_bits = 64
    };

    const ueec_ir_source reference_source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 1234,

        .elf = {
            .elf_class = ELFCLASS64,
            .encoding = ELFDATA2LSB,
            .ident_version = EV_CURRENT,
            .osabi = ELFOSABI_NONE,
            .abi_version = 0,
            .object_type = ET_REL,
            .machine = EM_X86_64,
            .header_version = EV_CURRENT,
            .flags = 0
        }
    };

    ueec_ir_target target = reference_target;
    ueec_ir_source source = reference_source;

    char name[] = "example.o";

    ueec_ir_module *module = NULL;

    ueec_ir_status status =
        ueec_ir_module_create(
            &target,
            &source,
            name,
            sizeof(name) - 1,
            &module
        );

    report("Create module",
           status == UEEC_IR_OK &&
           module != NULL);

    /* Verify independent ownership. */

    target.pointer_bits = 32;
    source.file_size = 9999;
    name[0] = 'X';

    const ueec_ir_target *stored_target =
        ueec_ir_module_target(module);

    const ueec_ir_source *stored_source =
        ueec_ir_module_source(module);

    ueec_ir_name_view view =
        ueec_ir_module_source_name(module);

    report("Independent target copy",
           stored_target &&
           stored_target->pointer_bits == 64);

    report("Independent source copy",
           stored_source &&
           stored_source->file_size == 1234 &&
           stored_source->elf.machine == EM_X86_64);

    report("Independent name copy",
           view.data &&
           view.data != name &&
           view.length == 9 &&
           memcmp(view.data, "example.o", 9) == 0);

    report("Name termination",
           view.data &&
           view.length == 9 &&
           view.data[9] == '\0');

    ueec_ir_module *original = module;

    status = ueec_ir_module_create(
        &reference_target,
        &reference_source,
        "another.o", 9,
        &module
    );

    report("Occupied output rejected",
           original &&
           status == UEEC_IR_INVALID_ARGUMENT &&
           module == original);

    ueec_ir_module_destroy(&module);

    report("Destroy clears pointer",
           module == NULL);

    ueec_ir_module_destroy(&module);

    report("Repeated destroy",
           module == NULL);

    ueec_ir_module_destroy(NULL);

    report("NULL metadata getters",
           ueec_ir_module_target(NULL) == NULL &&
           ueec_ir_module_source(NULL) == NULL);

    view = ueec_ir_module_source_name(NULL);

    report("NULL name getter",
           !view.data && view.length == 0);

    /* Absent and empty names. */

    status = ueec_ir_module_create(
        &reference_target,
        &reference_source,
        NULL, 0,
        &module
    );

    view = ueec_ir_module_source_name(module);

    report("Absent source name",
           status == UEEC_IR_OK &&
           module &&
           !view.data &&
           view.length == 0);

    ueec_ir_module_destroy(&module);

    status = ueec_ir_module_create(
        &reference_target,
        &reference_source,
        "", 0,
        &module
    );

    view = ueec_ir_module_source_name(module);

    report("Empty source name",
           status == UEEC_IR_OK &&
           view.data &&
           view.length == 0 &&
           view.data[0] == '\0');

    ueec_ir_module_destroy(&module);

    const char binary_name[] = {'A', '\0', 'B'};

    status = ueec_ir_module_create(
        &reference_target,
        &reference_source,
        binary_name, sizeof(binary_name),
        &module
    );

    view = ueec_ir_module_source_name(module);

    report("Counted name bytes",
           status == UEEC_IR_OK &&
           view.data &&
           view.length == sizeof(binary_name) &&
           memcmp(view.data, binary_name,
                  sizeof(binary_name)) == 0 &&
           view.data[sizeof(binary_name)] == '\0');

    ueec_ir_module_destroy(&module);

    char maximum_name[UEEC_IR_MAX_SOURCE_NAME];

    memset(maximum_name, 'A', sizeof(maximum_name));

    status = ueec_ir_module_create(
        &reference_target,
        &reference_source,
        maximum_name, sizeof(maximum_name),
        &module
    );

    view = ueec_ir_module_source_name(module);

    report("Maximum source name",
           status == UEEC_IR_OK &&
           view.data &&
           view.length == sizeof(maximum_name) &&
           memcmp(view.data, maximum_name,
                  sizeof(maximum_name)) == 0 &&
           view.data[sizeof(maximum_name)] == '\0');

    ueec_ir_module_destroy(&module);

    /* Invalid arguments and bounds. */

    check_create("Source name exceeds limit",
                 &reference_target,
                 &reference_source,
                 "A", UEEC_IR_MAX_SOURCE_NAME + 1,
                 UEEC_IR_LIMIT_EXCEEDED);

    check_create("Source name size overflow",
                 &reference_target,
                 &reference_source,
                 "A", SIZE_MAX,
                 UEEC_IR_OVERFLOW);

    check_create("NULL name with length",
                 &reference_target,
                 &reference_source,
                 NULL, 1,
                 UEEC_IR_INVALID_ARGUMENT);

    check_create("NULL target",
                 NULL, &reference_source,
                 NULL, 0,
                 UEEC_IR_INVALID_ARGUMENT);

    check_create("NULL source",
                 &reference_target, NULL,
                 NULL, 0,
                 UEEC_IR_INVALID_ARGUMENT);

    report("NULL output",
           ueec_ir_module_create(
               &reference_target,
               &reference_source,
               NULL, 0, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    target = reference_target;
    target.pointer_bits = 17;

    check_create("Invalid target",
                 &target, &reference_source,
                 NULL, 0,
                 UEEC_IR_INVALID_TARGET);

    /* Source metadata validation. */

    source = reference_source;
    source.format = UEEC_IR_SOURCE_UNKNOWN;

    check_create("Unknown source format",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source.format = (ueec_ir_source_format)999;

    check_create("Invalid source format",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source.format = UEEC_IR_SOURCE_COFF;

    check_create("COFF unsupported",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_UNSUPPORTED_SOURCE);

    source.format = UEEC_IR_SOURCE_PE;

    check_create("PE unsupported",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_UNSUPPORTED_SOURCE);

    source = reference_source;
    source.elf.object_type = ET_EXEC;

    check_create("ET_EXEC unsupported",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_UNSUPPORTED_SOURCE);

    source = reference_source;
    source.elf.elf_class = 99;

    check_create("Invalid ELF class",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source = reference_source;
    source.elf.encoding = 99;

    check_create("Invalid ELF encoding",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source = reference_source;
    source.elf.ident_version = 0;

    check_create("Invalid identification version",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source = reference_source;
    source.elf.header_version = 0;

    check_create("Invalid ELF header version",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_SOURCE);

    source = reference_source;
    source.elf.encoding = ELFDATA2MSB;

    check_create("Source target endian mismatch",
                 &reference_target, &source,
                 NULL, 0,
                 UEEC_IR_INVALID_TARGET);

    target = reference_target;
    target.data_endian = UEEC_IR_ENDIAN_UNKNOWN;

    check_create("Unknown target byte order",
                 &target, &reference_source,
                 NULL, 0,
                 UEEC_IR_OK);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
