#ifndef UEEC_DEPENDENCY_BUILD_H
#define UEEC_DEPENDENCY_BUILD_H

#include "ueec_dependency_graph.h"
#include "ueec_import_decode.h"

/*
 * Builds the dependency graph reachable from root.
 *
 * All package views and their underlying buffers
 * must remain valid and unchanged.
 *
 * Missing dependencies and cycles are rejected.
 *
 * Both outputs remain unchanged on failure.
 */
ueec_dependency_status ueec_dependency_build(
    const ueec_registry *registry,
    const ueec_package_view *root,
    ueec_dependency_graph *result_graph,
    ueec_dependency_order *result_order
);

#endif
