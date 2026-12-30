#ifndef UEEC_LINK_INPUT_H
#define UEEC_LINK_INPUT_H

#include "ueec_package_validate.h"

typedef enum {
    UEEC_LINK_INPUT_OK = 0,
    UEEC_LINK_INPUT_INVALID_ARGUMENT,
    UEEC_LINK_INPUT_INVALID_CONTAINER,
    UEEC_LINK_INPUT_UNSUPPORTED_PACKAGE_COUNT,
    UEEC_LINK_INPUT_UNSUPPORTED_TARGET,
    UEEC_LINK_INPUT_SHARED_SECTIONS,
    UEEC_LINK_INPUT_INVALID_NAME,
    UEEC_LINK_INPUT_INVALID_METADATA,
    UEEC_LINK_INPUT_OUT_OF_MEMORY
} ueec_link_input_status;

typedef struct {
    ueec_reader_view container;

    ueec_package_view package;

    ueec_package_validation_summary summary;

} ueec_link_input;

/*
 * Initial single-package Linux x86-64 profile.
 *
 * Both decoded views borrow the input buffer.
 * The caller must preserve that buffer unchanged.
 *
 * No input bytes are modified.
 * Output remains unchanged on failure.
 */

ueec_link_input_status ueec_link_input_read(
    const uint8_t *data,
    size_t size,
    ueec_link_input *result
);

#endif
