#include "thunder_byte_scanner.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now_sec(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static tbs_action_t count_cb(const tbs_match_t *matches, size_t n, void *ud) {
    (void)matches;
    size_t *total = (size_t *)ud;
    *total += n;
    return tbs_continue;
}

int main(void) {
    enum { PATTERN_COUNT = 100 };
    const size_t size = 4u * 1024u * 1024u;
    uint8_t *buf = (uint8_t *)malloc(size);
    char sigs[PATTERN_COUNT][32];
    tbs_pattern_t pats[PATTERN_COUNT];
    uint32_t rng = 0x85ebca6bu;

    if (buf == NULL) {
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < size; ++i) {
        rng = rng * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(rng >> 24);
    }

    const tbs_region_t reg = { buf, size };
    for (size_t i = 0; i < PATTERN_COUNT; ++i) {
        snprintf(
            sigs[i],
            sizeof(sigs[i]),
            "%02x %02x ?? %02x %02x",
            (unsigned)((i * 7 + 1) & 0xff),
            (unsigned)((i * 13 + 3) & 0xff),
            (unsigned)((i * 29 + 5) & 0xff),
            (unsigned)((i * 43 + 9) & 0xff)
        );
        pats[i].signature = sigs[i];
        pats[i].regions = &reg;
        pats[i].region_count = 1;
        pats[i].user_data = NULL;
    }

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    size_t matches = 0;
    double tc0, tc1, t0, t1;

    if (scanner == NULL) {
        free(buf);
        return EXIT_FAILURE;
    }

    tc0 = now_sec();
    if (tbs_target_create(scanner, pats, PATTERN_COUNT, &target) != tbs_status_success) {
        tbs_destroy(scanner);
        free(buf);
        return EXIT_FAILURE;
    }
    tc1 = now_sec();

    t0 = now_sec();
    tbs_target_scan(target, count_cb, &matches);
    t1 = now_sec();

    printf(
        "benchmark_multi (%s, %d patterns, 4 MiB): compile=%.3f ms, scan=%.3f ms, matches=%zu\n",
        tbs_backend_string(tbs_scanner_backend(scanner)),
        PATTERN_COUNT,
        (tc1 - tc0) * 1e3,
        (t1 - t0) * 1e3,
        matches
    );

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    free(buf);
    return EXIT_SUCCESS;
}
