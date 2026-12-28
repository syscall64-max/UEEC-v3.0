#ifndef UEEC_DEPENDENCY_GRAPH_H
#define UEEC_DEPENDENCY_GRAPH_H

#include "ueec_registry.h"

#define UEEC_DEPENDENCY_ROOT 0u

#define UEEC_DEPENDENCY_MAX_NODES \
    (UEEC_REGISTRY_CAPACITY + 1u)

typedef enum {
    UEEC_DEPENDENCY_OK = 0,
    UEEC_DEPENDENCY_INVALID_ARGUMENT,
    UEEC_DEPENDENCY_INVALID_NODE,
    UEEC_DEPENDENCY_CYCLE,
    UEEC_DEPENDENCY_MISSING_LIBRARY,
    UEEC_DEPENDENCY_INVALID_METADATA,
    UEEC_DEPENDENCY_OUT_OF_MEMORY
} ueec_dependency_status;

typedef struct {
    size_t library_count;

    uint8_t edges
        [UEEC_DEPENDENCY_MAX_NODES]
        [UEEC_DEPENDENCY_MAX_NODES];

} ueec_dependency_graph;

typedef struct {
    size_t count;

    ueec_registry_id ids[
        UEEC_REGISTRY_CAPACITY
    ];

} ueec_dependency_order;

ueec_dependency_status ueec_dependency_graph_init(
    ueec_dependency_graph *graph,
    size_t library_count
);

ueec_dependency_status ueec_dependency_graph_add(
    ueec_dependency_graph *graph,
    ueec_registry_id consumer,
    ueec_registry_id provider
);

ueec_dependency_status ueec_dependency_sort(
    const ueec_dependency_graph *graph,
    ueec_dependency_order *result
);

#endif
