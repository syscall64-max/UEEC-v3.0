#include "ueec_dependency_graph.h"

#include <string.h>

enum {
    NODE_UNVISITED = 0,
    NODE_ACTIVE,
    NODE_COMPLETED
};

ueec_dependency_status ueec_dependency_graph_init(
    ueec_dependency_graph *graph,
    size_t library_count
)
{
    if (!graph ||
        library_count > UEEC_REGISTRY_CAPACITY)
        return UEEC_DEPENDENCY_INVALID_ARGUMENT;

    memset(graph, 0, sizeof(*graph));

    graph->library_count = library_count;

    return UEEC_DEPENDENCY_OK;
}

ueec_dependency_status ueec_dependency_graph_add(
    ueec_dependency_graph *graph,
    ueec_registry_id consumer,
    ueec_registry_id provider
)
{
    if (!graph ||
        graph->library_count > UEEC_REGISTRY_CAPACITY)
        return UEEC_DEPENDENCY_INVALID_ARGUMENT;

    if (consumer > graph->library_count ||
        provider == UEEC_DEPENDENCY_ROOT ||
        provider > graph->library_count)
        return UEEC_DEPENDENCY_INVALID_NODE;

    graph->edges[consumer][provider] = 1;

    return UEEC_DEPENDENCY_OK;
}

static ueec_dependency_status visit(
    const ueec_dependency_graph *graph,
    ueec_registry_id node,
    uint8_t *state,
    ueec_dependency_order *order
)
{
    if (state[node] == NODE_COMPLETED)
        return UEEC_DEPENDENCY_OK;

    if (state[node] == NODE_ACTIVE)
        return UEEC_DEPENDENCY_CYCLE;

    state[node] = NODE_ACTIVE;

    for (size_t i = 1;
         i <= graph->library_count;
         ++i) {

        if (!graph->edges[node][i])
            continue;

        ueec_dependency_status status =
            visit(
                graph,
                (ueec_registry_id)i,
                state,
                order
            );

        if (status != UEEC_DEPENDENCY_OK)
            return status;
    }

    state[node] = NODE_COMPLETED;

    if (node != UEEC_DEPENDENCY_ROOT) {

        order->ids[order->count++] = node;
    }

    return UEEC_DEPENDENCY_OK;
}

ueec_dependency_status ueec_dependency_sort(
    const ueec_dependency_graph *graph,
    ueec_dependency_order *result
)
{
    if (!graph || !result ||
        graph->library_count > UEEC_REGISTRY_CAPACITY)
        return UEEC_DEPENDENCY_INVALID_ARGUMENT;

    uint8_t state[
        UEEC_DEPENDENCY_MAX_NODES
    ] = {0};

    ueec_dependency_order order = {0};

    ueec_dependency_status status =
        visit(
            graph,
            UEEC_DEPENDENCY_ROOT,
            state,
            &order
        );

    if (status != UEEC_DEPENDENCY_OK)
        return status;

    *result = order;

    return UEEC_DEPENDENCY_OK;
}
