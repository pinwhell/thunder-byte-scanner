#include "tbs_internal.h"

tbs_status_t tbs_match_buffer_init(tbs_match_buffer_t *buf, size_t capacity) {
    size_t bytes;

    if (buf == NULL || capacity == 0) {
        return tbs_status_invalid_argument;
    }

    if (!tbs_mul_size(capacity, sizeof(tbs_match_t), &bytes)) {
        return tbs_status_out_of_memory;
    }

    buf->data = (tbs_match_t *)tbs_malloc(bytes);
    if (buf->data == NULL) {
        buf->count = 0;
        buf->capacity = 0;
        return tbs_status_out_of_memory;
    }

    buf->count = 0;
    buf->capacity = capacity;
    return tbs_status_success;
}

void tbs_match_buffer_destroy(tbs_match_buffer_t *buf) {
    if (buf == NULL) {
        return;
    }
    tbs_free(buf->data);
    buf->data = NULL;
    buf->count = 0;
    buf->capacity = 0;
}

void tbs_match_flush(tbs_scan_context_t *ctx) {
    tbs_action_t action;

    if (ctx == NULL || ctx->stopped || ctx->matches.count == 0) {
        return;
    }

    action = ctx->callback(ctx->matches.data, ctx->matches.count, ctx->user_data);
    ctx->matches.count = 0;

    if (action != tbs_continue) {
        ctx->stopped = 1;
    }
}

void tbs_match_emit(
    tbs_scan_context_t *ctx,
    uint32_t pattern_id,
    uint32_t region_id,
    size_t offset,
    const void *user_data
) {
    tbs_match_t *slot;

    if (ctx == NULL || ctx->stopped) {
        return;
    }

    slot = &ctx->matches.data[ctx->matches.count++];
    slot->pattern_id = pattern_id;
    slot->region_id = region_id;
    slot->offset = offset;
    slot->user_data = user_data;

    if (ctx->matches.count == ctx->matches.capacity) {
        tbs_match_flush(ctx);
    }
}
