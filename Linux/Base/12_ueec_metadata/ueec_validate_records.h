#ifndef UEEC_VALIDATE_RECORDS_H
#define UEEC_VALIDATE_RECORDS_H

#include "ueec_package_view.h"
#include "ueec_reloc_decode.h"
#include "ueec_export_decode.h"
#include "ueec_import_decode.h"

typedef struct {
    uint32_t global_section;
    uint64_t offset;
    uint64_t width;
} ueec_patch_span;

ueec_meta_status ueec_validate_x86_64_profile(
    const ueec_package_view *package
);

ueec_meta_status ueec_validate_export_reference(
    const ueec_package_view *package,
    const ueec_export_record16 *record
);

ueec_meta_status ueec_validate_abs64_reference(
    const ueec_package_view *package,
    const ueec_flat16_record *record,
    ueec_patch_span *result
);

ueec_meta_status ueec_validate_import_reference64(
    const ueec_package_view *package,
    const ueec_import_record16 *record,
    ueec_patch_span *result
);

/* Sorts the supplied scratch array in place. */

ueec_meta_status ueec_validate_patch_spans(
    ueec_patch_span *spans,
    size_t count
);

#endif
