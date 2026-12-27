#include "elf_header.h"
#include "elf_section.h"
#include "elf_symbol.h"
#include "elf_relocation.h"
#include "ir_elf_import.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRACK_LIMIT 1024u

static unsigned passed;
static unsigned failed;

static void *live[TRACK_LIMIT];

static size_t live_count;
static size_t attempts;
static size_t fail_at;

static bool tracking;
static bool failure_triggered;

/* GNU ld allocation wrappers. */

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void __real_free(void *ptr);

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "Lifecycle invariant failed\n");
        abort();
    }
}

static size_t find_block(void *ptr)
{
    for (size_t i = 0; i < TRACK_LIMIT; ++i) {

        if (live[i] == ptr)
            return i;
    }

    fprintf(stderr, "Untracked allocation pointer\n");
    abort();
}

static void record_block(void *ptr)
{
    if (!ptr)
        return;

    for (size_t i = 0; i < TRACK_LIMIT; ++i) {

        if (!live[i]) {

            live[i] = ptr;
            ++live_count;

            return;
        }
    }

    fprintf(stderr, "Allocation tracker exhausted\n");
    abort();
}

static bool should_fail(void)
{
    ++attempts;

    if (fail_at != 0 && attempts == fail_at) {

        failure_triggered = true;

        return true;
    }

    return false;
}

void *__wrap_malloc(size_t size)
{
    if (!tracking)
        return __real_malloc(size);

    if (should_fail())
        return NULL;

    void *ptr = __real_malloc(size);

    record_block(ptr);

    return ptr;
}

void *__wrap_calloc(size_t count, size_t size)
{
    if (!tracking)
        return __real_calloc(count, size);

    if (should_fail())
        return NULL;

    void *ptr = __real_calloc(count, size);

    record_block(ptr);

    return ptr;
}

void *__wrap_realloc(void *ptr, size_t size)
{
    if (!tracking)
        return __real_realloc(ptr, size);

    require(size != 0);

    size_t index = ptr
        ? find_block(ptr)
        : TRACK_LIMIT;

    if (should_fail())
        return NULL;

    void *replacement =
        __real_realloc(ptr, size);

    if (!replacement)
        return NULL;

    if (index == TRACK_LIMIT)
        record_block(replacement);
    else
        live[index] = replacement;

    return replacement;
}

void __wrap_free(void *ptr)
{
    if (tracking && ptr) {

        size_t index = find_block(ptr);

        live[index] = NULL;

        require(live_count != 0);

        --live_count;
    }

    __real_free(ptr);
}

static void begin_tracking(size_t failure)
{
    require(!tracking);
    require(live_count == 0);

    attempts = 0;
    fail_at = failure;
    failure_triggered = false;

    tracking = true;
}

static bool finish_tracking(void)
{
    bool clean = live_count == 0;

    tracking = false;

    return clean;
}

static void report(const char *name, bool ok)
{
    printf("%-46s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static uint8_t *read_object(
    const char *path,
    size_t *size
)
{
    FILE *file = fopen(path, "rb");

    require(file != NULL);
    require(fseek(file, 0, SEEK_END) == 0);

    long length = ftell(file);

    require(length > 0);
    require(
        (unsigned long)length <=
        UEEC_IR_MAX_ELF_INPUT_SIZE
    );

    require(fseek(file, 0, SEEK_SET) == 0);

    *size = (size_t)length;

    uint8_t *data = malloc(*size);

    require(data != NULL);
    require(fread(data, 1, *size, file) == *size);
    require(!ferror(file));
    require(fclose(file) == 0);

    return data;
}

static size_t truncation_count;
static size_t mutation_count;

static bool reject_input(
    const uint8_t *data,
    size_t size,
    ueec_ir_status expected
)
{
    ueec_ir_module *module = NULL;
    ueec_ir_import_result diagnostic;

    begin_tracking(0);

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            "malformed.o", 11,
            &module, &diagnostic
        );

    bool rejected =
        status != UEEC_IR_OK &&
        module == NULL &&
        diagnostic.status == status &&
        diagnostic.phase != UEEC_IR_IMPORT_NONE;

    if (expected != UEEC_IR_OK)
        rejected = rejected && status == expected;

    if (!rejected)
        fprintf(stderr,
                "Unexpected status=%u phase=%u\n",
                (unsigned)status,
                (unsigned)diagnostic.phase);

    ueec_ir_module_destroy(&module);

    require(finish_tracking());

    return rejected;
}

static void check_mutation(
    const char *name,
    const uint8_t *data,
    size_t size,
    size_t offset,
    size_t width,
    uint64_t value,
    bool little,
    ueec_ir_status expected
)
{
    require(offset <= size);
    require(width <= size - offset);
    require(width <= 8);

    uint8_t *copy = malloc(size);

    require(copy != NULL);

    memcpy(copy, data, size);

    for (size_t i = 0; i < width; ++i) {

        size_t shift =
            8 * (little ? i : width - 1 - i);

        copy[offset + i] =
            (uint8_t)(value >> shift);
    }

    report(
        name,
        reject_input(copy, size, expected)
    );

    ++mutation_count;

    free(copy);
}

