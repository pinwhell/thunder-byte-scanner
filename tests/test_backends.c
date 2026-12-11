#include "thunder_byte_scanner.h"
#include "test_common.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    tbs_scanner_t *auto_scanner = tbs_create(tbs_backend_auto);
    tbs_scanner_t *scalar_scanner = tbs_create(tbs_backend_scalar);
    tbs_backend_t selected;

    TBS_CHECK(auto_scanner != NULL);
    TBS_CHECK(scalar_scanner != NULL);

    selected = tbs_scanner_backend(auto_scanner);
    TBS_CHECK(selected != tbs_backend_auto);
    TBS_CHECK(tbs_backend_is_supported(selected));
    TBS_CHECK(tbs_backend_is_supported(tbs_backend_scalar) == 1);
    TBS_CHECK(tbs_backend_is_supported(tbs_backend_auto) == 1);
    TBS_CHECK(tbs_backend_is_supported((tbs_backend_t)999) == 0);
    TBS_CHECK(tbs_scanner_backend(scalar_scanner) == tbs_backend_scalar);

    TBS_CHECK(tbs_create((tbs_backend_t)999) == NULL);

    const tbs_backend_t list[] = {
        tbs_backend_scalar,
        tbs_backend_sse42,
        tbs_backend_avx2,
        tbs_backend_avx512
    };
    for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); ++i) {
        tbs_scanner_t *s = tbs_create(list[i]);
        if (tbs_backend_is_supported(list[i])) {
            TBS_CHECK(s != NULL);
            TBS_CHECK(tbs_scanner_backend(s) == list[i]);
            tbs_destroy(s);
        } else {
            TBS_CHECK(s == NULL);
        }
        TBS_CHECK(tbs_backend_string(list[i]) != NULL);
    }

    TBS_CHECK(strcmp(tbs_backend_string((tbs_backend_t)999), "unknown") == 0);
    TBS_CHECK(tbs_scanner_backend(NULL) == tbs_backend_auto);

    tbs_destroy(auto_scanner);
    tbs_destroy(scalar_scanner);
    printf("test_backends passed\n");
    return 0;
}
