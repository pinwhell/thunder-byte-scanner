#include "tbs_internal.h"

static unsigned int tbs_popcount_byte(uint8_t x) {
    unsigned int c = 0;
    while (x != 0u) {
        c += (unsigned int)(x & 1u);
        x >>= 1;
    }
    return c;
}

static unsigned int tbs_score_anchor_byte(uint8_t value, uint8_t mask) {
    if (mask == 0x00u) {
        return 0u;
    }
    if (mask == 0xffu) {
        if (value == 0x00u || value == 0xffu) {
            return 70u;
        }
        if (value == 0x90u || value == 0xccu || value == 0x48u || value == 0x20u) {
            return 85u;
        }
        return 100u;
    }
    return tbs_popcount_byte(mask) * 8u;
}

void tbs_filter_prepare_pattern(tbs_pattern_internal_t *pattern) {
    size_t best1_idx = 0;
    unsigned int best1_score = 0;
    size_t best2_idx = 0;
    unsigned int best2_score = 0;

    if (pattern == NULL) {
        return;
    }

    pattern->exec.anchor_offset = 0;
    pattern->exec.anchor_value = 0;
    pattern->exec.anchor_mask = 0;
    pattern->exec.anchor2_offset = 0;
    pattern->exec.anchor2_value = 0;
    pattern->exec.anchor2_mask = 0;
    pattern->exec.group_id = 0;

    if (pattern->stats.fully_wildcard || pattern->length == 0) {
        pattern->exec.strategy = TBS_STRATEGY_WILDCARD;
        return;
    }

    for (size_t i = 0; i < pattern->length; ++i) {
        unsigned int score = tbs_score_anchor_byte(
            pattern->values[i],
            pattern->masks[i]
        );
        if (score > best1_score) {
            best1_score = score;
            best1_idx = i;
        }
    }

    pattern->exec.anchor_offset = best1_idx;
    pattern->exec.anchor_value = pattern->values[best1_idx];
    pattern->exec.anchor_mask = pattern->masks[best1_idx];

    if (pattern->masks[best1_idx] != 0xffu) {
        pattern->exec.strategy = TBS_STRATEGY_MASKED_ANCHOR;
        return;
    }

    for (size_t i = 0; i < pattern->length; ++i) {
        if (i == best1_idx || pattern->masks[i] != 0xffu) {
            continue;
        }
        unsigned int score = tbs_score_anchor_byte(
            pattern->values[i],
            pattern->masks[i]
        );
        if (score > best2_score) {
            best2_score = score;
            best2_idx = i;
        }
    }

    if (best2_score > 0u) {
        pattern->exec.anchor2_offset = best2_idx;
        pattern->exec.anchor2_value = pattern->values[best2_idx];
        pattern->exec.anchor2_mask = pattern->masks[best2_idx];
        pattern->exec.strategy = TBS_STRATEGY_EXACT_ANCHOR2;
    } else {
        pattern->exec.strategy = TBS_STRATEGY_EXACT_ANCHOR1;
    }
}
