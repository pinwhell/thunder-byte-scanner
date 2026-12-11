#include "tbs_internal.h"

int tbs_backend_check_support(tbs_backend_t backend, uint32_t cpu_features) {
    switch (backend) {
    case tbs_backend_auto:
    case tbs_backend_scalar:
        return 1;
    case tbs_backend_sse42:
        return (cpu_features & TBS_CPU_SSE42) != 0u;
    case tbs_backend_avx2:
        return (cpu_features & TBS_CPU_AVX2) != 0u;
    case tbs_backend_avx512:
        return (cpu_features & TBS_CPU_AVX512) != 0u;
    default:
        return 0;
    }
}

tbs_backend_t tbs_backend_select(tbs_backend_t requested, uint32_t cpu_features) {
    if (requested != tbs_backend_auto) {
        return requested;
    }

    if ((cpu_features & TBS_CPU_AVX512) != 0u) {
        return tbs_backend_avx512;
    }
    if ((cpu_features & TBS_CPU_AVX2) != 0u) {
        return tbs_backend_avx2;
    }
    if ((cpu_features & TBS_CPU_SSE42) != 0u) {
        return tbs_backend_sse42;
    }
    return tbs_backend_scalar;
}

const tbs_backend_ops_t *tbs_backend_get_ops(tbs_backend_t backend) {
    switch (backend) {
    case tbs_backend_scalar:
        return &tbs_scalar_ops;
    case tbs_backend_sse42:
        return &tbs_sse42_ops;
    case tbs_backend_avx2:
        return &tbs_avx2_ops;
    case tbs_backend_avx512:
        return &tbs_avx512_ops;
    default:
        return NULL;
    }
}
