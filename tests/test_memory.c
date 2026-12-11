#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tbs_action_t count_matches(const tbs_match_t *matches, size_t count, void *ud) {
    (void)matches;
    size_t *total = (size_t *)ud;
    *total += count;
    return tbs_continue;
}

int main(void) {
    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    uint8_t data[] = { 0x10, 0x20, 0x30, 0x40, 0x10, 0x20, 0x30, 0x40 };
    tbs_region_t *regions = (tbs_region_t *)malloc(sizeof(tbs_region_t));
    char *sig_copy = (char *)malloc(12);
    tbs_pattern_t *pats = (tbs_pattern_t *)malloc(sizeof(tbs_pattern_t));
    size_t total = 0;

    TBS_CHECK(scanner != NULL && regions != NULL && sig_copy != NULL && pats != NULL);
    memcpy(sig_copy, "10 20 30 40", 12);
    regions[0].data = data;
    regions[0].size = sizeof(data);
    pats[0].signature = sig_copy;
    pats[0].regions = regions;
    pats[0].region_count = 1;
    pats[0].user_data = NULL;

    TBS_CHECK(tbs_target_create(scanner, pats, 1, &target) == tbs_status_success);

    free(sig_copy);
    free(regions);
    free(pats);

    TBS_CHECK(tbs_target_scan(target, count_matches, &total) == tbs_status_success);
    TBS_CHECK(total == 2);
    TBS_CHECK(tbs_target_scan(target, count_matches, &total) == tbs_status_success);
    TBS_CHECK(total == 4);

    tbs_target_destroy(target);
    target = (tbs_target_t *)(uintptr_t)0x1;

    {
        tbs_region_t reg = { data, sizeof(data) };
        tbs_pattern_t bad_pats[2] = {
            { "10 20", &reg, 1, NULL },
            { "bad_sig", &reg, 1, NULL }
        };
        TBS_CHECK(tbs_target_create(scanner, bad_pats, 2, &target) == tbs_status_invalid_pattern);
        TBS_CHECK(target == NULL);
    }

    tbs_target_destroy(NULL);
    tbs_destroy(scanner);
    tbs_destroy(NULL);

    printf("test_memory passed\n");
    return 0;
}
