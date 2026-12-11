#ifndef TBS_CONFIG_H
#define TBS_CONFIG_H

#include <stddef.h>

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#define TBS_ARCH_X86 1
#else
#define TBS_ARCH_X86 0
#endif

#if defined(_MSC_VER)
#define TBS_INLINE static __forceinline
#else
#define TBS_INLINE static inline __attribute__((always_inline))
#endif

#define TBS_MATCH_BATCH_CAPACITY 128u
#define TBS_CANDIDATE_BATCH_CAPACITY 128u
#define TBS_TILE_SIZE ((size_t)65536u)
#define TBS_TILE_MIN_GROUP_SIZE ((size_t)4u)

#endif /* TBS_CONFIG_H */
