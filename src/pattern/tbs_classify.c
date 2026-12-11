#include "tbs_internal.h"

#include <stdint.h>

static size_t tbs_popcount_u8(uint8_t x) {
    size_t count = 0;
    while (x != 0) {
        count += (size_t)(x & 1u);
        x >>= 1;
    }
    return count;
}

void tbs_classify_pattern(
    const tbs_byte_t *bytes,
    size_t length,
    tbs_pattern_stats_t *out_stats
) {
    size_t fixed_bytes = 0;
    size_t wildcard_bytes = 0;
    size_t fixed_bits = 0;
    size_t first_fixed = SIZE_MAX;
    size_t last_fixed = SIZE_MAX;

    if (bytes == NULL || out_stats == NULL) {
        return;
    }

    for (size_t i = 0; i < length; ++i) {
        uint8_t mask = bytes[i].mask;
        if (mask == 0xff) {
            ++fixed_bytes;
            if (first_fixed == SIZE_MAX) {
                first_fixed = i;
            }
            last_fixed = i;
        } else if (mask == 0x00) {
            ++wildcard_bytes;
        }
        fixed_bits += tbs_popcount_u8(mask);
    }

    out_stats->fixed_bytes = fixed_bytes;
    out_stats->wildcard_bytes = wildcard_bytes;
    out_stats->fixed_bits = fixed_bits;
    out_stats->first_fixed_byte = first_fixed;
    out_stats->last_fixed_byte = last_fixed;
    out_stats->fully_fixed = (length > 0 && fixed_bytes == length) ? 1 : 0;
    out_stats->fully_wildcard = (fixed_bits == 0) ? 1 : 0;
}