static void test_object(const char *path)
{
    size_t size;

    uint8_t *data = read_object(path, &size);

    printf("\n=== %s ===\n", path);

    ueec_elf_header header;
    ueec_elf_section_table sections;

    require(
        ueec_elf_parse_header(
            data, size, &header
        ) == UEEC_ELF_OK
    );

    require(
        ueec_elf_get_section_table(
            data, size, &sections
        ) == UEEC_ELF_OK
    );

    bool elf64 =
        header.ident.elf_class == ELFCLASS64;

    bool little =
        header.ident.encoding == ELFDATA2LSB;

    size_t width = elf64 ? 8 : 4;

    size_t required =
        (size_t)sections.offset +
        (size_t)sections.count * sections.entry_size;

    require(required <= size);

    /* Every truncated section-table prefix. */

    bool truncated_ok = true;

    for (size_t cut = 0; cut < required; ++cut) {

        if (!reject_input(data, cut, UEEC_IR_OK)) {

            fprintf(stderr,
                    "Unexpected prefix acceptance: %zu\n",
                    cut);

            truncated_ok = false;
            break;
        }

        ++truncation_count;
    }

    report("All incomplete prefixes rejected",
           truncated_ok);

    /* Locate source symbol and relocation tables. */

    uint64_t sym_index = UINT64_MAX;
    uint64_t rel_index = UINT64_MAX;

    ueec_elf_section sym = {0};
    ueec_elf_section rel = {0};

    for (uint64_t i = 0; i < sections.count; ++i) {

        ueec_elf_section section;

        require(
            ueec_elf_parse_section(
                data, size, i, &section
            ) == UEEC_ELF_OK
        );

        if (section.type == SHT_SYMTAB &&
            sym_index == UINT64_MAX) {

            sym_index = i;
            sym = section;
        }

        if ((section.type == SHT_REL ||
             section.type == SHT_RELA) &&
            section.size != 0 &&
            rel_index == UINT64_MAX) {

            rel_index = i;
            rel = section;
        }
    }

    require(sym_index != UINT64_MAX);
    require(rel_index != UINT64_MAX);

    require(sym.entry_size == (elf64 ? 24u : 16u));
    require(sym.size >= 2 * sym.entry_size);

    size_t sym_header =
        (size_t)sections.offset +
        (size_t)sym_index * sections.entry_size;

    size_t rel_header =
        (size_t)sections.offset +
        (size_t)rel_index * sections.entry_size;

    size_t symbol_record =
        (size_t)sym.offset +
        (size_t)sym.entry_size;

    size_t relocation_record =
        (size_t)rel.offset;

    size_t link_offset = elf64 ? 40 : 24;
    size_t info_offset = elf64 ? 44 : 28;
    size_t entsize_offset = elf64 ? 56 : 36;

    check_mutation(
        "Invalid symbol table entry size",
        data, size,
        sym_header + entsize_offset,
        width, 0, little,
        UEEC_IR_INVALID_SOURCE
    );

    check_mutation(
        "Invalid symbol name offset",
        data, size,
        symbol_record, 4,
        UINT32_MAX, little,
        UEEC_IR_INVALID_SOURCE
    );

    check_mutation(
        "Unsupported extended symbol index",
        data, size,
        symbol_record + (elf64 ? 6 : 14),
        2, SHN_XINDEX, little,
        UEEC_IR_UNSUPPORTED_SOURCE
    );

    check_mutation(
        "Invalid relocation table entry size",
        data, size,
        rel_header + entsize_offset,
        width, 0, little,
        UEEC_IR_INVALID_SOURCE
    );

    check_mutation(
        "Invalid relocation table link",
        data, size,
        rel_header + link_offset,
        4, 0, little,
        UEEC_IR_INVALID_SOURCE
    );

    check_mutation(
        "Invalid relocation target section",
        data, size,
        rel_header + info_offset,
        4, 0, little,
        UEEC_IR_INVALID_SOURCE
    );

    ueec_elf_relocation raw;

    require(
        ueec_elf_parse_relocation(
            data, size,
            rel_index, 0, &raw
        ) == UEEC_ELF_OK
    );

    uint64_t invalid_info =
        (elf64
            ? UINT64_C(0xffffffff00000000)
            : UINT64_C(0xffffff00))
        | raw.type;

    check_mutation(
        "Invalid referenced symbol index",
        data, size,
        relocation_record + width,
        width, invalid_info, little,
        UEEC_IR_INVALID_SOURCE
    );

    check_mutation(
        "Relocation offset outside target",
        data, size,
        relocation_record,
        width,
        elf64 ? UINT64_MAX : UINT32_MAX,
        little,
        UEEC_IR_INVALID_RELOCATION_RANGE
    );

    /* Original object must still be importable. */

    ueec_ir_module *module = NULL;

    begin_tracking(0);

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            path, strlen(path),
            &module, NULL
        );

    bool recovered =
        status == UEEC_IR_OK &&
        module != NULL &&
        ueec_ir_validate_elf_module(
            module, NULL
        ) == UEEC_IR_OK;

    ueec_ir_module_destroy(&module);

    bool clean = finish_tracking();

    report("Original object imported again",
           recovered && clean);

    require(clean);

    free(data);
}

int main(void)
{
    const char *profiles[] = {
        "x86_64",
        "i386",
        "x32",
        "aarch64",
        "aarch64_be",
        "armv7",
        "rv64",
        "rv32"
    };

    for (size_t i = 0;
         i < sizeof(profiles) / sizeof(profiles[0]);
         ++i) {

        char path[256];

        snprintf(
            path, sizeof(path),
            "../07_multi_architecture/reloc.%s.o",
            profiles[i]
        );

        test_object(path);
    }

    printf("\n=== Malformed importer totals ===\n");

    printf("Target profiles:        8\n");
    printf("Truncated prefixes:     %zu\n", truncation_count);
    printf("Targeted mutations:     %zu\n", mutation_count);
    printf("Live allocation blocks: %zu\n", live_count);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
