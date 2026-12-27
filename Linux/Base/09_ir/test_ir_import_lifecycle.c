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

static size_t total_points;

static bool test_object(const char *path)
{
    size_t size;

    uint8_t *data = read_object(path, &size);

    ueec_ir_module *module = NULL;
    ueec_ir_import_result diagnostic;

    printf("\n=== %s ===\n", path);

    /* Baseline import. */

    begin_tracking(0);

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            path, strlen(path),
            &module, &diagnostic
        );

    bool imported =
        status == UEEC_IR_OK &&
        module != NULL &&
        ueec_ir_validate_elf_module(
            module, NULL
        ) == UEEC_IR_OK;

    size_t points = attempts;

    ueec_ir_module_destroy(&module);

    bool clean = finish_tracking();

    report("Baseline import and destruction",
           imported && clean && module == NULL);

    if (!imported || !clean || points == 0) {
        free(data);
        return false;
    }

    printf("Allocation points: %zu\n", points);

    /* Fail every allocation point independently. */

    for (size_t i = 1; i <= points; ++i) {

        begin_tracking(i);

        status = ueec_ir_import_elf_module(
            data, size,
            path, strlen(path),
            &module, &diagnostic
        );

        bool rejected =
            status == UEEC_IR_OUT_OF_MEMORY &&
            diagnostic.status == status &&
            diagnostic.elf_status == UEEC_ELF_OK &&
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

        ++total_points;

        if (!clean) {
            free(data);
            return false;
        }
    }

    /* Successful import must remain possible. */

    begin_tracking(0);

    status = ueec_ir_import_elf_module(
        data, size,
        path, strlen(path),
        &module, &diagnostic
    );

    bool recovered =
        status == UEEC_IR_OK &&
        module != NULL &&
        attempts == points &&
        ueec_ir_validate_elf_module(
            module, NULL
        ) == UEEC_IR_OK;

    ueec_ir_module_destroy(&module);

    clean = finish_tracking();

    report("Successful import after failures",
           recovered && clean && module == NULL);

    free(data);

    return recovered && clean;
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

        if (!test_object(path))
            return EXIT_FAILURE;
    }

    if (!test_object(
            "../07_multi_architecture/storage.aarch64_be.o"
        ))
        return EXIT_FAILURE;

    if (!test_object(
            "../06_multiple_objects/main.o"
        ))
        return EXIT_FAILURE;

    printf("\n=== Importer lifecycle totals ===\n");

    printf("Objects:                  10\n");
    printf("Allocation points tested: %zu\n", total_points);
    printf("Live allocation blocks:   %zu\n", live_count);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
