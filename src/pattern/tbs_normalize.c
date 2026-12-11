#include "tbs_internal.h"

tbs_status_t tbs_normalize_pattern(
    tbs_byte_t *bytes,
    size_t length,
    uint8_t **out_values,
    uint8_t **out_masks
) {
    uint8_t *values;
    uint8_t *masks;

    if (bytes == NULL || length == 0 || out_values == NULL || out_masks == NULL) {
        return tbs_status_invalid_argument;
    }

    *out_values = NULL;
    *out_masks = NULL;

    values = (uint8_t *)tbs_malloc(length);
    if (values == NULL) {
        return tbs_status_out_of_memory;
    }

    masks = (uint8_t *)tbs_malloc(length);
    if (masks == NULL) {
        tbs_free(values);
        return tbs_status_out_of_memory;
    }

    for (size_t i = 0; i < length; ++i) {
        bytes[i].value &= bytes[i].mask;
        values[i] = bytes[i].value;
        masks[i] = bytes[i].mask;
    }

    *out_values = values;
    *out_masks = masks;
    return tbs_status_success;
}
