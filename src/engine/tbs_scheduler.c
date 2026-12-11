#include "tbs_internal.h"

#include <stdlib.h>

static int tbs_compare_tasks(const void *lhs, const void *rhs) {
    const tbs_scan_task_t *a = (const tbs_scan_task_t *)lhs;
    const tbs_scan_task_t *b = (const tbs_scan_task_t *)rhs;
    uintptr_t pa = (uintptr_t)a->data;
    uintptr_t pb = (uintptr_t)b->data;

    if (pa < pb) {
        return -1;
    }
    if (pa > pb) {
        return 1;
    }
    if (a->size < b->size) {
        return -1;
    }
    if (a->size > b->size) {
        return 1;
    }
    if (a->pattern_id < b->pattern_id) {
        return -1;
    }
    if (a->pattern_id > b->pattern_id) {
        return 1;
    }
    if (a->region_id < b->region_id) {
        return -1;
    }
    if (a->region_id > b->region_id) {
        return 1;
    }
    return 0;
}

tbs_status_t tbs_scheduler_build_plan(
    const tbs_pattern_internal_t *patterns,
    size_t pattern_count,
    tbs_execution_plan_t **out_plan
) {
    tbs_execution_plan_t *plan = NULL;
    size_t task_count = 0;
    size_t group_count = 0;
    size_t task_bytes = 0;
    size_t group_bytes = 0;
    size_t idx = 0;

    if (out_plan == NULL) {
        return tbs_status_invalid_argument;
    }
    *out_plan = NULL;

    for (size_t i = 0; i < pattern_count; ++i) {
        const tbs_pattern_internal_t *pat = &patterns[i];
        for (size_t r = 0; r < pat->region_count; ++r) {
            if (pat->regions[r].size >= pat->length && pat->length > 0) {
                if (!tbs_add_size(task_count, 1, &task_count)) {
                    return tbs_status_out_of_memory;
                }
            }
        }
    }

    plan = (tbs_execution_plan_t *)tbs_calloc(1, sizeof(*plan));
    if (plan == NULL) {
        return tbs_status_out_of_memory;
    }

    if (task_count == 0) {
        *out_plan = plan;
        return tbs_status_success;
    }

    if (!tbs_mul_size(task_count, sizeof(tbs_scan_task_t), &task_bytes)) {
        tbs_free(plan);
        return tbs_status_out_of_memory;
    }

    plan->tasks = (tbs_scan_task_t *)tbs_malloc(task_bytes);
    if (plan->tasks == NULL) {
        tbs_free(plan);
        return tbs_status_out_of_memory;
    }
    plan->task_count = task_count;

    for (size_t i = 0; i < pattern_count; ++i) {
        const tbs_pattern_internal_t *pat = &patterns[i];
        for (size_t r = 0; r < pat->region_count; ++r) {
            if (pat->regions[r].size >= pat->length && pat->length > 0) {
                plan->tasks[idx].pattern_id = pat->id;
                plan->tasks[idx].region_id = (uint32_t)r;
                plan->tasks[idx].data = (const uint8_t *)pat->regions[r].data;
                plan->tasks[idx].size = pat->regions[r].size;
                ++idx;
            }
        }
    }

    qsort(plan->tasks, plan->task_count, sizeof(tbs_scan_task_t), tbs_compare_tasks);

    group_count = 1;
    for (size_t i = 1; i < plan->task_count; ++i) {
        if (plan->tasks[i].data != plan->tasks[i - 1].data ||
            plan->tasks[i].size != plan->tasks[i - 1].size) {
            ++group_count;
        }
    }

    if (!tbs_mul_size(group_count, sizeof(tbs_task_group_t), &group_bytes)) {
        tbs_scheduler_destroy_plan(plan);
        return tbs_status_out_of_memory;
    }

    plan->groups = (tbs_task_group_t *)tbs_malloc(group_bytes);
    if (plan->groups == NULL) {
        tbs_scheduler_destroy_plan(plan);
        return tbs_status_out_of_memory;
    }
    plan->group_count = group_count;

    {
        size_t g = 0;
        size_t start = 0;
        for (size_t i = 1; i <= plan->task_count; ++i) {
            if (i == plan->task_count ||
                plan->tasks[i].data != plan->tasks[start].data ||
                plan->tasks[i].size != plan->tasks[start].size) {
                plan->groups[g].data = plan->tasks[start].data;
                plan->groups[g].size = plan->tasks[start].size;
                plan->groups[g].task_start = start;
                plan->groups[g].task_count = i - start;
                ++g;
                start = i;
            }
        }
    }

    *out_plan = plan;
    return tbs_status_success;
}

void tbs_scheduler_destroy_plan(tbs_execution_plan_t *plan) {
    if (plan == NULL) {
        return;
    }
    tbs_free(plan->tasks);
    tbs_free(plan->groups);
    tbs_free(plan);
}
