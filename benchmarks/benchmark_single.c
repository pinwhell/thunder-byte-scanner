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
    const size_t size = 16u * 1024u * 1024u;
    uint8_t *buf = (uint8_t *)malloc(size);
    uint32_t rng = 0x9e3779b9u;
    if (buf == NULL) {
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < size; ++i) {
        rng = rng * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(rng >> 24);
    }

    const tbs_region_t reg = { buf, size };
    const tbs_pattern_t pat = { "48 8b ?? ?? 89 ff", &reg, 1, NULL };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    size_t matches = 0;
    double t0, t1;

    if (scanner == NULL || tbs_target_create(scanner, &pat, 1, &target) != tbs_status_success) {
        free(buf);
        return EXIT_FAILURE;
    }

    t0 = now_sec();
    for (int iter = 0; iter < 10; ++iter) {
        tbs_target_scan(target, count_cb, &matches);
    }
    t1 = now_sec();

    printf(
        "benchmark_single (%s): %.3f ms/scan, %.2f GB/s, matches=%zu\n",
        tbs_backend_string(tbs_scanner_backend(scanner)),
        ((t1 - t0) / 10.0) * 1e3,
        ((double)size * 10.0 / (t1 - t0)) / 1e9,
        matches
    );

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    free(buf);
    return EXIT_SUCCESS;
}
