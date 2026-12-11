#include "tbs_internal.h"

#if TBS_ARCH_X86
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

static void tbs_cpuid(uint32_t leaf, uint32_t subleaf, uint32_t regs[4]) {
#if defined(_MSC_VER)
    int info[4];
    __cpuidex(info, (int)leaf, (int)subleaf);
    regs[0] = (uint32_t)info[0];
    regs[1] = (uint32_t)info[1];
    regs[2] = (uint32_t)info[2];
    regs[3] = (uint32_t)info[3];
#else
    __cpuid_count(leaf, subleaf, regs[0], regs[1], regs[2], regs[3]);
#endif
}

static uint64_t tbs_xgetbv0(void) {
#if defined(_MSC_VER)
    return (uint64_t)_xgetbv(0);
#else
    uint32_t eax = 0;
    uint32_t edx = 0;
    __asm__ volatile("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
    return ((uint64_t)edx << 32) | (uint64_t)eax;
#endif
}
#endif /* TBS_ARCH_X86 */

uint32_t tbs_cpu_detect_features(void) {
#if TBS_ARCH_X86
    uint32_t features = 0;
    uint32_t regs[4] = {0, 0, 0, 0};
    uint32_t max_leaf;
    int has_osxsave = 0;
    int has_avx = 0;
    uint64_t xcr0 = 0;

    tbs_cpuid(0, 0, regs);
    max_leaf = regs[0];
    if (max_leaf < 1) {
        return 0;
    }

    tbs_cpuid(1, 0, regs);
    if ((regs[2] & (1u << 20)) != 0u) {
        features |= TBS_CPU_SSE42;
    }

    has_osxsave = (regs[2] & (1u << 27)) != 0u;
    has_avx = (regs[2] & (1u << 28)) != 0u;

    if (has_osxsave) {
        xcr0 = tbs_xgetbv0();
    }

    if (max_leaf >= 7 && has_osxsave && has_avx) {
        int os_avx = (xcr0 & 0x06ULL) == 0x06ULL;
        int os_avx512 = (xcr0 & 0xE6ULL) == 0xE6ULL;

        tbs_cpuid(7, 0, regs);

        if (os_avx && (regs[1] & (1u << 5)) != 0u) {
            features |= TBS_CPU_AVX2;
        }

        if (os_avx512 &&
            (regs[1] & (1u << 16)) != 0u &&
            (regs[1] & (1u << 30)) != 0u) {
            features |= TBS_CPU_AVX512;
        }
    }

    return features;
#else
    return 0;
#endif
}
