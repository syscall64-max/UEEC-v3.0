#include "ueec_reader.h"

#include <stdbool.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static const char *status_string(ueec_wire_status status)
{
    switch (status) {
    case UEEC_WIRE_OK:
        return "Success";
    case UEEC_WIRE_INVALID_ARGUMENT:
        return "Invalid argument";
    case UEEC_WIRE_TRUNCATED:
        return "Truncated container";
    case UEEC_WIRE_INVALID_MAGIC:
        return "Invalid magic";
    case UEEC_WIRE_UNSUPPORTED_VERSION:
        return "Unsupported version";
    case UEEC_WIRE_UNSUPPORTED_FORMAT:
        return "Unsupported format";
    case UEEC_WIRE_INVALID_ENDIAN:
        return "Invalid byte order";
    case UEEC_WIRE_VALUE_OVERFLOW:
        return "Value overflow";
    case UEEC_WIRE_INVALID_SECTION_SIZE:
        return "Invalid section size";
    case UEEC_WIRE_INVALID_COUNTS:
        return "Invalid table counts";
    case UEEC_WIRE_INVALID_SECTION_TYPE:
        return "Invalid section type";
    case UEEC_WIRE_INVALID_MAPPING:
        return "Invalid section mapping";
    case UEEC_WIRE_OUT_OF_MEMORY:
        return "Out of memory";
    case UEEC_WIRE_INVALID_NAME_LENGTH:
        return "Invalid name length";
    case UEEC_WIRE_INVALID_NAME_INDEX:
        return "Invalid name index";
    case UEEC_WIRE_INVALID_NAME_DATA:
        return "Invalid name data";
    case UEEC_WIRE_INVALID_HEADER_SECTION:
        return "Invalid HEADER section";
    case UEEC_WIRE_INVALID_PAYLOAD:
        return "Invalid payload";
    case UEEC_WIRE_INVALID_ENTRY:
        return "Invalid program entry";
    case UEEC_WIRE_INVALID_SECTION_INDEX:
        return "Invalid section index";
    case UEEC_WIRE_TRAILING_DATA:
        return "Unexpected trailing data";
    default:
        return "Unknown error";
    }
}

static const char *section_type_name(uint16_t type)
{
    switch (type) {
    case UEEC_SECTION_HEADER:        return "HEADER";
    case UEEC_SECTION_CODE:          return "CODE";
    case UEEC_SECTION_INIT_DATA:     return "INIT_DATA";
    case UEEC_SECTION_UNINIT_DATA:   return "UNINIT_DATA";
    case UEEC_SECTION_CONSTANT_DATA: return "CONSTANT_DATA";
    case UEEC_SECTION_RELOCATION:    return "RELOCATION";
    case UEEC_SECTION_EXPORT:        return "EXPORT";
    case UEEC_SECTION_IMPORT:        return "IMPORT";
    case UEEC_SECTION_DEBUG:         return "DEBUG";
    case UEEC_SECTION_TLS:           return "TLS";
    case UEEC_SECTION_STACK:         return "STACK";
    case UEEC_SECTION_HEAP:          return "HEAP";
    case UEEC_SECTION_RESOURCE:      return "RESOURCE";
    case UEEC_SECTION_METADATA:      return "METADATA";
    default:                        return "UNKNOWN";
    }
}

