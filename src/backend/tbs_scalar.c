#include "tbs_internal.h"

static size_t tbs_scalar_filter_exact1(
    const uint8_t *data,
    size_t start_offset,
    size_t end_offset,
    const tbs_pattern_exec_t *exec,
    size_t *out_offsets,
    size_t max_offsets,
    size_t *out_next_offset
) {
    size_t pos = start_offset;
    size_t count = 0;
    const size_t a_off = exec->anchor_offset;
    const uint8_t a_val = exec->anchor_value;

    while (pos < end_offset && count < max_offsets) {
        if (data[pos + a_off] == a_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static size_t tbs_scalar_filter_exact2(
    const uint8_t *data,
    size_t start_offset,
    size_t end_offset,
    const tbs_pattern_exec_t *exec,
    size_t *out_offsets,
    size_t max_offsets,
    size_t *out_next_offset
) {
    size_t pos = start_offset;
    size_t count = 0;
    const size_t a1_off = exec->anchor_offset;
    const uint8_t a1_val = exec->anchor_value;
    const size_t a2_off = exec->anchor2_offset;
    const uint8_t a2_val = exec->anchor2_value;

    while (pos < end_offset && count < max_offsets) {
        if (data[pos + a1_off] == a1_val && data[pos + a2_off] == a2_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static size_t tbs_scalar_filter_masked(
    const uint8_t *data,
    size_t start_offset,
    size_t end_offset,
    const tbs_pattern_exec_t *exec,
    size_t *out_offsets,
    size_t max_offsets,
    size_t *out_next_offset
) {
    size_t pos = start_offset;
    size_t count = 0;
    const size_t a_off = exec->anchor_offset;
    const uint8_t a_val = exec->anchor_value;
    const uint8_t a_msk = exec->anchor_mask;

    while (pos < end_offset && count < max_offsets) {
        if ((data[pos + a_off] & a_msk) == a_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static int tbs_scalar_verify(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
) {
    return tbs_verify_scalar_soa(memory, values, masks, length);
}

const tbs_backend_ops_t tbs_scalar_ops = {
    tbs_scalar_filter_exact1,
    tbs_scalar_filter_exact2,
    tbs_scalar_filter_masked,
    tbs_scalar_verify
};
