#ifndef TBS_INTERNAL_H
#define TBS_INTERNAL_H

#include "tbs_config.h"
#include "tbs_types.h"

#include <stddef.h>
#include <stdint.h>

/* memory/tbs_memory.c */
void *tbs_malloc(size_t size);
void *tbs_calloc(size_t count, size_t size);
void *tbs_realloc(void *ptr, size_t size);
void tbs_free(void *ptr);
int tbs_mul_size(size_t a, size_t b, size_t *out);
int tbs_add_size(size_t a, size_t b, size_t *out);

/* memory/tbs_buffer.c */
typedef struct tbs_byte_buffer_t {
    tbs_byte_t *data;
    size_t count;
    size_t capacity;
} tbs_byte_buffer_t;

void tbs_byte_buffer_init(tbs_byte_buffer_t *buf);
void tbs_byte_buffer_destroy(tbs_byte_buffer_t *buf);
tbs_status_t tbs_byte_buffer_push(tbs_byte_buffer_t *buf, tbs_byte_t byte);

/* pattern/tbs_parser.c */
tbs_status_t tbs_parse_signature(
    const char *signature,
    tbs_byte_t **out_bytes,
    size_t *out_length
);

/* pattern/tbs_normalize.c */
tbs_status_t tbs_normalize_pattern(
    tbs_byte_t *bytes,
    size_t length,
    uint8_t **out_values,
    uint8_t **out_masks
);

/* pattern/tbs_classify.c */
void tbs_classify_pattern(
    const tbs_byte_t *bytes,
    size_t length,
    tbs_pattern_stats_t *out_stats
);

/* pattern/tbs_pattern.c */
tbs_status_t tbs_pattern_compile(
    uint32_t id,
    const tbs_pattern_t *spec,
    tbs_pattern_internal_t *out_pattern
);
void tbs_pattern_destroy(tbs_pattern_internal_t *pattern);

/* backend/tbs_cpu.c */
uint32_t tbs_cpu_detect_features(void);

/* backend/tbs_backend.c */
int tbs_backend_check_support(tbs_backend_t backend, uint32_t cpu_features);
tbs_backend_t tbs_backend_select(tbs_backend_t requested, uint32_t cpu_features);
const tbs_backend_ops_t *tbs_backend_get_ops(tbs_backend_t backend);

extern const tbs_backend_ops_t tbs_scalar_ops;
extern const tbs_backend_ops_t tbs_sse42_ops;
extern const tbs_backend_ops_t tbs_avx2_ops;
extern const tbs_backend_ops_t tbs_avx512_ops;

/* engine/tbs_filter.c */
void tbs_filter_prepare_pattern(tbs_pattern_internal_t *pattern);

/* engine/tbs_verify.c */
int tbs_verify_scalar_bytes(
    const uint8_t *memory,
    const tbs_byte_t *pattern,
    size_t length
);
int tbs_verify_scalar_soa(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
);

/* engine/tbs_match.c */
tbs_status_t tbs_match_buffer_init(tbs_match_buffer_t *buf, size_t capacity);
void tbs_match_buffer_destroy(tbs_match_buffer_t *buf);
void tbs_match_emit(
    tbs_scan_context_t *ctx,
    uint32_t pattern_id,
    uint32_t region_id,
    size_t offset,
    const void *user_data
);
void tbs_match_flush(tbs_scan_context_t *ctx);

/* engine/tbs_scheduler.c */
tbs_status_t tbs_scheduler_build_plan(
    const tbs_pattern_internal_t *patterns,
    size_t pattern_count,
    tbs_execution_plan_t **out_plan
);
void tbs_scheduler_destroy_plan(tbs_execution_plan_t *plan);

/* engine/tbs_engine.c */
tbs_status_t tbs_engine_prepare_target(tbs_target_t *target);
void tbs_engine_destroy_target(tbs_target_t *target);
void tbs_engine_run(tbs_scan_context_t *ctx);

#endif /* TBS_INTERNAL_H */
