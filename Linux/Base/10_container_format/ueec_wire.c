#include "ueec_wire.h"

#include <string.h>

static const uint8_t magic[UEEC_MAGIC_SIZE] =
    UEEC_MAGIC_INIT;

static uint16_t read_u16(
    const uint8_t *data,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE)
        return (uint16_t)(
            (uint16_t)data[0] |
            ((uint16_t)data[1] << 8)
        );

    return (uint16_t)(
        ((uint16_t)data[0] << 8) |
        (uint16_t)data[1]
    );
}

static void write_u16(
    uint8_t *data,
    uint16_t value,
    uint8_t endian
)
{
    if (endian == UEEC_ENDIAN_LITTLE) {
        data[0] = (uint8_t)value;
        data[1] = (uint8_t)(value >> 8);
    } else {
        data[0] = (uint8_t)(value >> 8);
        data[1] = (uint8_t)value;
    }
}

ueec_wire_status ueec_format_width(
    uint8_t format,
    size_t *width
)
{
    if (!width)
        return UEEC_WIRE_INVALID_ARGUMENT;

    switch (format) {
    case UEEC_FORMAT_16:
        *width = 2;
        return UEEC_WIRE_OK;

    case UEEC_FORMAT_32:
        *width = 4;
        return UEEC_WIRE_OK;

    case UEEC_FORMAT_64:
        *width = 8;
        return UEEC_WIRE_OK;

    default:
        return UEEC_WIRE_UNSUPPORTED_FORMAT;
    }
}

