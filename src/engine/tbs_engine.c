#include "tbs_internal.h"

static void tbs_engine_scan_range(
    tbs_scan_context_t *ctx,
    const tbs_backend_ops_t *ops,
    const tbs_pattern_internal_t *pat,
    const tbs_scan_task_t *task,
    size_t start_offset,
    size_t end_offset
) {
    tbs_filter_fn filter_fn = NULL;
    size_t pos = start_offset;
    size_t candidates[TBS_CANDIDATE_BATCH_CAPACITY];

    if (pat->exec.strategy == TBS_STRATEGY_WILDCARD) {
        for (; pos < end_offset && !ctx->stopped; ++pos) {
            tbs_match_emit(
                ctx,
                task->pattern_id,
                task->region_id,
                pos,
                pat->user_data
            );
        }
        return;
    }

    switch (pat->exec.strategy) {
    case TBS_STRATEGY_EXACT_ANCHOR2:
        filter_fn = ops->filter_exact2;
        break;
    case TBS_STRATEGY_EXACT_ANCHOR1:
        filter_fn = ops->filter_exact1;
        break;
    case TBS_STRATEGY_MASKED_ANCHOR:
    default:
        filter_fn = ops->filter_masked;
        break;
    }

    while (pos < end_offset && !ctx->stopped) {
        size_t next_pos = pos;
        size_t count = filter_fn(
            task->data,
            pos,
            end_offset,
            &pat->exec,
            candidates,
            TBS_CANDIDATE_BATCH_CAPACITY,
            &next_pos
        );

        for (size_t i = 0; i < count && !ctx->stopped; ++i) {
            size_t cand = candidates[i];
            if (ops->verify(
                    task->data + cand,
                    pat->values,
                    pat->masks,
                    pat->length)) {
                tbs_match_emit(
                    ctx,
                    task->pattern_id,
                    task->region_id,
                    cand,
                    pat->user_data
                );
            }
        }

        pos = next_pos;
    }
}

tbs_status_t tbs_engine_prepare_target(tbs_target_t *target) {
    if (target == NULL) {
        return tbs_status_invalid_argument;
    }

    return tbs_scheduler_build_plan(
        target->patterns,
        target->pattern_count,
        &target->plan
    );
}

void tbs_engine_destroy_target(tbs_target_t *target) {
    if (target == NULL) {
        return;
    }
    tbs_scheduler_destroy_plan(target->plan);
    target->plan = NULL;
}

void tbs_engine_run(tbs_scan_context_t *ctx) {
    const tbs_target_t *target;
    const tbs_execution_plan_t *plan;
    const tbs_backend_ops_t *ops;

    if (ctx == NULL || ctx->target == NULL) {
        return;
    }

    target = ctx->target;
    plan = target->plan;
    ops = target->scanner->ops;

    if (plan == NULL || plan->task_count == 0 || ops == NULL) {
        return;
    }

    for (size_t g = 0; g < plan->group_count && !ctx->stopped; ++g) {
        const tbs_task_group_t *group = &plan->groups[g];

        if (group->task_count >= TBS_TILE_MIN_GROUP_SIZE &&
            group->size > TBS_TILE_SIZE) {
            size_t win_start = 0;

            while (win_start < group->size && !ctx->stopped) {
                size_t win_end = (TBS_TILE_SIZE > group->size - win_start)
                    ? group->size
                    : win_start + TBS_TILE_SIZE;
                int any_active = 0;

                for (size_t t = 0; t < group->task_count && !ctx->stopped; ++t) {
                    const tbs_scan_task_t *task = &plan->tasks[group->task_start + t];
                    const tbs_pattern_internal_t *pat = &target->patterns[task->pattern_id];
                    size_t limit = task->size - pat->length + 1u;

                    if (win_start >= limit) {
                        continue;
                    }
                    any_active = 1;
                    tbs_engine_scan_range(
                        ctx,
                        ops,
                        pat,
                        task,
                        win_start,
                        win_end < limit ? win_end : limit
                    );
                }

                if (!any_active) {
                    break;
                }
                win_start = win_end;
            }
        } else {
            for (size_t t = 0; t < group->task_count && !ctx->stopped; ++t) {
                const tbs_scan_task_t *task = &plan->tasks[group->task_start + t];
                const tbs_pattern_internal_t *pat = &target->patterns[task->pattern_id];
                size_t limit = task->size - pat->length + 1u;

                tbs_engine_scan_range(ctx, ops, pat, task, 0, limit);
            }
        }
    }
}
