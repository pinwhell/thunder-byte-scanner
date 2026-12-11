#include "tbs_internal.h"

#include <stdint.h>

void tbs_byte_buffer_init(tbs_byte_buffer_t *buf) {
    if (buf == NULL) {
        return;
    }
    buf->data = NULL;
    buf->count = 0;
    buf->capacity = 0;
}

void tbs_byte_buffer_destroy(tbs_byte_buffer_t *buf) {
    if (buf == NULL) {
        return;
    }
    tbs_free(buf->data);
    buf->data = NULL;
    buf->count = 0;
    buf->capacity = 0;
}

tbs_status_t tbs_byte_buffer_push(tbs_byte_buffer_t *buf, tbs_byte_t byte) {
    if (buf == NULL) {
        return tbs_status_invalid_argument;
    }

    if (buf->count == buf->capacity) {
        size_t new_cap;
        size_t alloc_bytes;
        tbs_byte_t *new_data;

        if (buf->capacity == 0) {
            new_cap = 16;
        } else {
            if (buf->capacity > SIZE_MAX / 2) {
                return tbs_status_out_of_memory;
            }
            new_cap = buf->capacity * 2;
        }

        if (!tbs_mul_size(new_cap, sizeof(tbs_byte_t), &alloc_bytes)) {
            return tbs_status_out_of_memory;
        }

        new_data = (tbs_byte_t *)tbs_realloc(buf->data, alloc_bytes);
        if (new_data == NULL) {
            return tbs_status_out_of_memory;
        }

        buf->data = new_data;
        buf->capacity = new_cap;
    }

    buf->data[buf->count++] = byte;
    return tbs_status_success;
}
