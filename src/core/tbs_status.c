#include "tbs_internal.h"

const char *tbs_status_string(tbs_status_t status) {
    switch (status) {
    case tbs_status_success:
        return "success";
    case tbs_status_invalid_argument:
        return "invalid argument";
    case tbs_status_invalid_pattern:
        return "invalid pattern";
    case tbs_status_out_of_memory:
        return "out of memory";
    case tbs_status_unsupported_backend:
        return "unsupported backend";
    case tbs_status_internal_error:
        return "internal error";
    default:
        return "unknown status";
    }
}

const char *tbs_backend_string(tbs_backend_t backend) {
    switch (backend) {
    case tbs_backend_auto:
        return "auto";
    case tbs_backend_scalar:
        return "scalar";
    case tbs_backend_sse42:
        return "sse4.2";
    case tbs_backend_avx2:
        return "avx2";
    case tbs_backend_avx512:
        return "avx512";
    default:
        return "unknown";
    }
}