ueec_wire_status ueec_wire_encode_header(
    uint8_t *data,
    size_t size,
    const ueec_hdr *header
)
{
    if (!data || !header)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_FILE_HEADER_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (memcmp(header->magic, magic,
               UEEC_MAGIC_SIZE) != 0)
        return UEEC_WIRE_INVALID_MAGIC;

    if (header->version != UEEC_VERSION)
        return UEEC_WIRE_UNSUPPORTED_VERSION;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(header->format, &width);

    if (status != UEEC_WIRE_OK)
        return status;

    uint8_t bytes[UEEC_FILE_HEADER_SIZE];

    memcpy(bytes, magic, UEEC_MAGIC_SIZE);

    bytes[4] = (uint8_t)(
        header->version | (header->endian << 7)
    );

    bytes[5] = header->format;

    write_u16(bytes + 6,
              header->packages,
              header->endian);

    write_u16(bytes + 8,
              header->names,
              header->endian);

    memcpy(data, bytes, sizeof(bytes));

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_decode_header(
    const uint8_t *data,
    size_t size,
    ueec_hdr *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_FILE_HEADER_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (memcmp(data, magic, UEEC_MAGIC_SIZE) != 0)
        return UEEC_WIRE_INVALID_MAGIC;

    uint8_t version = data[4] & 0x7fu;
    uint8_t endian = data[4] >> 7;

    if (version != UEEC_VERSION)
        return UEEC_WIRE_UNSUPPORTED_VERSION;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(data[5], &width);

    if (status != UEEC_WIRE_OK)
        return status;

    ueec_hdr header = {0};

    memcpy(header.magic, magic, UEEC_MAGIC_SIZE);

    header.version = version;
    header.endian = endian;
    header.format = data[5];

    header.packages = read_u16(data + 6, endian);
    header.names = read_u16(data + 8, endian);

    *result = header;

    return UEEC_WIRE_OK;
}

static uint64_t read_uint(
    const uint8_t *data,
    size_t width,
    uint8_t endian
)
{
    uint64_t value = 0;

    if (endian == UEEC_ENDIAN_LITTLE) {
        for (size_t i = 0; i < width; ++i)
            value |= (uint64_t)data[i] << (8 * i);
    } else {
        for (size_t i = 0; i < width; ++i)
            value = (value << 8) | data[i];
    }

    return value;
}

static void write_uint(
    uint8_t *data,
    size_t width,
    uint64_t value,
    uint8_t endian
)
{
    for (size_t i = 0; i < width; ++i) {
        size_t index =
            endian == UEEC_ENDIAN_LITTLE
            ? i : width - 1 - i;

        data[index] = (uint8_t)value;
        value >>= 8;
    }
}

ueec_wire_status ueec_wire_encode_package(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    const ueec_package_hdr *header
)
{
    if (!data || !header)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_PACKAGE_HEADER_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    uint64_t value =
        ((uint64_t)header->encode        << 0)  |
        ((uint64_t)header->kernel_mode   << 1)  |
        ((uint64_t)header->user_mode     << 2)  |
        ((uint64_t)header->program       << 3)  |
        ((uint64_t)header->library       << 4)  |
        ((uint64_t)header->console       << 5)  |
        ((uint64_t)header->service       << 6)  |
        ((uint64_t)header->machine_type  << 7)  |
        ((uint64_t)header->machine       << 15) |
        ((uint64_t)header->system_type   << 27) |
        ((uint64_t)header->system        << 31) |
        ((uint64_t)header->section_count << 42);

    write_uint(
        data,
        UEEC_PACKAGE_HEADER_SIZE,
        value,
        endian
    );

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_decode_package(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_package_hdr *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_PACKAGE_HEADER_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    uint64_t value = read_uint(
        data,
        UEEC_PACKAGE_HEADER_SIZE,
        endian
    );

    ueec_package_hdr header = {0};

    header.encode        = (value >> 0)  & 0x001u;
    header.kernel_mode   = (value >> 1)  & 0x001u;
    header.user_mode     = (value >> 2)  & 0x001u;
    header.program       = (value >> 3)  & 0x001u;
    header.library       = (value >> 4)  & 0x001u;
    header.console       = (value >> 5)  & 0x001u;
    header.service       = (value >> 6)  & 0x001u;
    header.machine_type  = (value >> 7)  & 0x0ffu;
    header.machine       = (value >> 15) & 0xfffu;
    header.system_type   = (value >> 27) & 0x00fu;
    header.system        = (value >> 31) & 0x7ffu;
    header.section_count = (value >> 42) & 0x03fu;

    *result = header;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_encode_package_info(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    const ueec_package_info *info
)
{
    if (!data || !info)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_PACKAGE_INFO_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    uint8_t bytes[UEEC_PACKAGE_INFO_SIZE];

    write_u16(bytes, info->package, endian);
    write_uint(bytes + 2, 4, info->section, endian);

    memcpy(data, bytes, sizeof(bytes));

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_decode_package_info(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    ueec_package_info *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < UEEC_PACKAGE_INFO_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    ueec_package_info info = {
        .package = read_u16(data, endian),
        .section = (uint32_t)read_uint(
            data + 2, 4, endian
        )
    };

    *result = info;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_section_header_size(
    uint8_t format,
    size_t *result
)
{
    if (!result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(format, &width);

    if (status != UEEC_WIRE_OK)
        return status;

    *result = 2 + 2 * width;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_encode_section_header(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    uint8_t format,
    const ueec_sh64 *header
)
{
    if (!data || !header)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(format, &width);

    if (status != UEEC_WIRE_OK)
        return status;

    size_t required = 2 + 2 * width;

    if (size < required)
        return UEEC_WIRE_TRUNCATED;

    if (header->data_size > header->section_size)
        return UEEC_WIRE_INVALID_SECTION_SIZE;

    uint64_t maximum =
        width == 2 ? UINT16_MAX :
        width == 4 ? UINT32_MAX :
        UINT64_MAX;

    if (header->section_size > maximum ||
        header->data_size > maximum)
        return UEEC_WIRE_VALUE_OVERFLOW;

    uint8_t bytes[UEEC_SH64_SIZE];

    write_u16(bytes, header->type, endian);

    write_uint(bytes + 2,
               width,
               header->section_size,
               endian);

    write_uint(bytes + 2 + width,
               width,
               header->data_size,
               endian);

    memcpy(data, bytes, required);

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_decode_section_header(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    uint8_t format,
    ueec_sh64 *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(format, &width);

    if (status != UEEC_WIRE_OK)
        return status;

    if (size < 2 + 2 * width)
        return UEEC_WIRE_TRUNCATED;

    ueec_sh64 header = {
        .type = read_u16(data, endian),
        .section_size = read_uint(
            data + 2, width, endian
        ),
        .data_size = read_uint(
            data + 2 + width, width, endian
        )
    };

    if (header.data_size > header.section_size)
        return UEEC_WIRE_INVALID_SECTION_SIZE;

    *result = header;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_encode_name_index(
    uint8_t *data,
    size_t size,
    uint8_t endian,
    uint16_t index
)
{
    if (!data)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < 2)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    write_u16(data, index, endian);

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_wire_decode_name_index(
    const uint8_t *data,
    size_t size,
    uint8_t endian,
    uint16_t *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (size < 2)
        return UEEC_WIRE_TRUNCATED;

    if (endian != UEEC_ENDIAN_LITTLE &&
        endian != UEEC_ENDIAN_BIG)
        return UEEC_WIRE_INVALID_ENDIAN;

    *result = read_u16(data, endian);

    return UEEC_WIRE_OK;
}
