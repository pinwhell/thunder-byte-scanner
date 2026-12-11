#include "tbs_internal.h"

static tbs_status_t tbs_validate_pattern_inputs(
    const tbs_pattern_t *patterns,
    size_t pattern_count
) {
    if (patterns == NULL || pattern_count == 0) {
        return tbs_status_invalid_argument;
    }

    if ((size_t)(pattern_count - 1) > (size_t)UINT32_MAX) {
        return tbs_status_invalid_argument;
    }

    for (size_t i = 0; i < pattern_count; ++i) {
        const tbs_pattern_t *pat = &patterns[i];
        if (pat->signature == NULL || pat->regions == NULL || pat->region_count == 0) {
            return tbs_status_invalid_argument;
        }
        if ((size_t)(pat->region_count - 1) > (size_t)UINT32_MAX) {
            return tbs_status_invalid_argument;
        }
        for (size_t r = 0; r < pat->region_count; ++r) {
            if (pat->regions[r].size > 0 && pat->regions[r].data == NULL) {
                return tbs_status_invalid_argument;
            }
        }
    }

    return tbs_status_success;
}

tbs_status_t tbs_target_create(
    tbs_scanner_t *scanner,
    const tbs_pattern_t *patterns,
    size_t pattern_count,
    tbs_target_t **out_target
) {
    tbs_status_t status;
    tbs_target_t *target = NULL;
    size_t array_bytes = 0;
    size_t compiled_count = 0;

    if (out_target != NULL) {
        *out_target = NULL;
    }

    if (scanner == NULL || out_target == NULL) {
        return tbs_status_invalid_argument;
    }

    status = tbs_validate_pattern_inputs(patterns, pattern_count);
    if (status != tbs_status_success) {
        return status;
    }

    if (!tbs_mul_size(pattern_count, sizeof(tbs_pattern_internal_t), &array_bytes)) {
        return tbs_status_out_of_memory;
    }

    target = (tbs_target_t *)tbs_calloc(1, sizeof(*target));
    if (target == NULL) {
        return tbs_status_out_of_memory;
    }

    target->patterns = (tbs_pattern_internal_t *)tbs_calloc(
        pattern_count,
        sizeof(tbs_pattern_internal_t)
    );
    if (target->patterns == NULL) {
        tbs_free(target);
        return tbs_status_out_of_memory;
    }

    target->scanner = scanner;
    target->pattern_count = pattern_count;
    target->memory_usage = sizeof(*target) + array_bytes;

    for (size_t i = 0; i < pattern_count; ++i) {
        tbs_pattern_internal_t *dst = &target->patterns[i];
        status = tbs_pattern_compile((uint32_t)i, &patterns[i], dst);
        if (status != tbs_status_success) {
            goto fail;
        }
        ++compiled_count;
        target->memory_usage +=
            dst->length * (sizeof(tbs_byte_t) + 2u) +
            dst->region_count * sizeof(tbs_region_t);
    }

    status = tbs_engine_prepare_target(target);
    if (status != tbs_status_success) {
        goto fail;
    }

    if (target->plan != NULL) {
        target->memory_usage +=
            sizeof(*target->plan) +
            target->plan->task_count * sizeof(tbs_scan_task_t) +
            target->plan->group_count * sizeof(tbs_task_group_t);
    }

    *out_target = target;
    return tbs_status_success;

fail:
    for (size_t i = 0; i < compiled_count; ++i) {
        tbs_pattern_destroy(&target->patterns[i]);
    }
    tbs_engine_destroy_target(target);
    tbs_free(target->patterns);
    tbs_free(target);
    *out_target = NULL;
    return status;
}

void tbs_target_destroy(tbs_target_t *target) {
    if (target == NULL) {
        return;
    }

    tbs_engine_destroy_target(target);

    if (target->patterns != NULL) {
        for (size_t i = 0; i < target->pattern_count; ++i) {
            tbs_pattern_destroy(&target->patterns[i]);
        }
        tbs_free(target->patterns);
    }

    tbs_free(target);
}
