#include "ueec_link_names.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-48s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void set_name(
    ueec_link_input *input,
    const uint8_t *data,
    size_t length
)
{
    input->package.name = (ueec_name_view) {
        .data = data,
        .length = length
    };
}

static bool empty(
    const ueec_link_names *names
)
{
    return
        names->name_count == 0 &&
        names->lengths == NULL &&
        names->index_count == 0 &&
        names->indexes == NULL &&
        names->data_size == 0 &&
        names->data == NULL;
}

static bool matches(
    const ueec_link_names *names,
    const ueec_link_input *inputs,
    size_t count
)
{
    if (names->name_count != count ||
        names->index_count != count ||
        !names->lengths ||
        !names->indexes ||
        !names->data)
        return false;

    if (ueec_validate_names(
            names->lengths,
            names->name_count,
            names->indexes,
            names->index_count,
            names->data,
            names->data_size
        ) != UEEC_WIRE_OK)
        return false;

    size_t total = 0;

    for (size_t i = 0; i < count; ++i) {

        ueec_name_view view;

        const ueec_name_view *expected =
            &inputs[i].package.name;

        if (names->indexes[i] != i ||
            names->lengths[i] != expected->length)
            return false;

        if (ueec_get_name(
                names->lengths,
                names->name_count,
                names->data,
                names->data_size,
                names->indexes[i],
                &view
            ) != UEEC_WIRE_OK ||
            view.length != expected->length ||
            memcmp(
                view.data,
                expected->data,
                view.length
            ) != 0)
            return false;

        total += view.length;
    }

    return total == names->data_size;
}

static bool check_names(
    const ueec_link_input *inputs,
    size_t count
)
{
    ueec_link_names names = {0};

    bool ok =
        ueec_link_names_build(
            inputs, count, &names
        ) == UEEC_LINK_NAMES_OK &&
        matches(&names, inputs, count);

    ueec_link_names_destroy(&names);

    return ok && empty(&names);
}

static bool rejected(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_names_status expected
)
{
    ueec_link_names names = {0};

    ueec_link_names_status status =
        ueec_link_names_build(
            inputs, count, &names
        );

    bool ok = status == expected &&
              empty(&names);

    ueec_link_names_destroy(&names);

    return ok;
}

