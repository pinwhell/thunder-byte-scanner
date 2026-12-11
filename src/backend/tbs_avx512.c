#include "tbs_internal.h"

#if TBS_ARCH_X86
#include <immintrin.h>

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
static TBS_INLINE uint32_t tbs_avx512_ctz64(uint64_t x) {
#if defined(_M_X64)
    unsigned long idx = 0;
    _BitScanForward64(&idx, x);
    return (uint32_t)idx;
#else
    unsigned long idx = 0;
    uint32_t lo = (uint32_t)x;
    if (lo != 0u) {
        _BitScanForward(&idx, lo);
        return (uint32_t)idx;
    }
    _BitScanForward(&idx, (uint32_t)(x >> 32));
    return (uint32_t)idx + 32u;
#endif
}
#else
static TBS_INLINE uint32_t tbs_avx512_ctz64(uint64_t x) {
    return (uint32_t)__builtin_ctzll(x);
}
#endif

static size_t tbs_avx512_filter_exact1(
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
    const __m512i needle = _mm512_set1_epi8((char)a_val);

    while (end_offset - pos >= 64u && max_offsets - count >= 64u) {
        const __m512i block = _mm512_loadu_si512(
            (const void *)(data + pos + a_off)
        );
        uint64_t mask = (uint64_t)_mm512_cmpeq_epi8_mask(block, needle);

        while (mask != 0ULL) {
            uint32_t bit = tbs_avx512_ctz64(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1ULL;
        }

        pos += 64u;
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

static size_t tbs_avx512_filter_exact2(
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
    const __m512i needle1 = _mm512_set1_epi8((char)a1_val);
    const __m512i needle2 = _mm512_set1_epi8((char)a2_val);

    while (end_offset - pos >= 64u && max_offsets - count >= 64u) {
        const __m512i b1 = _mm512_loadu_si512(
            (const void *)(data + pos + a1_off)
        );
        const __m512i b2 = _mm512_loadu_si512(
            (const void *)(data + pos + a2_off)
        );
        const __mmask64 eq1 = _mm512_cmpeq_epi8_mask(b1, needle1);
        uint64_t mask = (uint64_t)(eq1 & _mm512_cmpeq_epi8_mask(b2, needle2));

        while (mask != 0ULL) {
            uint32_t bit = tbs_avx512_ctz64(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1ULL;
        }

        pos += 64u;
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

static size_t tbs_avx512_filter_masked(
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
    const __m512i v_val = _mm512_set1_epi8((char)a_val);
    const __m512i v_msk = _mm512_set1_epi8((char)a_msk);

    while (end_offset - pos >= 64u && max_offsets - count >= 64u) {
        const __m512i block = _mm512_loadu_si512(
            (const void *)(data + pos + a_off)
        );
        const __m512i masked = _mm512_and_si512(block, v_msk);
        uint64_t mask = (uint64_t)_mm512_cmpeq_epi8_mask(masked, v_val);

        while (mask != 0ULL) {
            uint32_t bit = tbs_avx512_ctz64(mask);
            out_offsets[count++] = pos + (size_t)bit;
            mask &= mask - 1ULL;
        }

        pos += 64u;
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

static int tbs_avx512_verify(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
) {
    size_t i = 0;

    while (length - i >= 64u) {
        const __m512i mem = _mm512_loadu_si512((const void *)(memory + i));
        const __m512i val = _mm512_loadu_si512((const void *)(values + i));
        const __m512i msk = _mm512_loadu_si512((const void *)(masks + i));
        const __m512i masked = _mm512_and_si512(mem, msk);

        if (_mm512_cmpneq_epi8_mask(masked, val) != 0) {
            return 0;
        }
        i += 64u;
    }

    if (length - i >= 32u) {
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

    for (; i < length; ++i) {
        if ((memory[i] & masks[i]) != values[i]) {
            return 0;
        }
    }

    return 1;
}

const tbs_backend_ops_t tbs_avx512_ops = {
    tbs_avx512_filter_exact1,
    tbs_avx512_filter_exact2,
    tbs_avx512_filter_masked,
    tbs_avx512_verify
};
#else
const tbs_backend_ops_t tbs_avx512_ops = {0};
#endif
