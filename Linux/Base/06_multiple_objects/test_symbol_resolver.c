#include "symbol_resolver.h"

#include <stdbool.h>
#include <stdio.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-32s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void check(
    const char *test_name,
    const ueec_symbol_definition *definitions,
    size_t count,
    const char *symbol_name,
    ueec_symbol_status expected_status,
    uint64_t expected_address
)
{
    const uint64_t sentinel =
        UINT64_C(0x1122334455667788);

    uint64_t address = sentinel;

    ueec_symbol_status status = ueec_resolve_symbol(
        definitions,
        count,
        symbol_name,
        &address
    );

    bool ok = status == expected_status;

    if (expected_status == UEEC_SYMBOL_OK)
        ok = ok && address == expected_address;
    else
        ok = ok && address == sentinel;

    report(test_name, ok);
}

int main(void)
{
    const ueec_symbol_definition normal[] = {
        {"multiply",         0x403000, 0},
        {"add",              0x401000, 0},
        {"experiment_entry", 0x402000, 0}
    };

    const ueec_symbol_definition offsets[] = {
        {"offset", 0x401000, 0x20},
        {"zero", 0, 0},
        {"maximum", UINT64_MAX, 0},
        {"boundary", UINT64_MAX - 1, 1},
        {"overflow", UINT64_MAX, 1}
    };

    const ueec_symbol_definition duplicate[] = {
        {"add", 0x401000, 0},
        {"add", 0x501000, 0}
    };

    const ueec_symbol_definition duplicate_same[] = {
        {"add", 0x401000, 0},
        {"add", 0x401000, 0}
    };

    const ueec_symbol_definition invalid_null[] = {
        {NULL, 0, 0}
    };

    const ueec_symbol_definition invalid_empty[] = {
        {"", 0, 0}
    };

    /* Successful resolution. */

    check("Resolve add",
          normal, 3, "add",
          UEEC_SYMBOL_OK, 0x401000);

    check("Resolve multiply",
          normal, 3, "multiply",
          UEEC_SYMBOL_OK, 0x403000);

    check("Resolve entry",
          normal, 3, "experiment_entry",
          UEEC_SYMBOL_OK, 0x402000);

    check("Nonzero section offset",
          offsets, 5, "offset",
          UEEC_SYMBOL_OK, 0x401020);

    check("Zero address",
          offsets, 5, "zero",
          UEEC_SYMBOL_OK, 0);

    check("Maximum address",
          offsets, 5, "maximum",
          UEEC_SYMBOL_OK, UINT64_MAX);

    check("Exact address boundary",
          offsets, 5, "boundary",
          UEEC_SYMBOL_OK, UINT64_MAX);

    /* Missing symbols. */

    check("Missing symbol",
          normal, 3, "divide",
          UEEC_SYMBOL_NOT_FOUND, 0);

    check("Case-sensitive lookup",
          normal, 3, "ADD",
          UEEC_SYMBOL_NOT_FOUND, 0);

    check("Partial name rejected",
          normal, 3, "mult",
          UEEC_SYMBOL_NOT_FOUND, 0);

    check("Empty NULL table",
          NULL, 0, "add",
          UEEC_SYMBOL_NOT_FOUND, 0);

    check("Empty non-NULL table",
          normal, 0, "add",
          UEEC_SYMBOL_NOT_FOUND, 0);

    /* Duplicate definitions. */

    check("Duplicate symbol",
          duplicate, 2, "add",
          UEEC_SYMBOL_DUPLICATE, 0);

    check("Duplicate same address",
          duplicate_same, 2, "add",
          UEEC_SYMBOL_DUPLICATE, 0);

    /* Input validation. */

    check("Invalid NULL table",
          NULL, 1, "add",
          UEEC_SYMBOL_INVALID, 0);

    check("NULL requested name",
          normal, 3, NULL,
          UEEC_SYMBOL_INVALID, 0);

    check("Empty requested name",
          normal, 3, "",
          UEEC_SYMBOL_INVALID, 0);

    check("NULL definition name",
          invalid_null, 1, "add",
          UEEC_SYMBOL_INVALID, 0);

    check("Empty definition name",
          invalid_empty, 1, "add",
          UEEC_SYMBOL_INVALID, 0);

    check("Address overflow",
          offsets, 5, "overflow",
          UEEC_SYMBOL_OVERFLOW, 0);

    report("NULL output pointer",
           ueec_resolve_symbol(
               normal, 3, "add", NULL
           ) == UEEC_SYMBOL_INVALID);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