int main(void)
{
    uint8_t app[] = "app";
    uint8_t math[] = "math";
    uint8_t utils[] = "utils";

    ueec_link_input inputs[3] = {0};

    set_name(&inputs[0], app, 3);
    set_name(&inputs[1], math, 4);
    set_name(&inputs[2], utils, 5);

    report("Single package name",
        check_names(inputs, 1)
    );

    report("Application and library names",
        check_names(inputs, 2)
    );

    report("Three package names",
        check_names(inputs, 3)
    );

    ueec_link_names names = {0};

    bool built = ueec_link_names_build(
        inputs, 3, &names
    ) == UEEC_LINK_NAMES_OK;

    const uint8_t expected_lengths[] = {
        3, 4, 5
    };

    const uint16_t expected_indexes[] = {
        0, 1, 2
    };

    report("Exact name length table",
        built &&
        memcmp(
            names.lengths,
            expected_lengths,
            sizeof(expected_lengths)
        ) == 0
    );

    report("Exact package name index table",
        built &&
        memcmp(
            names.indexes,
            expected_indexes,
            sizeof(expected_indexes)
        ) == 0
    );

    report("Exact concatenated name data",
        built &&
        names.data_size == 12 &&
        memcmp(
            names.data, "appmathutils", 12
        ) == 0
    );

    app[0] = 'X';

    report("Output owns independent name data",
        built &&
        memcmp(
            names.data, "appmathutils", 12
        ) == 0
    );

    app[0] = 'a';

    report("Nonempty result rejected and preserved",
        built &&
        ueec_link_names_build(
            inputs, 2, &names
        ) == UEEC_LINK_NAMES_INVALID_ARGUMENT &&
        matches(&names, inputs, 3)
    );

    ueec_link_names_destroy(&names);

    report("Destroy resets name table",
        empty(&names)
    );

    ueec_link_names_destroy(&names);
    ueec_link_names_destroy(NULL);

    report("Repeated destroy is safe",
        empty(&names)
    );

    ueec_link_input reverse[] = {
        inputs[2], inputs[1], inputs[0]
    };

    report("Original package order preserved",
        check_names(reverse, 3)
    );

    const uint8_t upper[] = "App";

    ueec_link_input variants[3] = {0};

    set_name(&variants[0], app, 3);
    set_name(&variants[1], upper, 3);

    report("Case-sensitive names remain distinct",
        check_names(variants, 2)
    );

    const uint8_t prefix[] = "ap";

    set_name(&variants[1], prefix, 2);

    report("Prefix names remain distinct",
        check_names(variants, 2)
    );

    const uint8_t binary1[] = {0x80, 0x81};
    const uint8_t binary2[] = {0x80, 0xff};

    set_name(
        &variants[0], binary1, sizeof(binary1)
    );

    set_name(
        &variants[1], binary2, sizeof(binary2)
    );

    report("Non-ASCII name bytes preserved",
        check_names(variants, 2)
    );

    const uint8_t duplicate[] = "app";

    set_name(&variants[0], app, 3);
    set_name(&variants[1], duplicate, 3);

    report("Duplicate names rejected",
        rejected(
            variants, 2,
            UEEC_LINK_NAMES_DUPLICATE_NAME
        )
    );

    set_name(&variants[1], math, 4);
    set_name(&variants[2], duplicate, 3);

    report("Nonadjacent duplicate names rejected",
        rejected(
            variants, 3,
            UEEC_LINK_NAMES_DUPLICATE_NAME
        )
    );

    set_name(&variants[1], app, 3);

    report("Repeated input name pointer rejected",
        rejected(
            variants, 2,
            UEEC_LINK_NAMES_DUPLICATE_NAME
        )
    );

    set_name(&variants[0], NULL, 3);

    report("NULL name data rejected",
        rejected(
            variants, 1,
            UEEC_LINK_NAMES_INVALID_NAME
        )
    );

    set_name(&variants[0], app, 0);

    report("Empty name rejected",
        rejected(
            variants, 1,
            UEEC_LINK_NAMES_INVALID_NAME
        )
    );

    const uint8_t embedded[] = {
        'a', 0, 'b'
    };

    set_name(
        &variants[0],
        embedded,
        sizeof(embedded)
    );

    report("Embedded NUL rejected",
        rejected(
            variants, 1,
            UEEC_LINK_NAMES_INVALID_NAME
        )
    );

    uint8_t maximum[UINT8_MAX + 1u];

    memset(maximum, 'x', sizeof(maximum));

    set_name(
        &variants[0],
        maximum,
        UINT8_MAX
    );

    report("Maximum 255-byte name accepted",
        check_names(variants, 1)
    );

    set_name(
        &variants[0],
        maximum,
        sizeof(maximum)
    );

    report("256-byte name rejected",
        rejected(
            variants, 1,
            UEEC_LINK_NAMES_INVALID_NAME
        )
    );

    report("NULL inputs rejected",
        rejected(
            NULL, 1,
            UEEC_LINK_NAMES_INVALID_ARGUMENT
        )
    );

    report("NULL result rejected",
        ueec_link_names_build(
            inputs, 1, NULL
        ) == UEEC_LINK_NAMES_INVALID_ARGUMENT
    );

    report("Zero name count rejected",
        rejected(
            inputs, 0,
            UEEC_LINK_NAMES_INVALID_ARGUMENT
        )
    );

    report("Excessive name count rejected",
        rejected(
            inputs,
            (size_t)UINT16_MAX + 1,
            UEEC_LINK_NAMES_INVALID_ARGUMENT
        )
    );

    enum { STRESS_COUNT = 128 };

    ueec_link_input *stress = calloc(
        STRESS_COUNT,
        sizeof(*stress)
    );

    char stress_names[STRESS_COUNT][8];

    bool stress_ok = stress != NULL;

    if (stress) {

        for (size_t i = 0;
             i < STRESS_COUNT;
             ++i) {

            int length = snprintf(
                stress_names[i],
                sizeof(stress_names[i]),
                "L%03zu",
                STRESS_COUNT - 1u - i
            );

            if (length != 4) {

                stress_ok = false;
                break;
            }

            set_name(
                &stress[i],
                (const uint8_t *)stress_names[i],
                (size_t)length
            );
        }
    }

    report("128 unique package names",
        stress_ok &&
        check_names(stress, STRESS_COUNT)
    );

    if (stress_ok) {

        stress[STRESS_COUNT - 1].package.name =
            stress[0].package.name;
    }

    report("Duplicate detected among 128 names",
        stress_ok &&
        rejected(
            stress,
            STRESS_COUNT,
            UEEC_LINK_NAMES_DUPLICATE_NAME
        )
    );

    free(stress);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
