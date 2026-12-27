#include "ir_module.h"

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

/* Construct a complete synthetic IR module. */

static ueec_ir_status construct(
    ueec_ir_module **result
)
{
    require(result && !*result);

    const ueec_ir_target target = {
        .isa = UEEC_IR_ISA_X86_64,
        .data_endian = UEEC_IR_ENDIAN_LITTLE,
        .data_model = UEEC_IR_MODEL_LP64,
        .pointer_bits = 64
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

    const ueec_ir_section_desc sections[] = {
        {
            .id = 1,
            .source_index = 0,
            .kind = UEEC_IR_SECTION_INACTIVE,
            .source_type = SHT_NULL
        },
        {
            .id = 2,
            .source_index = 1,
            .kind = UEEC_IR_SECTION_CODE,
            .source_type = SHT_PROGBITS,
            .source_size = 32,
            .alignment = 16
        },
        {
            .id = 3,
            .source_index = 2,
            .kind = UEEC_IR_SECTION_BSS,
            .source_type = SHT_NOBITS,
            .source_size = UINT64_C(1) << 32,
            .alignment = 8
        },
        {
            .id = 4,
            .source_index = 3,
            .kind = UEEC_IR_SECTION_METADATA,
            .source_type = SHT_SYMTAB,
            .source_link = 4,
            .source_info = 1,
            .alignment = 8
        },
        {
            .id = 5,
            .source_index = 4,
            .kind = UEEC_IR_SECTION_METADATA,
            .source_type = SHT_STRTAB,
            .alignment = 1
        },
        {
            .id = 6,
            .source_index = 5,
            .kind = UEEC_IR_SECTION_METADATA,
            .source_type = SHT_RELA,
            .source_link = 3,
            .source_info = 1,
            .alignment = 8
        }
    };

    char source_name[] = "fault.o";
    char section_name[] = "section";
    char symbol_name[] = "symbol";

    uint8_t code[32] = {
        0x11, 0x22, 0x33, 0x44
    };

    ueec_ir_module *module = NULL;

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;
    ueec_ir_symbol *symbol = NULL;
    ueec_ir_relocation *relocation = NULL;

    ueec_ir_status status =
        ueec_ir_module_create(
            &target, &source,
            source_name, 7, &module
        );

    if (status != UEEC_IR_OK) {

        require(module == NULL);

        goto cleanup;
    }

    /* Sections and payloads. */

    for (size_t i = 0;
         i < sizeof(sections) / sizeof(sections[0]);
         ++i) {

        ueec_ir_payload_kind kind =
            UEEC_IR_PAYLOAD_FILE;

        const uint8_t *data = NULL;

        size_t file_size = 0;
        uint64_t logical_size = 0;

        if (sections[i].kind ==
            UEEC_IR_SECTION_INACTIVE) {

            kind = UEEC_IR_PAYLOAD_NONE;

        } else if (sections[i].kind ==
                   UEEC_IR_SECTION_CODE) {

            data = code;
            file_size = sizeof(code);
            logical_size = sizeof(code);

        } else if (sections[i].kind ==
                   UEEC_IR_SECTION_BSS) {

            kind = UEEC_IR_PAYLOAD_ZERO_FILL;
            logical_size = UINT64_C(1) << 32;
        }

        status = ueec_ir_payload_create(
            kind, data, file_size,
            logical_size, &payload
        );

        if (status != UEEC_IR_OK) {

            require(payload == NULL);

            goto cleanup;
        }

        ueec_ir_payload *original_payload = payload;

        status = ueec_ir_section_create(
            &sections[i],
            section_name, 7,
            &payload, &section
        );

        if (status != UEEC_IR_OK) {

            require(section == NULL);
            require(payload == original_payload);

            goto cleanup;
        }

        require(payload == NULL);

        ueec_ir_section *original_section = section;

        size_t old_count =
            ueec_ir_module_section_count(module);

        status = ueec_ir_module_add_section(
            module, &section
        );

        if (status != UEEC_IR_OK) {

            require(section == original_section);

            require(
                ueec_ir_module_section_count(module)
                    == old_count
            );

            goto cleanup;
        }

        require(section == NULL);
    }

    /* Symbols. */

    for (uint64_t i = 0; i < 6; ++i) {

        const ueec_ir_symbol_desc desc = {
            .id = i + 1,
            .table_section_id = 4,
            .source_table_index = 3,
            .source_index = i,

            .state = i
                ? UEEC_IR_SYMBOL_SECTION_RELATIVE
                : UEEC_IR_SYMBOL_UNDEFINED,

            .binding = i
                ? UEEC_IR_SYMBOL_BIND_GLOBAL
                : UEEC_IR_SYMBOL_BIND_LOCAL,

            .section_id = i ? 2 : 0,
            .source_section_index = i ? 1 : 0,

            .value = i,
            .size = i ? 1 : 0
        };

        status = ueec_ir_symbol_create(
            &desc, symbol_name, 6, &symbol
        );

        if (status != UEEC_IR_OK) {

            require(symbol == NULL);

            goto cleanup;
        }

        ueec_ir_symbol *original_symbol = symbol;

        size_t old_count =
            ueec_ir_module_symbol_count(module);

        status = ueec_ir_module_add_symbol(
            module, &symbol
        );

        if (status != UEEC_IR_OK) {

            require(symbol == original_symbol);

            require(
                ueec_ir_module_symbol_count(module)
                    == old_count
            );

            goto cleanup;
        }

        require(symbol == NULL);
    }

    /* Relocations. */

    for (uint64_t i = 0; i < 6; ++i) {

        const ueec_ir_relocation_desc desc = {
            .id = i + 1,

            .table_section_id = 6,
            .source_table_index = 5,
            .source_index = i,

            .target_section_id = 2,
            .source_target_section_index = 1,

            .symbol_table_section_id = 4,
            .source_symbol_table_index = 3,

            .symbol_id = i + 1,
            .source_symbol_index = i,

            .offset = i * 4,

            .source_namespace = {
                .format = UEEC_IR_SOURCE_ELF,
                .machine = EM_X86_64,
                .object_class = ELFCLASS64,
                .encoding = ELFDATA2LSB
            },

            .type = i ? R_X86_64_PLT32 : 0,
            .field_size = i ? 4 : 0,

            .addend_kind =
                UEEC_IR_RELOC_ADDEND_EXPLICIT,

            .addend = i ? -4 : 0,

            .source_info =
                (i << 32) |
                (i ? R_X86_64_PLT32 : 0)
        };

        status = ueec_ir_relocation_create(
            &desc, &relocation
        );

        if (status != UEEC_IR_OK) {

            require(relocation == NULL);

            goto cleanup;
        }

        ueec_ir_relocation *original_relocation =
            relocation;

        size_t old_count =
            ueec_ir_module_relocation_count(module);

        status = ueec_ir_module_add_relocation(
            module, &relocation
        );

        if (status != UEEC_IR_OK) {

            require(relocation == original_relocation);

            require(
                ueec_ir_module_relocation_count(module)
                    == old_count
            );

            goto cleanup;
        }

        require(relocation == NULL);
    }

    /* Modify the original source buffers. */

    memset(source_name, 'X', sizeof(source_name));
    memset(section_name, 'X', sizeof(section_name));
    memset(symbol_name, 'X', sizeof(symbol_name));
    memset(code, 0xFF, sizeof(code));

    *result = module;
    module = NULL;

cleanup:

    ueec_ir_relocation_destroy(&relocation);
    ueec_ir_symbol_destroy(&symbol);
    ueec_ir_section_destroy(&section);
    ueec_ir_payload_destroy(&payload);
    ueec_ir_module_destroy(&module);

    return status;
}

int main(void)
{
    ueec_ir_module *module = NULL;

    /* Baseline construction without injected failures. */

    begin_tracking(0);

    ueec_ir_status status = construct(&module);

    report("Complete module construction",
           status == UEEC_IR_OK &&
           module != NULL);

    if (!module) {

        finish_tracking();

        return EXIT_FAILURE;
    }

    report("Complete entity collections",
           ueec_ir_module_section_count(module) == 6 &&
           ueec_ir_module_symbol_count(module) == 6 &&
           ueec_ir_module_relocation_count(module) == 6);

    ueec_ir_name_view source_name =
        ueec_ir_module_source_name(module);

    const ueec_ir_section *section =
        ueec_ir_module_find_section(module, 2);

    const ueec_ir_symbol *symbol =
        ueec_ir_module_find_symbol(module, 2);

    ueec_ir_name_view section_name =
        ueec_ir_section_get_name(section);

    ueec_ir_name_view symbol_name =
        ueec_ir_symbol_get_name(symbol);

    ueec_ir_payload_view code;

    bool payload_ok =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(section),
            &code
        ) == UEEC_IR_OK;

    report("Owned data after construction returns",
           source_name.data &&
           source_name.length == 7 &&
           memcmp(source_name.data, "fault.o", 7) == 0 &&
           section_name.data &&
           section_name.length == 7 &&
           memcmp(section_name.data, "section", 7) == 0 &&
           symbol_name.data &&
           symbol_name.length == 6 &&
           memcmp(symbol_name.data, "symbol", 6) == 0 &&
           payload_ok &&
           code.file_size == 32 &&
           code.data &&
           code.data[0] == 0x11 &&
           code.data[3] == 0x44);

    const ueec_ir_section *bss =
        ueec_ir_module_find_section(module, 3);

    ueec_ir_payload_view storage;

    bool storage_ok =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(bss),
            &storage
        ) == UEEC_IR_OK;

    report("Large ZERO_FILL uses logical storage",
           storage_ok &&
           storage.kind == UEEC_IR_PAYLOAD_ZERO_FILL &&
           storage.data == NULL &&
           storage.file_size == 0 &&
           storage.logical_size == (UINT64_C(1) << 32) &&
           ueec_ir_module_section_file_bytes(module) == 32);

    size_t allocation_points = attempts;

    ueec_ir_module_destroy(&module);

    bool clean = finish_tracking();

    report("Complete destruction releases all blocks",
           clean && module == NULL);

    if (!clean)
        return EXIT_FAILURE;

    printf("\nAllocation points: %zu\n\n",
           allocation_points);

    /* Fail each allocation operation independently. */

    for (size_t i = 1; i <= allocation_points; ++i) {

        begin_tracking(i);

        status = construct(&module);

        bool rejected =
            status == UEEC_IR_OUT_OF_MEMORY &&
            module == NULL &&
            failure_triggered &&
            attempts == i;

        ueec_ir_module_destroy(&module);

        clean = finish_tracking();

        char label[80];

        snprintf(
            label, sizeof(label),
            "Injected allocation failure %zu",
            i
        );

        report(label, rejected && clean);

        if (!clean)
            return EXIT_FAILURE;
    }

    /* Confirm successful reconstruction afterwards. */

    begin_tracking(0);

    status = construct(&module);

    bool reconstructed =
        status == UEEC_IR_OK &&
        module != NULL &&
        ueec_ir_module_section_count(module) == 6 &&
        ueec_ir_module_symbol_count(module) == 6 &&
        ueec_ir_module_relocation_count(module) == 6;

    ueec_ir_module_destroy(&module);

    clean = finish_tracking();

    report("Successful reconstruction after failures",
           reconstructed && clean && module == NULL);

    printf("\nAllocation points tested: %zu\n",
           allocation_points);

    printf("Live allocation blocks:   %zu\n",
           live_count);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
