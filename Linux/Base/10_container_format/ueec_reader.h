#ifndef UEEC_READER_H
#define UEEC_READER_H

#include "ueec_layout.h"
#include "ueec_mapping.h"
#include "ueec_names.h"
#include "ueec_storage.h"

typedef struct {
    ueec_hdr header;
    ueec_container_layout layout;

    size_t mapping_count;
    size_t section_count;
    size_t name_data_size;

} ueec_reader_metadata;

ueec_wire_status ueec_read_metadata(
    const uint8_t *data,
    size_t size,
    ueec_reader_metadata *result
);

typedef struct {
    const uint8_t *data;
    size_t size;
    ueec_reader_metadata metadata;
} ueec_reader_view;

typedef struct {
    ueec_sh64 header;
    ueec_section_storage storage;

    size_t file_offset;
    const uint8_t *payload;

} ueec_reader_section;

ueec_wire_status ueec_read_container(
    const uint8_t *data,
    size_t size,
    ueec_reader_view *result
);

ueec_wire_status ueec_read_section(
    const ueec_reader_view *view,
    size_t index,
    ueec_reader_section *result
);

typedef struct {
    size_t next_index;
    size_t file_cursor;
} ueec_section_iterator;

ueec_wire_status ueec_read_next_section(
    const ueec_reader_view *view,
    ueec_section_iterator *iterator,
    ueec_reader_section *result
);

#endif
