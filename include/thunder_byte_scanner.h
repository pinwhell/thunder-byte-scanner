#ifndef THUNDER_BYTE_SCANNER_H
#define THUNDER_BYTE_SCANNER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
    #if defined(TBS_BUILDING_SHARED)
        #define TBS_API __declspec(dllexport)
    #elif defined(TBS_USE_SHARED)
        #define TBS_API __declspec(dllimport)
    #else
        #define TBS_API
    #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
    #define TBS_API __attribute__((visibility("default")))
#else
    #define TBS_API
#endif

typedef struct tbs_scanner_t tbs_scanner_t;
typedef struct tbs_target_t tbs_target_t;

typedef enum tbs_status_t {
    tbs_status_success = 0,
    tbs_status_invalid_argument,
    tbs_status_invalid_pattern,
    tbs_status_out_of_memory,
    tbs_status_unsupported_backend,
    tbs_status_internal_error
} tbs_status_t;

typedef enum tbs_backend_t {
    tbs_backend_auto = 0,
    tbs_backend_scalar,
    tbs_backend_sse42,
    tbs_backend_avx2,
    tbs_backend_avx512
} tbs_backend_t;

typedef enum tbs_action_t {
    tbs_continue = 0,
    tbs_stop = 1
} tbs_action_t;

typedef struct tbs_region_t {
    const void *data;
    size_t size;
} tbs_region_t;

typedef struct tbs_pattern_t {
    const char *signature;
    const tbs_region_t *regions;
    size_t region_count;
    const void *user_data;
} tbs_pattern_t;

typedef struct tbs_match_t {
    uint32_t pattern_id;
    uint32_t region_id;
    size_t offset;
    const void *user_data;
} tbs_match_t;

typedef tbs_action_t (*tbs_callback_t)(
    const tbs_match_t *matches,
    size_t match_count,
    void *user_data
);

TBS_API tbs_scanner_t *tbs_create(tbs_backend_t backend);
TBS_API void tbs_destroy(tbs_scanner_t *scanner);

TBS_API tbs_status_t tbs_target_create(
    tbs_scanner_t *scanner,
    const tbs_pattern_t *patterns,
    size_t pattern_count,
    tbs_target_t **out_target
);

TBS_API void tbs_target_destroy(tbs_target_t *target);

TBS_API tbs_status_t tbs_target_scan(
    tbs_target_t *target,
    tbs_callback_t callback,
    void *user_data
);

TBS_API const char *tbs_status_string(tbs_status_t status);

TBS_API tbs_backend_t tbs_scanner_backend(const tbs_scanner_t *scanner);
TBS_API const char *tbs_backend_string(tbs_backend_t backend);
TBS_API int tbs_backend_is_supported(tbs_backend_t backend);

#ifdef __cplusplus
}
#endif

#endif /* THUNDER_BYTE_SCANNER_H */
