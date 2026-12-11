#include "tbs_internal.h"
#include "test_common.h"

#include <stdio.h>
#include <string.h>

static void test_valid_tokens(void) {
    tbs_byte_t *bytes = NULL;
    size_t len = 0;
    tbs_status_t st;

    st = tbs_parse_signature("  48\t8B\n?\r??  b'01001000  b'01001??? b'????1010 ", &bytes, &len);
    TBS_CHECK(st == tbs_status_success);
    TBS_CHECK(len == 7);

    TBS_CHECK(bytes[0].value == 0x48 && bytes[0].mask == 0xff);
    TBS_CHECK(bytes[1].value == 0x8b && bytes[1].mask == 0xff);
    TBS_CHECK(bytes[2].value == 0x00 && bytes[2].mask == 0x00);
    TBS_CHECK(bytes[3].value == 0x00 && bytes[3].mask == 0x00);
    TBS_CHECK(bytes[4].value == 0x48 && bytes[4].mask == 0xff);
    TBS_CHECK(bytes[5].value == 0x48 && bytes[5].mask == 0xf8);
    TBS_CHECK(bytes[6].value == 0x0a && bytes[6].mask == 0x0f);

    tbs_free(bytes);
}

static void test_normalize_and_classify(void) {
    tbs_byte_t *bytes = NULL;
    uint8_t *values = NULL;
    uint8_t *masks = NULL;
    size_t len = 0;
    tbs_pattern_stats_t stats;

    TBS_CHECK(tbs_parse_signature("?? b'01001??? 89 ff ??", &bytes, &len) == tbs_status_success);
    TBS_CHECK(tbs_normalize_pattern(bytes, len, &values, &masks) == tbs_status_success);
    tbs_classify_pattern(bytes, len, &stats);

    TBS_CHECK(len == 5);
    TBS_CHECK(values[0] == 0x00 && masks[0] == 0x00);
    TBS_CHECK(values[1] == 0x48 && masks[1] == 0xf8);
    TBS_CHECK(values[2] == 0x89 && masks[2] == 0xff);
    TBS_CHECK(values[3] == 0xff && masks[3] == 0xff);
    TBS_CHECK(values[4] == 0x00 && masks[4] == 0x00);

    TBS_CHECK(stats.fixed_bytes == 2);
    TBS_CHECK(stats.wildcard_bytes == 2);
    TBS_CHECK(stats.fixed_bits == 5 + 8 + 8);
    TBS_CHECK(stats.first_fixed_byte == 2);
    TBS_CHECK(stats.last_fixed_byte == 3);
    TBS_CHECK(stats.fully_fixed == 0);
    TBS_CHECK(stats.fully_wildcard == 0);

    tbs_free(bytes);
    tbs_free(values);
    tbs_free(masks);
}

static void test_invalid_signatures(void) {
    const char *bad[] = {
        "",
        "   \t\r\n  ",
        "4",
        "48a",
        "4?",
        "?4",
        "???",
        "zz",
        "0x48",
        "b'",
        "b'01001",
        "b'010010001",
        "b'01001002",
        "B'01001000",
        "48,8b"
    };
    tbs_byte_t *bytes = NULL;
    size_t len = 0;

    TBS_CHECK(tbs_parse_signature(NULL, &bytes, &len) == tbs_status_invalid_argument);

    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        bytes = (tbs_byte_t *)(uintptr_t)0x1;
        len = 999;
        TBS_CHECK(tbs_parse_signature(bad[i], &bytes, &len) == tbs_status_invalid_pattern);
        TBS_CHECK(bytes == NULL);
        TBS_CHECK(len == 0);
    }
}

static void test_long_signature(void) {
    char sig[512 * 3 + 1];
    size_t pos = 0;
    tbs_byte_t *bytes = NULL;
    size_t len = 0;

    for (size_t i = 0; i < 200; ++i) {
        sig[pos++] = 'a';
        sig[pos++] = '5';
        sig[pos++] = (i + 1 == 200) ? '\0' : ' ';
    }

    TBS_CHECK(tbs_parse_signature(sig, &bytes, &len) == tbs_status_success);
    TBS_CHECK(len == 200);
    for (size_t i = 0; i < len; ++i) {
        TBS_CHECK(bytes[i].value == 0xa5 && bytes[i].mask == 0xff);
    }
    tbs_free(bytes);
}

int main(void) {
    test_valid_tokens();
    test_normalize_and_classify();
    test_invalid_signatures();
    test_long_signature();
    printf("test_parser passed\n");
    return 0;
}
