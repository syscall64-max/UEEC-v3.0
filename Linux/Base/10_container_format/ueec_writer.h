#ifndef UEEC_WRITER_H
#define UEEC_WRITER_H

#include "ueec_layout.h"
#include "ueec_mapping.h"
#include "ueec_names.h"
#include "ueec_storage.h"

typedef struct {
    ueec_sh64 header;

    const uint8_t *payload;
    size_t payload_size;

} ueec_writer_section;

typedef struct {
    ueec_hdr header;

    const ueec_package_hdr *packages;
    size_t package_count;

    const ueec_package_info *mappings;
    size_t mapping_count;

    const ueec_writer_section *sections;
    size_t section_count;

    const uint8_t *name_lengths;
    size_t name_count;

    const uint16_t *name_indexes;
    size_t name_index_count;

    const uint8_t *name_data;
    size_t name_data_size;

} ueec_writer_input;

typedef struct {
    ueec_container_layout layout;
    size_t file_size;
} ueec_writer_plan;

ueec_wire_status ueec_prepare_container(
    const ueec_writer_input *input,
    ueec_writer_plan *result
);

ueec_wire_status ueec_write_container(
    const ueec_writer_input *input,
    uint8_t *data,
    size_t capacity,
    size_t *written
);

#endif
