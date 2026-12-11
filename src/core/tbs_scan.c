#include "tbs_internal.h"

#include <string.h>

tbs_status_t tbs_target_scan(
    tbs_target_t *target,
    tbs_callback_t callback,
    void *user_data
) {
    tbs_scan_context_t ctx;
    tbs_status_t status;

    if (target == NULL || callback == NULL) {
        return tbs_status_invalid_argument;
    }

    if (target->scanner == NULL || target->scanner->ops == NULL) {
        return tbs_status_internal_error;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.target = target;
    ctx.callback = callback;
    ctx.user_data = user_data;
    ctx.stopped = 0;

    status = tbs_match_buffer_init(&ctx.matches, TBS_MATCH_BATCH_CAPACITY);
    if (status != tbs_status_success) {
        return status;
    }

    tbs_engine_run(&ctx);

    if (!ctx.stopped && ctx.matches.count > 0) {
        tbs_match_flush(&ctx);
    }

    tbs_match_buffer_destroy(&ctx.matches);
    return tbs_status_success;
}
