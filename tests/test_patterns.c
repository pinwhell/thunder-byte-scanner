#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct match_rec_t {
    uint32_t pattern_id;
    uint32_t region_id;
    size_t offset;
} match_rec_t;

typedef struct collect_t {
    match_rec_t items[256];
    size_t count;
} collect_t;

static tbs_action_t collect_cb(const tbs_match_t *matches, size_t count, void *ud) {
    collect_t *c = (collect_t *)ud;
    for (size_t i = 0; i < count; ++i) {
        TBS_CHECK(c->count < 256);
        c->items[c->count].pattern_id = matches[i].pattern_id;
        c->items[c->count].region_id = matches[i].region_id;
        c->items[c->count].offset = matches[i].offset;
        ++c->count;
    }
    return tbs_continue;
}

int main(void) {
    const uint8_t buf[] = {
        0x48, 0x8b, 0x11, 0x22, 0x89, 0xff,
        0x40, 0x47, 0x4f,
        0xaa, 0xbb, 0xcc
    };
    const tbs_region_t reg = { buf, sizeof(buf) };

    const tbs_pattern_t patterns[] = {
        { "48 8b ?? ?? 89 ff", &reg, 1, NULL },
        { "48 8b ?? ?? 89 ff", &reg, 1, NULL },
        { "b'01000??? b'01000111 b'0100111?", &reg, 1, NULL },
        { "cc", &reg, 1, NULL },
        { "? ?? ? ?? ? ?? ? ?? ? ??", &reg, 1, NULL }
    };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    collect_t col = {0};

    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_target_create(scanner, patterns, 5, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, collect_cb, &col) == tbs_status_success);

    TBS_CHECK(col.count == 7);

    int found_p0 = 0, found_p1 = 0, found_p2 = 0, found_p3 = 0, found_p4 = 0;
    for (size_t i = 0; i < col.count; ++i) {
        if (col.items[i].pattern_id == 0 && col.items[i].offset == 0) ++found_p0;
        if (col.items[i].pattern_id == 1 && col.items[i].offset == 0) ++found_p1;
        if (col.items[i].pattern_id == 2 && col.items[i].offset == 6) ++found_p2;
        if (col.items[i].pattern_id == 3 && col.items[i].offset == 11) ++found_p3;
        if (col.items[i].pattern_id == 4 && col.items[i].offset <= 2) ++found_p4;
    }
    TBS_CHECK(found_p0 == 1);
    TBS_CHECK(found_p1 == 1);
    TBS_CHECK(found_p2 == 1);
    TBS_CHECK(found_p3 == 1);
    TBS_CHECK(found_p4 == 3);

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    printf("test_patterns passed\n");
    return 0;
}
