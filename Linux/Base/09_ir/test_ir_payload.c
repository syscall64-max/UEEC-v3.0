#include "ir_payload.h"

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
    const char *name,
    ueec_ir_payload_kind kind,
    const uint8_t *data,
    size_t file_size,
    uint64_t logical_size,
    ueec_ir_status expected
)
{
    ueec_ir_payload *payload = NULL;

    ueec_ir_status status =
        ueec_ir_payload_create(
            kind,
            data,
            file_size,
            logical_size,
            &payload
        );

    bool ok = status == expected;

    if (expected == UEEC_IR_OK) {

        ueec_ir_payload_view view = {0};

        ok = ok && payload != NULL &&
             ueec_ir_payload_get(payload, &view)
                 == UEEC_IR_OK;

        ok = ok &&
             view.kind == kind &&
             view.file_size == file_size &&
             view.logical_size == logical_size;

        if (file_size != 0) {

            ok = ok &&
                 view.data &&
                 view.data != data &&
                 memcmp(view.data, data,
                        file_size) == 0;

        } else {

            ok = ok && view.data == NULL;
        }

    } else {

        ok = ok && payload == NULL;
    }

    report(name, ok);

    ueec_ir_payload_destroy(&payload);
}

int main(void)
{
    const ueec_ir_payload_kind none =
        UEEC_IR_PAYLOAD_NONE;

    const ueec_ir_payload_kind file =
        UEEC_IR_PAYLOAD_FILE;

    const ueec_ir_payload_kind zero =
        UEEC_IR_PAYLOAD_ZERO_FILL;

    const uint8_t bytes[] = {
        0x48, 0x8D, 0x04, 0x37, 0xC3
    };

    /* Valid representations. */

    check_create("NONE payload",
                 none, NULL, 0, 0,
                 UEEC_IR_OK);

    check_create("FILE payload",
                 file, bytes, sizeof(bytes),
                 sizeof(bytes),
                 UEEC_IR_OK);

    check_create("Empty FILE with NULL",
                 file, NULL, 0, 0,
                 UEEC_IR_OK);

    check_create("Empty FILE with pointer",
                 file, bytes, 0, 0,
                 UEEC_IR_OK);

    check_create("Empty ZERO_FILL",
                 zero, NULL, 0, 0,
                 UEEC_IR_OK);

    check_create("BSS 4096 bytes",
                 zero, NULL, 0, 4096,
                 UEEC_IR_OK);

    check_create("Maximum logical ZERO_FILL",
                 zero, NULL, 0, UINT64_MAX,
                 UEEC_IR_OK);

    /* Invalid representations. */

    check_create("NONE with pointer",
                 none, bytes, 0, 0,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("NONE with file bytes",
                 none, bytes, 1, 0,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("NONE with logical size",
                 none, NULL, 0, 1,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("ZERO_FILL with pointer",
                 zero, bytes, 0, 4096,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("ZERO_FILL with file size",
                 zero, NULL, 1, 4096,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("FILE missing data",
                 file, NULL, 1, 1,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("FILE logical size too small",
                 file, bytes, 5, 4,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("FILE logical size too large",
                 file, bytes, 5, 6,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("Invalid payload kind",
                 (ueec_ir_payload_kind)999,
                 NULL, 0, 0,
                 UEEC_IR_INVALID_PAYLOAD);

    check_create("Payload exceeds limit",
                 file, bytes,
                 UEEC_IR_MAX_PAYLOAD_SIZE + 1,
                 UEEC_IR_MAX_PAYLOAD_SIZE + 1,
                 UEEC_IR_LIMIT_EXCEEDED);

    check_create("Maximum file size rejected",
                 file, bytes, SIZE_MAX, UINT64_MAX,
                 UEEC_IR_LIMIT_EXCEEDED);

    /* Ownership and lifecycle. */

    uint8_t original[] = {1, 2, 3, 4};

    const uint8_t expected[] = {1, 2, 3, 4};

    ueec_ir_payload *payload = NULL;

    ueec_ir_status status =
        ueec_ir_payload_create(
            file,
            original,
            sizeof(original),
            sizeof(original),
            &payload
        );

    report("Create owned payload",
           status == UEEC_IR_OK &&
           payload != NULL);

    ueec_ir_payload_view view = {0};

    status = ueec_ir_payload_get(payload, &view);

    report("Read payload view",
           status == UEEC_IR_OK &&
           view.data &&
           view.data != original &&
           view.file_size == sizeof(original));

    memset(original, 0xFF, sizeof(original));

    report("Independent payload copy",
           view.data &&
           view.file_size == sizeof(expected) &&
           memcmp(view.data, expected,
                  sizeof(expected)) == 0);

    ueec_ir_payload *saved = payload;

    status = ueec_ir_payload_create(
        none, NULL, 0, 0, &payload
    );

    report("Occupied output rejected",
           saved &&
           status == UEEC_IR_INVALID_ARGUMENT &&
           payload == saved);

    ueec_ir_payload_destroy(&payload);

    report("Destroy clears payload pointer",
           payload == NULL);

    ueec_ir_payload_destroy(&payload);

    report("Repeated payload destroy",
           payload == NULL);

    ueec_ir_payload_destroy(NULL);

    /* Invalid API arguments. */

    ueec_ir_payload_view sentinel = {
        .kind = zero,
        .data = NULL,
        .file_size = 0,
        .logical_size = 12345
    };

    status = ueec_ir_payload_get(
        NULL, &sentinel
    );

    report("NULL getter leaves output unchanged",
           status == UEEC_IR_INVALID_ARGUMENT &&
           sentinel.kind == zero &&
           sentinel.data == NULL &&
           sentinel.file_size == 0 &&
           sentinel.logical_size == 12345);

    status = ueec_ir_payload_create(
        none, NULL, 0, 0, &payload
    );

    report("NULL getter result",
           status == UEEC_IR_OK &&
           ueec_ir_payload_get(payload, NULL)
               == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_payload_destroy(&payload);

    report("NULL create result",
           ueec_ir_payload_create(
               none, NULL, 0, 0, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
