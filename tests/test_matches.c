#include "tbs_internal.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct batch_state_t {
    size_t total_matches;
    size_t callback_calls;
    size_t stop_after_calls;
} batch_state_t;

static tbs_action_t count_cb(const tbs_match_t *matches, size_t count, void *ud) {
    batch_state_t *st = (batch_state_t *)ud;
    TBS_CHECK(count > 0);
    TBS_CHECK(count <= TBS_MATCH_BATCH_CAPACITY);
    for (size_t i = 0; i < count; ++i) {
        TBS_CHECK(matches[i].user_data == (const void *)st);
    }
    st->total_matches += count;
    ++st->callback_calls;
    if (st->stop_after_calls > 0 && st->callback_calls >= st->stop_after_calls) {
        return tbs_stop;
    }
    return tbs_continue;
}

static void test_batch_size(size_t num_matches, size_t stop_after_calls) {
    uint8_t *buf = (uint8_t *)malloc(num_matches + 8);
    TBS_CHECK(buf != NULL);
    memset(buf, 0xaa, num_matches);
    memset(buf + num_matches, 0x00, 8);

    const tbs_region_t reg = { buf, num_matches + 8 };
    batch_state_t state = {0, 0, stop_after_calls};
    const tbs_pattern_t pat = { "aa", &reg, 1, &state };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_target_create(scanner, &pat, 1, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, count_cb, &state) == tbs_status_success);

    if (stop_after_calls == 0) {
        TBS_CHECK(state.total_matches == num_matches);
    } else {
        TBS_CHECK(state.callback_calls == stop_after_calls);
        TBS_CHECK(state.total_matches == stop_after_calls * TBS_MATCH_BATCH_CAPACITY);
    }

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    free(buf);
}

int main(void) {
    test_batch_size(0, 0);
    test_batch_size(TBS_MATCH_BATCH_CAPACITY - 1, 0);
    test_batch_size(TBS_MATCH_BATCH_CAPACITY, 0);
    test_batch_size(TBS_MATCH_BATCH_CAPACITY + 1, 0);
    test_batch_size(TBS_MATCH_BATCH_CAPACITY * 3 + 7, 0);
    test_batch_size(TBS_MATCH_BATCH_CAPACITY * 3 + 7, 2);

    printf("test_matches passed\n");
    return 0;
}
