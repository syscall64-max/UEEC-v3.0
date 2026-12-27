#ifndef UEEC_WIRE_H
#define UEEC_WIRE_H

#include "ueec.h"

typedef enum {
    UEEC_WIRE_OK = 0,
    UEEC_WIRE_INVALID_ARGUMENT,
    UEEC_WIRE_TRUNCATED,
    UEEC_WIRE_INVALID_MAGIC,
    UEEC_WIRE_UNSUPPORTED_VERSION,
    UEEC_WIRE_UNSUPPORTED_FORMAT,
    UEEC_WIRE_INVALID_ENDIAN,
    UEEC_WIRE_VALUE_OVERFLOW,
    UEEC_WIRE_INVALID_SECTION_SIZE,
    UEEC_WIRE_INVALID_COUNTS,
    UEEC_WIRE_INVALID_SECTION_TYPE,
    UEEC_WIRE_INVALID_MAPPING,
    UEEC_WIRE_OUT_OF_MEMORY,
    UEEC_WIRE_INVALID_NAME_LENGTH,
    UEEC_WIRE_INVALID_NAME_INDEX,
    UEEC_WIRE_INVALID_NAME_DATA,
    UEEC_WIRE_INVALID_HEADER_SECTION,
    UEEC_WIRE_INVALID_PAYLOAD,
    UEEC_WIRE_INVALID_ENTRY,
    UEEC_WIRE_INVALID_SECTION_INDEX,
    UEEC_WIRE_TRAILING_DATA
} ueec_wire_status;

ueec_wire_status ueec_format_width(
    uint8_t format,
    size_t *width
);

ueec_wire_status ueec_wire_encode_header(
    uint8_t *data,
    size_t size,
    const ueec_hdr *header
);

ueec_wire_status ueec_wire_decode_header(
    const uint8_t *data,
    size_t size,
    ueec_hdr *result
);

ueec_wire_status ueec_wire_encode_package(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    const ueec_package_hdr *header
);

ueec_wire_status ueec_wire_decode_package(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_package_hdr *result
);

ueec_wire_status ueec_wire_encode_package_info(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    const ueec_package_info *info
);

ueec_wire_status ueec_wire_decode_package_info(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_package_info *result
);

ueec_wire_status ueec_wire_section_header_size(
    uint8_t format,
    size_t *result
);

ueec_wire_status ueec_wire_encode_section_header(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    uint8_t format,
    const ueec_sh64 *header
);

ueec_wire_status ueec_wire_decode_section_header(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    uint8_t format,
    ueec_sh64 *result
);

ueec_wire_status ueec_wire_encode_name_index(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    uint16_t index
);

ueec_wire_status ueec_wire_decode_name_index(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    uint16_t *result
);

#endif