static uint8_t *read_file(
    const char *path,
    size_t *result_size
)
{
    FILE *file = fopen(path, "rb");

    if (!file) {
        perror(path);
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    long length = ftell(file);

    if (length < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {

        fclose(file);
        return NULL;
    }

    size_t size = (size_t)length;

    if ((uintmax_t)size != (uintmax_t)length) {
        fclose(file);
        return NULL;
    }

    uint8_t *data = malloc(size ? size : 1);

    if (!data) {
        fclose(file);
        return NULL;
    }

    bool ok = fread(data, 1, size, file) == size;

    if (fgetc(file) != EOF || ferror(file))
        ok = false;

    if (fclose(file) != 0)
        ok = false;

    if (!ok) {
        free(data);
        return NULL;
    }

    *result_size = size;

    return data;
}

static void print_name(
    const uint8_t *data,
    size_t length
)
{
    putchar('"');

    for (size_t i = 0; i < length; ++i) {

        unsigned byte = data[i];

        if (byte == '"' || byte == '\\') {

            putchar('\\');
            putchar((int)byte);

        } else if (byte >= 0x20 && byte <= 0x7e) {

            putchar((int)byte);

        } else {

            printf("\\x%02x", byte);
        }
    }

    putchar('"');
}

static void print_header(const ueec_reader_view *view)
{
    const ueec_reader_metadata *m = &view->metadata;

    size_t width = 0;

    ueec_format_width(m->header.format, &width);

    printf("Magic:          UEEC\n");
    printf("Version:        %u\n",
           (unsigned)m->header.version);
    printf("Byte order:     %s\n",
           m->header.endian == UEEC_ENDIAN_LITTLE
           ? "Little Endian" : "Big Endian");

    printf("Format:         %u (%zu-bit)\n",
           (unsigned)m->header.format, width * 8);

    printf("Packages:       %u\n",
           (unsigned)m->header.packages);
    printf("Names:          %u\n",
           (unsigned)m->header.names);
    printf("Mappings:       %zu\n", m->mapping_count);
    printf("Sections:       %zu\n", m->section_count);
    printf("Metadata size:  %zu\n",
           m->layout.metadata_size);
    printf("File size:      %zu\n", view->size);
}

static bool print_packages(const ueec_reader_view *view)
{
    const ueec_reader_metadata *m = &view->metadata;

    puts("\n=== Packages ===");

    for (size_t i = 0; i < m->header.packages; ++i) {

        ueec_package_hdr package;

        size_t offset =
            m->layout.package_headers_offset +
            i * UEEC_PACKAGE_HEADER_SIZE;

        if (ueec_wire_decode_package(
                view->data + offset,
                view->size - offset,
                m->header.endian,
                &package
            ) != UEEC_WIRE_OK)
            return false;

        uint16_t name_index;

        offset =
            m->layout.package_name_indexes_offset +
            i * 2;

        if (ueec_wire_decode_name_index(
                view->data + offset,
                view->size - offset,
                m->header.endian,
                &name_index
            ) != UEEC_WIRE_OK)
            return false;

        printf("\nPackage %zu\n", i);

        printf("  Name index:   %u\n",
               (unsigned)name_index);

        printf("  Machine type: %u\n",
               (unsigned)package.machine_type);

        printf("  Machine:      %u\n",
               (unsigned)package.machine);

        printf("  System type:  %u\n",
               (unsigned)package.system_type);

        printf("  System:       %u\n",
               (unsigned)package.system);

        printf("  Sections:     %u\n",
               (unsigned)package.section_count + 1);

        printf("  Flags: encode=%u kernel=%u user=%u "
               "program=%u library=%u console=%u "
               "service=%u\n",
               (unsigned)package.encode,
               (unsigned)package.kernel_mode,
               (unsigned)package.user_mode,
               (unsigned)package.program,
               (unsigned)package.library,
               (unsigned)package.console,
               (unsigned)package.service);
    }

    return true;
}

static void print_names(const ueec_reader_view *view)
{
    const ueec_reader_metadata *m = &view->metadata;

    const uint8_t *lengths =
        view->data + m->layout.name_lengths_offset;

    size_t offset = m->layout.name_data_offset;

    puts("\n=== Names ===");

    for (size_t i = 0; i < m->header.names; ++i) {

        printf("Name %zu: ", i);

        print_name(view->data + offset, lengths[i]);

        printf(" (%u bytes)\n", (unsigned)lengths[i]);

        offset += lengths[i];
    }
}

static bool print_mappings(const ueec_reader_view *view)
{
    const ueec_reader_metadata *m = &view->metadata;

    puts("\n=== Section Mapping ===");
    puts("Local section 0: implicit HEADER");

    size_t offset = m->layout.package_info_offset;

    if (m->mapping_count == 0)
        return true;

    uint8_t *local = calloc(
        m->header.packages, sizeof(*local)
    );

    if (!local)
        return false;

    bool ok = true;

    for (size_t i = 0; i < m->mapping_count; ++i) {

        ueec_package_info info;

        if (ueec_wire_decode_package_info(
                view->data + offset,
                view->size - offset,
                m->header.endian,
                &info
            ) != UEEC_WIRE_OK) {

            ok = false;
            break;
        }

        printf("Package %u: local %u -> global %" PRIu32 "\n",
               (unsigned)info.package,
               (unsigned)++local[info.package],
               info.section);

        offset += UEEC_PACKAGE_INFO_SIZE;
    }

    free(local);

    return ok;
}

static bool print_sections(const ueec_reader_view *view)
{
    puts("\n=== Global Sections ===");

    ueec_section_iterator iterator = {0};

    for (size_t i = 0;
         i < view->metadata.section_count;
         ++i) {

        ueec_reader_section section;

        if (ueec_read_next_section(
                view, &iterator, &section
            ) != UEEC_WIRE_OK)
            return false;

        printf("\nSection %zu: %s\n",
               i, section_type_name(section.header.type));

        printf("  Data size:    %" PRIu64 "\n",
               section.header.data_size);

        printf("  Section size: %" PRIu64 "\n",
               section.header.section_size);

        printf("  Padding:      %" PRIu64 "\n",
               section.storage.padding_size);

        printf("  File cursor:  %zu\n",
               section.file_offset);

        printf("  File span:    %" PRIu64 "\n",
               section.storage.file_size);

        printf("  File data:    %" PRIu64 "\n",
               section.storage.file_data_size);

        printf("  Storage:      %s\n",
               section.storage.kind == UEEC_STORAGE_MEMORY
               ? "Memory only"
               : "File-backed");
    }

    return true;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {

        fprintf(stderr, "Usage: %s <ueec-file>\n",
                argv[0]);

        return EXIT_FAILURE;
    }

    size_t size;

    uint8_t *data = read_file(argv[1], &size);

    if (!data) {

        fprintf(stderr, "Unable to read file\n");

        return EXIT_FAILURE;
    }

    ueec_reader_view view;

    ueec_wire_status status =
        ueec_read_container(data, size, &view);

    if (status != UEEC_WIRE_OK) {

        fprintf(stderr, "UEEC error: %s\n",
                status_string(status));

        free(data);

        return EXIT_FAILURE;
    }

    printf("File: %s\n\n", argv[1]);

    print_header(&view);

    bool ok = print_packages(&view);

    if (ok)
        print_names(&view);

    if (ok)
        ok = print_mappings(&view);

    if (ok)
        ok = print_sections(&view);

    if (ok)
        puts("\nContainer validation: PASS");
    else
        fprintf(stderr, "\nInspection failed\n");

    free(data);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
