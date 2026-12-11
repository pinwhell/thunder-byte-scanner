#include "tbs_internal.h"

#include <string.h>

tbs_status_t tbs_pattern_compile(
    uint32_t id,
    const tbs_pattern_t *spec,
    tbs_pattern_internal_t *out_pattern
) {
    tbs_status_t status;
    tbs_byte_t *bytes = NULL;
    uint8_t *values = NULL;
    uint8_t *masks = NULL;
    tbs_region_t *regions = NULL;
    size_t length = 0;
    size_t region_bytes = 0;

    if (spec == NULL || out_pattern == NULL) {
        return tbs_status_invalid_argument;
    }

    memset(out_pattern, 0, sizeof(*out_pattern));

    if (spec->signature == NULL || spec->regions == NULL || spec->region_count == 0) {
        return tbs_status_invalid_argument;
    }

    if ((size_t)(spec->region_count - 1) > (size_t)UINT32_MAX) {
        return tbs_status_invalid_argument;
    }

    for (size_t i = 0; i < spec->region_count; ++i) {
        if (spec->regions[i].size > 0 && spec->regions[i].data == NULL) {
            return tbs_status_invalid_argument;
        }
    }

    status = tbs_parse_signature(spec->signature, &bytes, &length);
    if (status != tbs_status_success) {
        return status;
    }

    status = tbs_normalize_pattern(bytes, length, &values, &masks);
    if (status != tbs_status_success) {
        tbs_free(bytes);
        return status;
    }

    if (!tbs_mul_size(spec->region_count, sizeof(tbs_region_t), &region_bytes)) {
        tbs_free(bytes);
        tbs_free(values);
        tbs_free(masks);
        return tbs_status_out_of_memory;
    }

    regions = (tbs_region_t *)tbs_malloc(region_bytes);
    if (regions == NULL) {
        tbs_free(bytes);
        tbs_free(values);
        tbs_free(masks);
        return tbs_status_out_of_memory;
    }
    memcpy(regions, spec->regions, region_bytes);

    out_pattern->id = id;
    out_pattern->bytes = bytes;
    out_pattern->values = values;
    out_pattern->masks = masks;
    out_pattern->length = length;
    out_pattern->regions = regions;
    out_pattern->region_count = spec->region_count;
    out_pattern->user_data = spec->user_data;

    tbs_classify_pattern(bytes, length, &out_pattern->stats);
    tbs_filter_prepare_pattern(out_pattern);

    return tbs_status_success;
}

void tbs_pattern_destroy(tbs_pattern_internal_t *pattern) {
    if (pattern == NULL) {
        return;
    }
    tbs_free(pattern->bytes);
    tbs_free(pattern->values);
    tbs_free(pattern->masks);
    tbs_free(pattern->regions);
    memset(pattern, 0, sizeof(*pattern));
}
