#include "ueec_patch_apply.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-52s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool rejects(
    const ueec_patch_plan *plan,
    const ueec_patch_buffer *buffers,
    size_t count,
    ueec_apply_status expected,
    const uint8_t *data,
    size_t size
)
{
    uint8_t original[64];

    if (size > sizeof(original))
        return false;

    memcpy(original, data, size);

    ueec_apply_status status =
        ueec_patch_apply(
            plan, buffers, count
        );

    return status == expected &&
           memcmp(
               data, original, size
           ) == 0;
}

int main(void)
{
    uint8_t data[40];

    memset(data, 0xa5, sizeof(data));

    const ueec_patch_record original[] = {
        {
            .kind = UEEC_PATCH_LOCAL,
            .consumer_id = 0,
            .destination_local_section = 3,
            .destination_global_section = 3,
            .destination_offset = 0,
            .destination_address = 0x403000,
            .provider_id = 0,
            .source_local_section = 2,
            .source_global_section = 2,
            .source_offset = 2,
            .value = 0x402002
        },
        {
            .kind = UEEC_PATCH_IMPORT,
            .consumer_id = 0,
            .destination_local_section = 3,
            .destination_global_section = 3,
            .destination_offset = 8,
            .destination_address = 0x403008,
            .provider_id = 1,
            .source_local_section = 1,
            .source_global_section = 1,
            .source_offset = 0,
            .value = 0x500000
        },
        {
            .kind = UEEC_PATCH_IMPORT,
            .consumer_id = 0,
            .destination_local_section = 3,
            .destination_global_section = 3,
            .destination_offset = 16,
            .destination_address = 0x403010,
            .provider_id = 1,
            .source_local_section = 1,
            .source_global_section = 1,
            .source_offset = 16,
            .value = 0x500010
        }
    };

    ueec_patch_record records[3];

    memcpy(records, original, sizeof(records));

    ueec_patch_plan plan = {
        .count = 3,
        .patches = records
    };

    ueec_patch_buffer buffer = {
        .consumer_id = 0,
        .local_section = 3,
        .global_section = 3,
        .address = 0x403000,
        .data = data + 8,
        .size = 24
    };

    const uint8_t expected[] = {
        0x02, 0x20, 0x40, 0, 0, 0, 0, 0,
        0x00, 0x00, 0x50, 0, 0, 0, 0, 0,
        0x10, 0x00, 0x50, 0, 0, 0, 0, 0
    };

    report("Apply combined three-patch plan",
        ueec_patch_apply(
            &plan, &buffer, 1
        ) == UEEC_APPLY_OK
    );

    report("Exact independent byte comparison",
        memcmp(
            data + 8,
            expected,
            sizeof(expected)
        ) == 0
    );

    bool guards = true;

    for (size_t i = 0; i < 8; ++i) {
        guards = guards &&
            data[i] == 0xa5 &&
            data[32 + i] == 0xa5;
    }

    report("Adjacent guard bytes preserved", guards);

    report("Input patch records unchanged",
        memcmp(
            records, original, sizeof(records)
        ) == 0
    );

    report("Repeated application is deterministic",
        ueec_patch_apply(
            &plan, &buffer, 1
        ) == UEEC_APPLY_OK &&
        memcmp(
            data + 8, expected, sizeof(expected)
        ) == 0
    );

    memset(data, 0xa5, sizeof(data));

    records[2].destination_offset = 24;

    report("Last patch outside buffer rolls back all writes",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_OFFSET,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].destination_address = 0x403018;

    report("Address mismatch preserves every byte",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_ADDRESS_MISMATCH,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].destination_global_section = 99;

    report("Incorrect global section rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_BUFFER,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].consumer_id = 2;

    report("Missing final destination buffer rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_MISSING_BUFFER,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].provider_id = 0;

    report("Invalid import provider rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_PATCH,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].destination_address = 0x403011;

    report("Unaligned import address rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_PATCH,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].destination_offset = 17;

    report("Unaligned import offset rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_PATCH,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].kind = (ueec_patch_kind)99;

    report("Invalid patch kind rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_INVALID_PATCH,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[2].destination_address =
        records[1].destination_address;

    report("Overlapping patches rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_OVERLAP,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    records[1] = original[2];
    records[2] = original[1];

    report("Unsorted patch plan rejected",
        rejects(
            &plan, &buffer, 1,
            UEEC_APPLY_OVERLAP,
            data, sizeof(data)
        )
    );

    memcpy(records, original, sizeof(records));

    ueec_patch_buffer changed = buffer;

    changed.size = 23;

    report("Truncated destination buffer rejected",
        rejects(
            &plan, &changed, 1,
            UEEC_APPLY_INVALID_OFFSET,
            data, sizeof(data)
        )
    );

    changed = buffer;
    changed.data = NULL;

    report("NULL destination storage rejected",
        rejects(
            &plan, &changed, 1,
            UEEC_APPLY_INVALID_BUFFER,
            data, sizeof(data)
        )
    );

    changed = buffer;
    changed.size = 0;

    report("Zero-sized buffer rejected",
        rejects(
            &plan, &changed, 1,
            UEEC_APPLY_INVALID_BUFFER,
            data, sizeof(data)
        )
    );

    changed = buffer;
    changed.address = UINT64_MAX - 6;

    report("Numeric buffer range overflow rejected",
        rejects(
            &plan, &changed, 1,
            UEEC_APPLY_OVERFLOW,
            data, sizeof(data)
        )
    );

    report("Missing buffer collection rejected",
        rejects(
            &plan, NULL, 0,
            UEEC_APPLY_MISSING_BUFFER,
            data, sizeof(data)
        )
    );

    report("Invalid NULL buffer argument rejected",
        rejects(
            &plan, NULL, 1,
            UEEC_APPLY_INVALID_ARGUMENT,
            data, sizeof(data)
        )
    );

    ueec_patch_buffer pair[2] = {
        buffer,
        {
            .consumer_id = 1,
            .local_section = 3,
            .global_section = 3,
            .address = 0x403008,
            .data = data + 32,
            .size = 8
        }
    };

    report("Overlapping numeric buffer ranges rejected",
        rejects(
            &plan, pair, 2,
            UEEC_APPLY_OVERLAP,
            data, sizeof(data)
        )
    );

    pair[1].address = 0x600000;
    pair[1].data = data + 16;

    report("Overlapping host memory buffers rejected",
        rejects(
            &plan, pair, 2,
            UEEC_APPLY_OVERLAP,
            data, sizeof(data)
        )
    );

    pair[1].data = data + 32;
    pair[1].consumer_id = 0;

    report("Duplicate buffer identity rejected",
        rejects(
            &plan, pair, 2,
            UEEC_APPLY_INVALID_BUFFER,
            data, sizeof(data)
        )
    );

    /*
     * Different packages may have identical section
     * identifiers but distinct memory allocations.
     */

    pair[0] = buffer;
    pair[0].size = 8;

    pair[1] = buffer;
    pair[1].consumer_id = 1;
    pair[1].data = data + 16;
    pair[1].size = 8;
    pair[1].address = 0x600000;

    records[0] = original[0];

    records[1] = original[0];
    records[1].consumer_id = 1;
    records[1].provider_id = 1;
    records[1].destination_address = 0x600000;
    records[1].value = 0x500010;

    plan.count = 2;

    ueec_patch_buffer reversed[2] = {
        pair[1], pair[0]
    };

    report("Apply patches to two independent packages",
        ueec_patch_apply(
            &plan, reversed, 2
        ) == UEEC_APPLY_OK &&
        memcmp(data + 8, expected, 8) == 0 &&
        memcmp(data + 16, expected + 16, 8) == 0
    );

    /*
     * ABS64 local relocations may be unaligned.
     */

    memset(data, 0xa5, sizeof(data));

    records[0] = original[0];

    records[0].destination_offset = 1;
    records[0].destination_address = 0x403001;

    plan.count = 1;

    report("Unaligned local ABS64 write accepted",
        ueec_patch_apply(
            &plan, &buffer, 1
        ) == UEEC_APPLY_OK &&
        memcmp(data + 9, expected, 8) == 0 &&
        data[8] == 0xa5 &&
        data[17] == 0xa5
    );

    memset(data, 0xa5, sizeof(data));

    records[0] = original[0];

    changed = buffer;
    changed.address = UINT64_MAX - 7;
    changed.size = 8;

    records[0].destination_address = UINT64_MAX - 7;

    report("Maximum representable destination accepted",
        ueec_patch_apply(
            &plan, &changed, 1
        ) == UEEC_APPLY_OK &&
        memcmp(data + 8, expected, 8) == 0
    );

    memset(data, 0xa5, sizeof(data));

    ueec_patch_plan malformed = {
        .count = SIZE_MAX,
        .patches = records
    };

    report("Extreme patch count rejected",
        rejects(
            &malformed, &buffer, 1,
            UEEC_APPLY_OVERFLOW,
            data, sizeof(data)
        )
    );

    report("NULL plan rejected",
        rejects(
            NULL, &buffer, 1,
            UEEC_APPLY_INVALID_ARGUMENT,
            data, sizeof(data)
        )
    );

    ueec_patch_plan empty = {0};

    report("Empty plan accepted",
        ueec_patch_apply(
            &empty, NULL, 0
        ) == UEEC_APPLY_OK
    );

    bool unchanged = true;

    for (size_t i = 0; i < sizeof(data); ++i)
        unchanged = unchanged && data[i] == 0xa5;

    report("Final untouched buffer preserved", unchanged);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
