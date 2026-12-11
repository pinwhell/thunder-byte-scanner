#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>
#include <string.h>

typedef struct api_rec_t {
    uint32_t pattern_id;
    uint32_t region_id;
    size_t offset;
    const void *user_data;
} api_rec_t;

typedef struct api_collect_t {
    api_rec_t items[16];
    size_t count;
} api_collect_t;

static tbs_action_t on_matches(const tbs_match_t *matches, size_t n, void *ud) {
    api_collect_t *col = (api_collect_t *)ud;
    for (size_t i = 0; i < n; ++i) {
        TBS_CHECK(col->count < 16);
        col->items[col->count].pattern_id = matches[i].pattern_id;
        col->items[col->count].region_id = matches[i].region_id;
        col->items[col->count].offset = matches[i].offset;
        col->items[col->count].user_data = matches[i].user_data;
        ++col->count;
    }
    return tbs_continue;
}

static void test_invalid_arguments(void) {
    const uint8_t buf[4] = { 1, 2, 3, 4 };
    const tbs_region_t valid_reg = { buf, sizeof(buf) };
    const tbs_region_t bad_reg = { NULL, 4 };
    const tbs_pattern_t valid_pat = { "01 02", &valid_reg, 1, NULL };
    const tbs_pattern_t bad_sig_ptr = { NULL, &valid_reg, 1, NULL };
    const tbs_pattern_t bad_reg_ptr = { "01 02", NULL, 1, NULL };
    const tbs_pattern_t zero_reg_cnt = { "01 02", &valid_reg, 0, NULL };
    const tbs_pattern_t bad_reg_data = { "01 02", &bad_reg, 1, NULL };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    TBS_CHECK(scanner != NULL);

    TBS_CHECK(tbs_target_create(NULL, &valid_pat, 1, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, NULL, 1, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &valid_pat, 0, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &valid_pat, 1, NULL) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &bad_sig_ptr, 1, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &bad_reg_ptr, 1, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &zero_reg_cnt, 1, &target) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &bad_reg_data, 1, &target) == tbs_status_invalid_argument);

    TBS_CHECK(tbs_target_scan(NULL, on_matches, NULL) == tbs_status_invalid_argument);
    TBS_CHECK(tbs_target_create(scanner, &valid_pat, 1, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, NULL, NULL) == tbs_status_invalid_argument);
    tbs_target_destroy(target);

    TBS_CHECK(tbs_status_string(tbs_status_success) != NULL);
    TBS_CHECK(tbs_status_string(tbs_status_invalid_argument) != NULL);
    TBS_CHECK(tbs_status_string(tbs_status_invalid_pattern) != NULL);
    TBS_CHECK(tbs_status_string(tbs_status_out_of_memory) != NULL);
    TBS_CHECK(tbs_status_string(tbs_status_unsupported_backend) != NULL);
    TBS_CHECK(tbs_status_string(tbs_status_internal_error) != NULL);
    TBS_CHECK(strcmp(tbs_status_string((tbs_status_t)999), "unknown status") == 0);

    tbs_destroy(scanner);
}

static void test_example_scenario(void) {
    static const uint8_t main_text[] = {
        0x90, 0x90, 0x90,
        0x48, 0x8b, 0x11, 0x22, 0x89, 0xff,
        0x90, 0x90,
        0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
        0x90
    };
    static const uint8_t plugin_text[] = {
        0x90, 0x90,
        0x40, 0x53, 0x48, 0x83, 0xec, 0x10,
        0x90, 0x90
    };
    static const uint8_t plugin_data[] = {
        0x00, 0x00,
        0x48, 0x45, 0x4c, 0x4c, 0x4f,
        0x00, 0x00
    };

    const tbs_region_t main_regions[] = { { main_text, sizeof(main_text) } };
    const tbs_region_t shared_regions[] = {
        { main_text, sizeof(main_text) },
        { plugin_text, sizeof(plugin_text) }
    };
    const tbs_region_t data_regions[] = { { plugin_data, sizeof(plugin_data) } };

    const int tag0 = 1001, tag1 = 1002, tag2 = 1003;
    const tbs_pattern_t patterns[] = {
        { "48 8b ?? ?? 89 ff", main_regions, 1, &tag0 },
        { "40 53 48 83 ec ?", shared_regions, 2, &tag1 },
        { "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111", data_regions, 1, &tag2 }
    };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;
    api_collect_t col = {0};

    TBS_CHECK(scanner != NULL);
    TBS_CHECK(tbs_target_create(scanner, patterns, 3, &target) == tbs_status_success);
    TBS_CHECK(tbs_target_scan(target, on_matches, &col) == tbs_status_success);
    TBS_CHECK(col.count == 4);

    int hits[4] = {0};
    for (size_t i = 0; i < col.count; ++i) {
        if (col.items[i].pattern_id == 0 && col.items[i].region_id == 0 &&
            col.items[i].offset == 3 && col.items[i].user_data == &tag0) hits[0] = 1;
        if (col.items[i].pattern_id == 1 && col.items[i].region_id == 0 &&
            col.items[i].offset == 11 && col.items[i].user_data == &tag1) hits[1] = 1;
        if (col.items[i].pattern_id == 1 && col.items[i].region_id == 1 &&
            col.items[i].offset == 2 && col.items[i].user_data == &tag1) hits[2] = 1;
        if (col.items[i].pattern_id == 2 && col.items[i].region_id == 0 &&
            col.items[i].offset == 2 && col.items[i].user_data == &tag2) hits[3] = 1;
    }
    TBS_CHECK(hits[0] && hits[1] && hits[2] && hits[3]);

    tbs_target_destroy(target);
    tbs_destroy(scanner);
}

int main(void) {
    test_invalid_arguments();
    test_example_scenario();
    printf("test_api passed\n");
    return 0;
}
