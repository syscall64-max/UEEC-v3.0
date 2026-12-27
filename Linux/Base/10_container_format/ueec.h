#ifndef UEEC_H
#define UEEC_H

#include <stddef.h>
#include <stdint.h>

#if !defined(__GNUC__) && !defined(__clang__)
#error Unsupported compiler
#endif

#define UEEC_PACKED __attribute__((__packed__))

#define UEEC_MAGIC_SIZE 4u
#define UEEC_MAGIC_INIT { 0x55, 0x45, 0x45, 0x43 }

#define UEEC_VERSION       1u
#define UEEC_ENDIAN_LITTLE 0u
#define UEEC_ENDIAN_BIG    1u

#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define UEEC_HOST_ENDIAN UEEC_ENDIAN_LITTLE
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define UEEC_HOST_ENDIAN UEEC_ENDIAN_BIG
#else
#error Unsupported host byte order
#endif

#define UEEC_FORMAT_16 0u
#define UEEC_FORMAT_32 1u
#define UEEC_FORMAT_64 2u

#define UEEC_FILE_HEADER_SIZE    10u
#define UEEC_PACKAGE_HEADER_SIZE  6u
#define UEEC_PACKAGE_INFO_SIZE    6u

#define UEEC_SH16_SIZE  6u
#define UEEC_SH32_SIZE 10u
#define UEEC_SH64_SIZE 18u

#define UEEC_SECTION_HEADER        UINT16_C(0)
#define UEEC_SECTION_CODE          UINT16_C(1)
#define UEEC_SECTION_INIT_DATA     UINT16_C(2)
#define UEEC_SECTION_UNINIT_DATA   UINT16_C(3)
#define UEEC_SECTION_CONSTANT_DATA UINT16_C(4)
#define UEEC_SECTION_RELOCATION    UINT16_C(5)
#define UEEC_SECTION_EXPORT        UINT16_C(6)
#define UEEC_SECTION_IMPORT        UINT16_C(7)
#define UEEC_SECTION_DEBUG         UINT16_C(8)
#define UEEC_SECTION_TLS           UINT16_C(9)
#define UEEC_SECTION_STACK         UINT16_C(10)
#define UEEC_SECTION_HEAP          UINT16_C(11)
#define UEEC_SECTION_RESOURCE      UINT16_C(12)
#define UEEC_SECTION_METADATA      UINT16_C(13)

#define UEEC_HEADER_SECTION_INDEX UINT32_C(0)

typedef struct UEEC_PACKED {
    uint8_t magic[UEEC_MAGIC_SIZE];

#if UEEC_HOST_ENDIAN == UEEC_ENDIAN_LITTLE
    uint8_t version : 7,
            endian  : 1;
#else
    uint8_t endian  : 1,
            version : 7;
#endif

    uint8_t format;
    uint16_t packages;
    uint16_t names;

} ueec_hdr, *pueec_hdr;


typedef struct UEEC_PACKED {

#if UEEC_HOST_ENDIAN == UEEC_ENDIAN_LITTLE
    uint64_t encode        : 1,
             kernel_mode   : 1,
             user_mode     : 1,
             program       : 1,
             library       : 1,
             console       : 1,
             service       : 1,
             machine_type  : 8,
             machine       : 12,
             system_type   : 4,
             system        : 11,
             section_count : 6;
#else
    uint64_t section_count : 6,
             system        : 11,
             system_type   : 4,
             machine       : 12,
             machine_type  : 8,
             service       : 1,
             console       : 1,
             library       : 1,
             program       : 1,
             user_mode     : 1,
             kernel_mode   : 1,
             encode        : 1;
#endif

} ueec_package_hdr, *pueec_package_hdr;


typedef struct UEEC_PACKED {
    uint16_t package;
    uint32_t section;

} ueec_package_info, *pueec_package_info;


typedef struct UEEC_PACKED {
    uint16_t type;
    uint16_t section_size;
    uint16_t data_size;

} ueec_sh16, *pueec_sh16;


typedef struct UEEC_PACKED {
    uint16_t type;
    uint32_t section_size;
    uint32_t data_size;

} ueec_sh32, *pueec_sh32;


typedef struct UEEC_PACKED {
    uint16_t type;
    uint64_t section_size;
    uint64_t data_size;

} ueec_sh64, *pueec_sh64;


_Static_assert(sizeof(ueec_hdr) == UEEC_FILE_HEADER_SIZE,
               "Invalid File Header size");

_Static_assert(sizeof(ueec_package_hdr) ==
               UEEC_PACKAGE_HEADER_SIZE,
               "Invalid Package Header size");

_Static_assert(sizeof(ueec_package_info) ==
               UEEC_PACKAGE_INFO_SIZE,
               "Invalid Package Info size");

_Static_assert(sizeof(ueec_sh16) == UEEC_SH16_SIZE,
               "Invalid SH16 size");

_Static_assert(sizeof(ueec_sh32) == UEEC_SH32_SIZE,
               "Invalid SH32 size");

_Static_assert(sizeof(ueec_sh64) == UEEC_SH64_SIZE,
               "Invalid SH64 size");

_Static_assert(offsetof(ueec_hdr, format) == 5,
               "Invalid format offset");

_Static_assert(offsetof(ueec_hdr, packages) == 6,
               "Invalid packages offset");

_Static_assert(offsetof(ueec_hdr, names) == 8,
               "Invalid names offset");

#endif
