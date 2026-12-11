#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct match_list_t {
    tbs_match_t *items;
    size_t count;
    size_t capacity;
} match_list_t;

static tbs_action_t collect_all(const tbs_match_t *matches, size_t n, void *ud) {
    match_list_t *list = (match_list_t *)ud;
    if (list->count + n > list->capacity) {
        size_t new_cap = list->capacity == 0 ? 256 : list->capacity * 2;
        while (new_cap < list->count + n) {
            new_cap *= 2;
        }
        list->items = (tbs_match_t *)realloc(list->items, new_cap * sizeof(tbs_match_t));
        TBS_CHECK(list->items != NULL);
        list->capacity = new_cap;
    }
    memcpy(list->items + list->count, matches, n * sizeof(tbs_match_t));
    list->count += n;
    return tbs_continue;
}

static int cmp_match(const void *a, const void *b) {
    const tbs_match_t *x = (const tbs_match_t *)a;
    const tbs_match_t *y = (const tbs_match_t *)b;
    if (x->pattern_id != y->pattern_id) return x->pattern_id < y->pattern_id ? -1 : 1;
    if (x->region_id != y->region_id) return x->region_id < y->region_id ? -1 : 1;
    if (x->offset != y->offset) return x->offset < y->offset ? -1 : 1;
    return 0;
}

static void run_equivalence_for_backend(
    tbs_backend_t backend,
    const tbs_pattern_t *patterns,
    size_t pattern_count,
    const match_list_t *expected
) {
    if (!tbs_backend_is_supported(backend)) {
        printf("skipping unsupported backend %s\n", tbs_backend_string(backend));
        return;
    }

    tbs_scanner_t *scanner = tbs_create(backend);
    tbs_target_t *target = NULL;
    match_list_t actual = {0};

    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_target_create(scanner, patterns, pattern_count, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, collect_all, &actual) == tbs_status_success);

    qsort(actual.items, actual.count, sizeof(tbs_match_t), cmp_match);

    TBS_CHECK(actual.count == expected->count);
    for (size_t i = 0; i < actual.count; ++i) {
        TBS_CHECK(actual.items[i].pattern_id == expected->items[i].pattern_id);
        TBS_CHECK(actual.items[i].region_id == expected->items[i].region_id);
        TBS_CHECK(actual.items[i].offset == expected->items[i].offset);
        TBS_CHECK(actual.items[i].user_data == expected->items[i].user_data);
    }

    free(actual.items);
    tbs_target_destroy(target);
    tbs_destroy(scanner);
    printf("backend %s matched scalar (%zu matches)\n", tbs_backend_string(backend), expected->count);
}

int main(void) {
    enum { BUF_SIZE = 140000 };
    uint8_t *buf = (uint8_t *)malloc(BUF_SIZE);
    uint8_t small_buf[300];
    TBS_CHECK(buf != NULL);

    uint32_t rng = 0x12345678u;
    for (size_t i = 0; i < BUF_SIZE; ++i) {
        rng = rng * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(rng >> 24);
    }
    for (size_t i = 0; i < sizeof(small_buf); ++i) {
        small_buf[i] = (uint8_t)(i & 0x0f);
    }

    for (size_t off = 0; off < 300; off += 13) {
        buf[off] = 0x48;
        buf[off + 1] = 0x8b;
        buf[off + 2] = (uint8_t)off;
        buf[off + 3] = 0x89;
        buf[off + 4] = 0xff;
    }
    for (size_t i = 0; i < 67; ++i) {
        buf[127 + i] = (uint8_t)(0xa0 + (i % 17));
        buf[BUF_SIZE - 67 + i] = (uint8_t)(0xa0 + (i % 17));
    }

    const tbs_region_t big_regs[] = {
        { buf, BUF_SIZE },
        { buf + 3, 517 }
    };
    const tbs_region_t small_regs[] = {
        { small_buf + 1, sizeof(small_buf) - 1 }
    };

    char long_sig[67 * 3 + 1];
    size_t sp = 0;
    for (size_t i = 0; i < 67; ++i) {
        uint8_t b = (uint8_t)(0xa0 + (i % 17));
        static const char hex[] = "0123456789abcdef";
        if (i == 10 || i == 35) {
            long_sig[sp++] = '?';
            long_sig[sp++] = '?';
        } else {
            long_sig[sp++] = hex[b >> 4];
            long_sig[sp++] = hex[b & 0xf];
        }
        long_sig[sp++] = (i + 1 == 67) ? '\0' : ' ';
    }

    const int ud0 = 10, ud1 = 20, ud2 = 30, ud3 = 40, ud4 = 50;
    const tbs_pattern_t patterns[] = {
        { "48 8b ?? 89 ff", big_regs, 2, &ud0 },
        { "48 ?? ?? 89", big_regs, 2, &ud1 },
        { "b'0000010? b'0000011?", small_regs, 1, &ud2 },
        { long_sig, big_regs, 1, &ud3 },
        { "?? ??", small_regs, 1, &ud4 }
    };

    tbs_scanner_t *scalar_scanner = tbs_create(tbs_backend_scalar);
    tbs_target_t *scalar_target = NULL;
    match_list_t expected = {0};

    TBS_CHECK(scalar_scanner != NULL);
    TBS_CHECK(tbs_target_create(scalar_scanner, patterns, 5, &scalar_target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(scalar_target, collect_all, &expected) == tbs_status_success);
    qsort(expected.items, expected.count, sizeof(tbs_match_t), cmp_match);
    TBS_CHECK(expected.count > 250);

    run_equivalence_for_backend(tbs_backend_sse42, patterns, 5, &expected);
    run_equivalence_for_backend(tbs_backend_avx2, patterns, 5, &expected);
    run_equivalence_for_backend(tbs_backend_avx512, patterns, 5, &expected);
    run_equivalence_for_backend(tbs_backend_auto, patterns, 5, &expected);

    free(expected.items);
    tbs_target_destroy(scalar_target);
    tbs_destroy(scalar_scanner);
    free(buf);
    printf("test_simd passed\n");
    return 0;
}
