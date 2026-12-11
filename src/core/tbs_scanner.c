#include "tbs_internal.h"

tbs_scanner_t *tbs_create(tbs_backend_t backend) {
    uint32_t features = tbs_cpu_detect_features();
    tbs_backend_t selected;
    const tbs_backend_ops_t *ops;
    tbs_scanner_t *scanner;

    if (!tbs_backend_check_support(backend, features)) {
        return NULL;
    }

    selected = tbs_backend_select(backend, features);
    ops = tbs_backend_get_ops(selected);
    if (ops == NULL) {
        return NULL;
    }

    scanner = (tbs_scanner_t *)tbs_calloc(1, sizeof(*scanner));
    if (scanner == NULL) {
        return NULL;
    }

    scanner->backend = selected;
    scanner->cpu_features = features;
    scanner->ops = ops;
    return scanner;
}

void tbs_destroy(tbs_scanner_t *scanner) {
    tbs_free(scanner);
}

tbs_backend_t tbs_scanner_backend(const tbs_scanner_t *scanner) {
    if (scanner == NULL) {
        return tbs_backend_auto;
    }
    return scanner->backend;
}

int tbs_backend_is_supported(tbs_backend_t backend) {
    uint32_t features = tbs_cpu_detect_features();
    return tbs_backend_check_support(backend, features);
}
