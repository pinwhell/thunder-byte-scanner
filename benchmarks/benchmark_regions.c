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
    enum { REGION_COUNT = 100 };
    const size_t region_size = 64u * 1024u;
    uint8_t *pool = (uint8_t *)malloc(REGION_COUNT * region_size);
    tbs_region_t regions[REGION_COUNT];
    uint32_t rng = 0xc2b2ae35u;

    if (pool == NULL) {
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < REGION_COUNT * region_size; ++i) {
        rng = rng * 1664525u + 1013904223u;
        pool[i] = (uint8_t)(rng >> 24);
    }
    for (size_t r = 0; r < REGION_COUNT; ++r) {
        regions[r].data = pool + r * region_size;
        regions[r].size = region_size;
    }

    const tbs_pattern_t pats[2] = {
        { "48 89 5c 24 ?? 57 48 83 ec ?", regions, REGION_COUNT, NULL },
        { "b'01001??? 8b ?? 48", regions, REGION_COUNT, NULL }
    };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    size_t matches = 0;
    double t0, t1;

    if (scanner == NULL || tbs_target_create(scanner, pats, 2, &target) != tbs_status_success) {
        free(pool);
        return EXIT_FAILURE;
    }

    t0 = now_sec();
    for (int iter = 0; iter < 5; ++iter) {
        tbs_target_scan(target, count_cb, &matches);
    }
    t1 = now_sec();

    printf(
        "benchmark_regions (%s, %d regions): %.3f ms/scan, matches=%zu\n",
        tbs_backend_string(tbs_scanner_backend(scanner)),
        REGION_COUNT,
        ((t1 - t0) / 5.0) * 1e3,
        matches
    );

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    free(pool);
    return EXIT_SUCCESS;
}
