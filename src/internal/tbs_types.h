#ifndef TBS_TYPES_H
#define TBS_TYPES_H

#include "thunder_byte_scanner.h"

#include <stddef.h>
#include <stdint.h>

enum {
    TBS_CPU_SSE42  = 1u << 0,
    TBS_CPU_AVX2   = 1u << 1,
    TBS_CPU_AVX512 = 1u << 2
};

typedef enum tbs_strategy_t {
    TBS_STRATEGY_WILDCARD = 0,
    TBS_STRATEGY_MASKED_ANCHOR,
    TBS_STRATEGY_EXACT_ANCHOR1,
    TBS_STRATEGY_EXACT_ANCHOR2
} tbs_strategy_t;

typedef struct tbs_byte_t {
    uint8_t value;
    uint8_t mask;
} tbs_byte_t;

typedef struct tbs_pattern_stats_t {
    size_t fixed_bytes;
    size_t wildcard_bytes;
    size_t fixed_bits;
    size_t first_fixed_byte;
    size_t last_fixed_byte;
    int fully_fixed;
    int fully_wildcard;
} tbs_pattern_stats_t;

typedef struct tbs_pattern_exec_t {
    size_t anchor_offset;
    uint8_t anchor_value;
    uint8_t anchor_mask;
    size_t anchor2_offset;
    uint8_t anchor2_value;
    uint8_t anchor2_mask;
    uint32_t group_id;
    tbs_strategy_t strategy;
} tbs_pattern_exec_t;

typedef struct tbs_pattern_internal_t {
    uint32_t id;
    tbs_byte_t *bytes;
    uint8_t *values;
    uint8_t *masks;
    size_t length;
    tbs_region_t *regions;
    size_t region_count;
    const void *user_data;
    tbs_pattern_stats_t stats;
    tbs_pattern_exec_t exec;
} tbs_pattern_internal_t;

typedef struct tbs_scan_task_t {
    uint32_t pattern_id;
    uint32_t region_id;
    const uint8_t *data;
    size_t size;
} tbs_scan_task_t;

typedef struct tbs_task_group_t {
    const uint8_t *data;
    size_t size;
    size_t task_start;
    size_t task_count;
} tbs_task_group_t;

typedef struct tbs_execution_plan_t {
    tbs_scan_task_t *tasks;
    size_t task_count;
    tbs_task_group_t *groups;
    size_t group_count;
} tbs_execution_plan_t;

typedef struct tbs_match_buffer_t {
    tbs_match_t *data;
    size_t count;
    size_t capacity;
} tbs_match_buffer_t;

typedef struct tbs_scan_context_t {
    const tbs_target_t *target;
    tbs_callback_t callback;
    void *user_data;
    tbs_match_buffer_t matches;
    int stopped;
} tbs_scan_context_t;

typedef size_t (*tbs_filter_fn)(
    const uint8_t *data,
    size_t start_offset,
    size_t end_offset,
    const tbs_pattern_exec_t *exec,
    size_t *out_offsets,
    size_t max_offsets,
    size_t *out_next_offset
);

typedef int (*tbs_verify_fn)(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
);

typedef struct tbs_backend_ops_t {
    tbs_filter_fn filter_exact1;
    tbs_filter_fn filter_exact2;
    tbs_filter_fn filter_masked;
    tbs_verify_fn verify;
} tbs_backend_ops_t;

struct tbs_scanner_t {
    tbs_backend_t backend;
    uint32_t cpu_features;
    const tbs_backend_ops_t *ops;
};

struct tbs_target_t {
    tbs_scanner_t *scanner;
    tbs_pattern_internal_t *patterns;
    size_t pattern_count;
    tbs_execution_plan_t *plan;
    size_t memory_usage;
};

#endif /* TBS_TYPES_H */
