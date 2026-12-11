#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>

typedef struct region_res_t {
    size_t count;
    uint32_t region_ids[32];
    size_t offsets[32];
} region_res_t;

static tbs_action_t on_match(const tbs_match_t *matches, size_t n, void *ud) {
    region_res_t *res = (region_res_t *)ud;
    for (size_t i = 0; i < n; ++i) {
        TBS_CHECK(res->count < 32);
        res->region_ids[res->count] = matches[i].region_id;
        res->offsets[res->count] = matches[i].offset;
        ++res->count;
    }
    return tbs_continue;
}

int main(void) {
    const uint8_t split_pair[2][3] = {
        { 0x11, 0x22, 0xaa },
        { 0xbb, 0xcc, 0x33 }
    };
    const uint8_t unaligned_storage[] = {
        0x00, 0xaa, 0xbb, 0xcc, 0x99, 0xaa, 0xbb, 0xcc
    };

    const tbs_region_t no_cross_regions[] = {
        { NULL, 0 },
        { split_pair[0], sizeof(split_pair[0]) },
        { split_pair[1], sizeof(split_pair[1]) },
        { unaligned_storage + 1, sizeof(unaligned_storage) - 1 },
        { unaligned_storage, 2 }
    };

    const tbs_pattern_t pat = {
        "aa bb cc",
        no_cross_regions,
        sizeof(no_cross_regions) / sizeof(no_cross_regions[0]),
        NULL
    };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    region_res_t res = {0};

    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_target_create(scanner, &pat, 1, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, on_match, &res) == tbs_status_success);

    TBS_CHECK(res.count == 2);
    TBS_CHECK(res.region_ids[0] == 3 && res.offsets[0] == 0);
    TBS_CHECK(res.region_ids[1] == 3 && res.offsets[1] == 4);

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    printf("test_regions passed\n");
    return 0;
}
