#include "ueec_dependency_graph.h"

#include <stdio.h>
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

static bool init(
    ueec_dependency_graph *graph,
    size_t count
)
{
    return ueec_dependency_graph_init(
        graph, count
    ) == UEEC_DEPENDENCY_OK;
}

static bool edge(
    ueec_dependency_graph *graph,
    ueec_registry_id consumer,
    ueec_registry_id provider
)
{
    return ueec_dependency_graph_add(
        graph, consumer, provider
    ) == UEEC_DEPENDENCY_OK;
}

static bool matches(
    const ueec_dependency_graph *graph,
    const ueec_registry_id *expected,
    size_t count
)
{
    ueec_dependency_order order;

    return ueec_dependency_sort(
               graph, &order
           ) == UEEC_DEPENDENCY_OK &&
           order.count == count &&
           (
               count == 0 ||
               memcmp(
                   order.ids,
                   expected,
                   count * sizeof(*expected)
               ) == 0
           );
}

static bool rejects_cycle(
    const ueec_dependency_graph *graph
)
{
    ueec_dependency_order order;

    order.count = 777;

    for (size_t i = 0;
         i < UEEC_REGISTRY_CAPACITY;
         ++i)
        order.ids[i] = UINT16_MAX;

    if (ueec_dependency_sort(
            graph, &order
        ) != UEEC_DEPENDENCY_CYCLE ||
        order.count != 777)
        return false;

    for (size_t i = 0;
         i < UEEC_REGISTRY_CAPACITY;
         ++i) {

        if (order.ids[i] != UINT16_MAX)
            return false;
    }

    return true;
}

int main(void)
{
    ueec_dependency_graph graph;

    report("Empty dependency graph",
        init(&graph, 0) &&
        matches(&graph, NULL, 0)
    );

    report("Registered but unused libraries",
        init(&graph, 3) &&
        matches(&graph, NULL, 0)
    );

    const ueec_registry_id direct[] = {1};

    report("Single direct dependency",
        init(&graph, 1) &&
        edge(&graph, 0, 1) &&
        matches(&graph, direct, 1)
    );

    report("Repeated dependency remains unique",
        edge(&graph, 0, 1) &&
        edge(&graph, 0, 1) &&
        matches(&graph, direct, 1)
    );

    const ueec_registry_id chain[] = {3, 2, 1};

    report("Transitive dependency chain",
        init(&graph, 3) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 1, 2) &&
        edge(&graph, 2, 3) &&
        matches(&graph, chain, 3)
    );

    const ueec_registry_id diamond[] = {3, 1, 2};

    report("Shared dependency in diamond graph",
        init(&graph, 3) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 0, 2) &&
        edge(&graph, 1, 3) &&
        edge(&graph, 2, 3) &&
        matches(&graph, diamond, 3)
    );

    const ueec_registry_id independent[] = {1, 2, 3};

    report("Deterministic independent ordering",
        init(&graph, 3) &&
        edge(&graph, 0, 3) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 0, 2) &&
        matches(&graph, independent, 3)
    );

    report("Unreachable cycle ignored",
        init(&graph, 3) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 2, 3) &&
        edge(&graph, 3, 2) &&
        matches(&graph, direct, 1)
    );

    report("Self-dependency rejected",
        init(&graph, 1) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 1, 1) &&
        rejects_cycle(&graph)
    );

    report("Two-library cycle rejected",
        init(&graph, 2) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 1, 2) &&
        edge(&graph, 2, 1) &&
        rejects_cycle(&graph)
    );

    report("Transitive cycle rejected",
        init(&graph, 4) &&
        edge(&graph, 0, 1) &&
        edge(&graph, 1, 2) &&
        edge(&graph, 2, 3) &&
        edge(&graph, 3, 4) &&
        edge(&graph, 4, 2) &&
        rejects_cycle(&graph)
    );

    report("Invalid consumer rejected",
        ueec_dependency_graph_add(
            &graph, 5, 1
        ) == UEEC_DEPENDENCY_INVALID_NODE
    );

    report("Invalid provider rejected",
        ueec_dependency_graph_add(
            &graph, 0, 5
        ) == UEEC_DEPENDENCY_INVALID_NODE
    );

    report("Root cannot be a library provider",
        ueec_dependency_graph_add(
            &graph, 1, 0
        ) == UEEC_DEPENDENCY_INVALID_NODE
    );

    report("NULL graph rejected by add",
        ueec_dependency_graph_add(
            NULL, 0, 1
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    ueec_dependency_order order;

    report("NULL graph rejected by sort",
        ueec_dependency_sort(
            NULL, &order
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    report("NULL result rejected",
        ueec_dependency_sort(
            &graph, NULL
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    report("Excessive registry capacity rejected",
        ueec_dependency_graph_init(
            &graph, UEEC_REGISTRY_CAPACITY + 1
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT &&
        graph.library_count == 4 &&
        rejects_cycle(&graph)
    );

    report("NULL graph rejected by initialization",
        ueec_dependency_graph_init(
            NULL, 1
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    bool maximum_ok = init(
        &graph, UEEC_REGISTRY_CAPACITY
    );

    ueec_registry_id maximum_order[
        UEEC_REGISTRY_CAPACITY
    ];

    for (size_t i = 0;
         i < UEEC_REGISTRY_CAPACITY;
         ++i) {

        maximum_ok = maximum_ok &&
            edge(
                &graph,
                (ueec_registry_id)i,
                (ueec_registry_id)(i + 1)
            );

        maximum_order[i] =
            (ueec_registry_id)(
                UEEC_REGISTRY_CAPACITY - i
            );
    }

    report("Maximum 128-library dependency chain",
        maximum_ok &&
        matches(
            &graph,
            maximum_order,
            UEEC_REGISTRY_CAPACITY
        )
    );

    report("Maximum-depth cycle rejected",
        maximum_ok &&
        edge(
            &graph,
            UEEC_REGISTRY_CAPACITY,
            1
        ) &&
        rejects_cycle(&graph)
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}
