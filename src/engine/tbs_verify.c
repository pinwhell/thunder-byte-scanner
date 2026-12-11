#include "tbs_internal.h"

int tbs_verify_scalar_bytes(
    const uint8_t *memory,
    const tbs_byte_t *pattern,
    size_t length
) {
    for (size_t i = 0; i < length; ++i) {
        if (((memory[i] ^ pattern[i].value) & pattern[i].mask) != 0) {
            return 0;
        }
    }
    return 1;
}

int tbs_verify_scalar_soa(
    const uint8_t *memory,
    const uint8_t *values,
    const uint8_t *masks,
    size_t length
) {
    for (size_t i = 0; i < length; ++i) {
        if ((memory[i] & masks[i]) != values[i]) {
            return 0;
        }
    }
    return 1;
}
