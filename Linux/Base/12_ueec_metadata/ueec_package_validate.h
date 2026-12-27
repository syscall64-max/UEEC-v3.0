#ifndef UEEC_PACKAGE_VALIDATE_H
#define UEEC_PACKAGE_VALIDATE_H

#include "ueec_validate_records.h"

typedef struct {
    size_t relocation_sections;
    size_t relocation_records;

    size_t export_sections;
    size_t export_records;

    size_t import_sections;
    size_t import_libraries;
    size_t import_records;

} ueec_package_validation_summary;

/*
 * Initial Linux x86-64 validation profile.
 *
 * The package view must reference a validated
 * Stage 10 container.
 *
 * The input is not modified.
 */

ueec_meta_status ueec_validate_package_metadata(
    const ueec_package_view *package,
    ueec_package_validation_summary *result
);

#endif
