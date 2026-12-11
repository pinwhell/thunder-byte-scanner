#include "tbs_internal.h"

static int tbs_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

static int tbs_hex_digit(char c, uint8_t *out) {
    if (c >= '0' && c <= '9') {
        *out = (uint8_t)(c - '0');
        return 1;
    }
    if (c >= 'a' && c <= 'f') {
        *out = (uint8_t)(c - 'a' + 10);
        return 1;
    }
    if (c >= 'A' && c <= 'F') {
        *out = (uint8_t)(c - 'A' + 10);
        return 1;
    }
    return 0;
}

static tbs_status_t tbs_parse_token(const char *tok, size_t len, tbs_byte_t *out_byte) {
    if (len == 1) {
        if (tok[0] == '?') {
            out_byte->value = 0x00;
            out_byte->mask = 0x00;
            return tbs_status_success;
        }
        return tbs_status_invalid_pattern;
    }

    if (len == 2) {
        uint8_t hi;
        uint8_t lo;

        if (tok[0] == '?' && tok[1] == '?') {
            out_byte->value = 0x00;
            out_byte->mask = 0x00;
            return tbs_status_success;
        }

        if (tbs_hex_digit(tok[0], &hi) && tbs_hex_digit(tok[1], &lo)) {
            out_byte->value = (uint8_t)((hi << 4) | lo);
            out_byte->mask = 0xff;
            return tbs_status_success;
        }

        return tbs_status_invalid_pattern;
    }

    if (len == 10 && tok[0] == 'b' && tok[1] == '\'') {
        uint8_t val = 0;
        uint8_t msk = 0;

        for (size_t i = 0; i < 8; ++i) {
            uint8_t bit = (uint8_t)(1u << (7u - i));
            char c = tok[2 + i];

            if (c == '0') {
                msk |= bit;
            } else if (c == '1') {
                val |= bit;
                msk |= bit;
            } else if (c == '?') {
                /* Wildcard bit: leave both value and mask bits clear. */
            } else {
                return tbs_status_invalid_pattern;
            }
        }

        out_byte->value = val;
        out_byte->mask = msk;
        return tbs_status_success;
    }

    return tbs_status_invalid_pattern;
}

tbs_status_t tbs_parse_signature(
    const char *signature,
    tbs_byte_t **out_bytes,
    size_t *out_length
) {
    tbs_byte_buffer_t buf;
    const char *p;

    if (out_bytes == NULL || out_length == NULL) {
        return tbs_status_invalid_argument;
    }

    *out_bytes = NULL;
    *out_length = 0;

    if (signature == NULL) {
        return tbs_status_invalid_argument;
    }

    tbs_byte_buffer_init(&buf);
    p = signature;

    while (*p != '\0') {
        const char *start;
        size_t tok_len;
        tbs_byte_t parsed;
        tbs_status_t status;

        while (*p != '\0' && tbs_is_space(*p)) {
            ++p;
        }
        if (*p == '\0') {
            break;
        }

        start = p;
        while (*p != '\0' && !tbs_is_space(*p)) {
            ++p;
        }
        tok_len = (size_t)(p - start);

        status = tbs_parse_token(start, tok_len, &parsed);
        if (status != tbs_status_success) {
            tbs_byte_buffer_destroy(&buf);
            return status;
        }

        status = tbs_byte_buffer_push(&buf, parsed);
        if (status != tbs_status_success) {
            tbs_byte_buffer_destroy(&buf);
            return status;
        }
    }

    if (buf.count == 0) {
        tbs_byte_buffer_destroy(&buf);
        return tbs_status_invalid_pattern;
    }

    *out_bytes = buf.data;
    *out_length = buf.count;
    return tbs_status_success;
}
