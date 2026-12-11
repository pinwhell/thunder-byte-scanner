#ifndef TBS_TEST_COMMON_H
#define TBS_TEST_COMMON_H

#include <stdio.h>
#include <stdlib.h>

#define TBS_CHECK(cond)                                                     \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(                                                        \
                stderr,                                                     \
                "CHECK FAILED: %s (%s:%d)\n",                               \
                #cond,                                                      \
                __FILE__,                                                   \
                __LINE__                                                    \
            );                                                              \
            abort();                                                        \
        }                                                                   \
    } while (0)

#endif /* TBS_TEST_COMMON_H */
