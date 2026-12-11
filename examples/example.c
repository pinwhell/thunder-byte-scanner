#include "thunder_byte_scanner.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

/* memory regions */

static const uint8_t main_text[] = {
    0x90, 0x90, 0x90,
    0x48, 0x8b, 0x11, 0x22, 0x89, 0xff,
    0x90, 0x90,
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
    0x90
};

static const uint8_t plugin_text[] = {
    0x90, 0x90,
    0x40, 0x53, 0x48, 0x83, 0xec, 0x10,
    0x90, 0x90
};

static const uint8_t plugin_data[] = {
    0x00, 0x00,
    0x48, 0x45, 0x4c, 0x4c, 0x4f,
    0x00, 0x00
};


/* region collections */

static const tbs_region_t main_regions[] = {
    { main_text, sizeof(main_text) }
};

static const tbs_region_t shared_regions[] = {
    { main_text, sizeof(main_text) },
    { plugin_text, sizeof(plugin_text) }
};

static const tbs_region_t data_regions[] = {
    { plugin_data, sizeof(plugin_data) }
};


/* signature metadata */

typedef struct signature_info_t {
    const char *name;
    uint32_t database_id;
} signature_info_t;

static const signature_info_t signature_main = {
    "main_function", 1001
};

static const signature_info_t signature_shared = {
    "shared_instruction", 1002
};

static const signature_info_t signature_data = {
    "plugin_string", 1003
};


/* match callback */

static tbs_action_t on_matches(
    const tbs_match_t *matches,
    size_t match_count,
    void *user_data
) {
    (void)user_data;

    for (size_t i = 0; i < match_count; ++i) {
        const tbs_match_t *match = &matches[i];

        const signature_info_t *info =
            (const signature_info_t *)match->user_data;

        printf(
            "[match] %-20s pattern=%" PRIu32
            " region=%" PRIu32
            " offset=0x%zx database_id=%" PRIu32 "\n",
            info->name,
            match->pattern_id,
            match->region_id,
            match->offset,
            info->database_id
        );
    }

    return tbs_continue;
}


/* entry point */

int main(void) {
    tbs_scanner_t *scanner = NULL;
    tbs_target_t *target = NULL;

    const tbs_pattern_t patterns[] = {

        /*
         * Pattern 0:
         * Exact hexadecimal bytes with full-byte wildcards.
         */
        {
            "48 8b ?? ?? 89 ff",
            main_regions,
            sizeof(main_regions) / sizeof(main_regions[0]),
            &signature_main
        },

        /*
         * Pattern 1:
         * A single '?' is equivalent to '??'.
         * Both represent any byte.
         */
        {
            "40 53 48 83 ec ?",
            shared_regions,
            sizeof(shared_regions) / sizeof(shared_regions[0]),
            &signature_shared
        },

        /*
         * Pattern 2:
         * '?' inside a binary token represents a wildcard bit.
         *
         * b'01000??? matches bytes from 0x40 through 0x47.
         */
        {
            "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
            data_regions,
            sizeof(data_regions) / sizeof(data_regions[0]),
            &signature_data
        }
    };

    const size_t pattern_count =
        sizeof(patterns) / sizeof(patterns[0]);

    /* create scanner */

    scanner = tbs_create(tbs_backend_auto);

    if (scanner == NULL) {
        fprintf(stderr, "failed to create scanner\n");
        return EXIT_FAILURE;
    }

    /* compile patterns into a reusable target */

    tbs_status_t status = tbs_target_create(
        scanner,
        patterns,
        pattern_count,
        &target
    );

    if (status != tbs_status_success) {
        fprintf(
            stderr,
            "failed to create target: %s\n",
            tbs_status_string(status)
        );

        tbs_destroy(scanner);
        return EXIT_FAILURE;
    }

    /* execute scan */

    status = tbs_target_scan(
        target,
        on_matches,
        NULL
    );

    if (status != tbs_status_success) {
        fprintf(
            stderr,
            "scan failed: %s\n",
            tbs_status_string(status)
        );
    }

    /* cleanup */

    tbs_target_destroy(target);
    tbs_destroy(scanner);

    return status == tbs_status_success
        ? EXIT_SUCCESS
        : EXIT_FAILURE;
}
