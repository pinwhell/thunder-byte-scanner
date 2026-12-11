#include "tbs_internal.h"

#if TBS_ARCH_X86
#include <immintrin.h>

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
static TBS_INLINE uint32_t tbs_avx2_ctz32(uint32_t x) {
    unsigned long idx = 0;
    _BitScanForward(&idx, x);
    return (uint32_t)idx;
}
#else
static TBS_INLINE uint32_t tbs_avx2_ctz32(uint32_t x) {
    return (uint32_t)__builtin_ctz(x);
}
#endif

static size_t tbs_avx2_filter_exact1(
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
    const __m256i needle = _mm256_set1_epi8((char)a_val);

    while (end_offset - pos >= 32u && max_offsets - count >= 32u) {
        const __m256i block = _mm256_loadu_si256(
            (const __m256i *)(const void *)(data + pos + a_off)
        );
        const __m256i eq = _mm256_cmpeq_epi8(block, needle);
        uint32_t mask = (uint32_t)_mm256_movemask_epi8(eq);

        while (mask != 0u) {
            uint32_t bit = tbs_avx2_ctz32(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1u;
        }

        pos += 32u;
    }

    while (pos < end_offset && count < max_offsets) {
        if (data[pos + a_off] == a_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static size_t tbs_avx2_filter_exact2(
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
    const __m256i needle1 = _mm256_set1_epi8((char)a1_val);
    const __m256i needle2 = _mm256_set1_epi8((char)a2_val);

    while (end_offset - pos >= 32u && max_offsets - count >= 32u) {
        const __m256i b1 = _mm256_loadu_si256(
            (const __m256i *)(const void *)(data + pos + a1_off)
        );
        const __m256i b2 = _mm256_loadu_si256(
            (const __m256i *)(const void *)(data + pos + a2_off)
        );
        const __m256i eq1 = _mm256_cmpeq_epi8(b1, needle1);
        const __m256i eq2 = _mm256_cmpeq_epi8(b2, needle2);
        uint32_t mask = (uint32_t)_mm256_movemask_epi8(
            _mm256_and_si256(eq1, eq2)
        );

        while (mask != 0u) {
            uint32_t bit = tbs_avx2_ctz32(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1u;
        }

        pos += 32u;
    }

    while (pos < end_offset && count < max_offsets) {
        if (data[pos + a1_off] == a1_val && data[pos + a2_off] == a2_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static size_t tbs_avx2_filter_masked(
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
    const __m256i v_val = _mm256_set1_epi8((char)a_val);
    const __m256i v_msk = _mm256_set1_epi8((char)a_msk);

    while (end_offset - pos >= 32u && max_offsets - count >= 32u) {
        const __m256i block = _mm256_loadu_si256(
            (const __m256i *)(const void *)(data + pos + a_off)
        );
        const __m256i masked = _mm256_and_si256(block, v_msk);
        const __m256i eq = _mm256_cmpeq_epi8(masked, v_val);
        uint32_t mask = (uint32_t)_mm256_movemask_epi8(eq);

        while (mask != 0u) {
            uint32_t bit = tbs_avx2_ctz32(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1u;
        }

        pos += 32u;
    }

    while (pos < end_offset && count < max_offsets) {
        if ((data[pos + a_off] & a_msk) == a_val) {
            out_offsets[count++] = pos;
        }
        ++pos;
    }

    *out_next_offset = pos;
    return count;
}

static int tbs_avx2_verify(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
) {
    size_t i = 0;

    while (length - i >= 32u) {
        const __m256i mem = _mm256_loadu_si256(
            (const __m256i *)(const void *)(memory + i)
        );
        const __m256i val = _mm256_loadu_si256(
            (const __m256i *)(const void *)(values + i)
        );
        const __m256i msk = _mm256_loadu_si256(
            (const __m256i *)(const void *)(masks + i)
        );
        const __m256i masked = _mm256_and_si256(mem, msk);
        const __m256i eq = _mm256_cmpeq_epi8(masked, val);

        if ((uint32_t)_mm256_movemask_epi8(eq) != 0xffffffffu) {
            return 0;
        }
        i += 32u;
    }

    if (length - i >= 16u) {
        const __m128i mem = _mm_loadu_si128(
            (const __m128i *)(const void *)(memory + i)
        );
        const __m128i val = _mm_loadu_si128(
            (const __m128i *)(const void *)(values + i)
        );
        const __m128i msk = _mm_loadu_si128(
            (const __m128i *)(const void *)(masks + i)
        );
        const __m128i masked = _mm_and_si128(mem, msk);
        const __m128i eq = _mm_cmpeq_epi8(masked, val);

        if (_mm_movemask_epi8(eq) != 0xffff) {
            return 0;
        }
        i += 16u;
    }

    for (; i < length; ++i) {
        if ((memory[i] & masks[i]) != values[i]) {
            return 0;
        }
    }

    return 1;
}

const tbs_backend_ops_t tbs_avx2_ops = {
    tbs_avx2_filter_exact1,
    tbs_avx2_filter_exact2,
    tbs_avx2_filter_masked,
    tbs_avx2_verify
};
#else
const tbs_backend_ops_t tbs_avx2_ops = {0};
#endif
