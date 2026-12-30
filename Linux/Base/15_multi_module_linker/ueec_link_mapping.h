#ifndef UEEC_LINK_MAPPING_H
#define UEEC_LINK_MAPPING_H

#include "ueec_link_input.h"
#include "ueec_writer.h"

typedef enum {
    UEEC_LINK_MAPPING_OK = 0,
    UEEC_LINK_MAPPING_INVALID_ARGUMENT,
    UEEC_LINK_MAPPING_INVALID_INPUT,
    UEEC_LINK_MAPPING_OVERFLOW,
    UEEC_LINK_MAPPING_OUT_OF_MEMORY
} ueec_link_mapping_status;

typedef struct {
    size_t package_count;

    ueec_package_hdr *packages;

    size_t mapping_count;

    ueec_package_info *mappings;

    size_t section_count;

    ueec_writer_section *sections;

} ueec_link_mapping;

/*
 * Inputs must have been successfully validated
 * by ueec_link_input_read().
 *
 * Input order determines output package order.
 *
 * Local section order is preserved.
 * Global section indexes are assigned sequentially.
 *
 * The plan owns its arrays but borrows payloads.
 *
 * Section zero is a HEADER placeholder.
 * Its sizes are calculated during container construction.
 *
 * Result must be zero-initialized.
 * Output remains unchanged on failure.
 */

ueec_link_mapping_status ueec_link_mapping_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_mapping *result
);

void ueec_link_mapping_destroy(
    ueec_link_mapping *mapping
);

#endif
