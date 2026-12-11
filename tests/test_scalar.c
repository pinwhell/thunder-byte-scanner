#include "tbs_internal.h"
#include "test_common.h"

#include <stdio.h>

typedef struct overlap_res_t {
    size_t count;
    size_t offsets[16];
} overlap_res_t;

static tbs_action_t on_match(const tbs_match_t *matches, size_t n, void *ud) {
    overlap_res_t *res = (overlap_res_t *)ud;
    for (size_t i = 0; i < n; ++i) {
        TBS_CHECK(res->count < 16);
        res->offsets[res->count++] = matches[i].offset;
    }
    return tbs_continue;
}

int main(void) {
    const uint8_t data[] = { 0x41, 0x41, 0x41, 0x41 };
    const tbs_region_t reg = { data, sizeof(data) };
    const tbs_pattern_t pat = { "41 41", &reg, 1, NULL };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_scalar);
    tbs_target_t *target = NULL;
    overlap_res_t res = {0};

    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_scanner_backend(scanner) == tbs_backend_scalar);
    TBS_CHECK(tbs_target_create(scanner, &pat, 1, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, on_match, &res) == tbs_status_success);

    TBS_CHECK(res.count == 3);
    TBS_CHECK(res.offsets[0] == 0);
    TBS_CHECK(res.offsets[1] == 1);
    TBS_CHECK(res.offsets[2] == 2);

    {
        const tbs_byte_t ref[2] = { { 0x41, 0xff }, { 0x40, 0xfe } };
        TBS_CHECK(tbs_verify_scalar_bytes(data, ref, 2) == 1);
    }

    tbs_target_destroy(target);
    tbs_destroy(scanner);
    printf("test_scalar passed\n");
    return 0;
}
