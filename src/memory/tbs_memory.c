#include "tbs_internal.h"

#include <stdint.h>
#include <stdlib.h>

void *tbs_malloc(size_t size) {
    return malloc(size == 0 ? 1 : size);
}

void *tbs_calloc(size_t count, size_t size) {
    if (count == 0 || size == 0) {
        return calloc(1, 1);
    }
    return calloc(count, size);
}

void *tbs_realloc(void *ptr, size_t size) {
    return realloc(ptr, size == 0 ? 1 : size);
}

void tbs_free(void *ptr) {
    free(ptr);
}

int tbs_mul_size(size_t a, size_t b, size_t *out) {
    if (out == NULL) {
        return 0;
    }
    if (a != 0 && b > SIZE_MAX / a) {
        return 0;
    }
    *out = a * b;
    return 1;
}

int tbs_add_size(size_t a, size_t b, size_t *out) {
    if (out == NULL) {
        return 0;
    }
    if (a > SIZE_MAX - b) {
        return 0;
    }
    *out = a + b;
    return 1;
}
