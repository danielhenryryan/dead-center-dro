/* A very small test helper: count checks, print the ones that fail. */
#ifndef DC_TEST_H
#define DC_TEST_H

#include <stdio.h>

static int dc_checks, dc_failed;

#define CHECK(cond)                                                              \
    do {                                                                         \
        dc_checks++;                                                             \
        if (!(cond)) {                                                           \
            dc_failed++;                                                         \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);             \
        }                                                                        \
    } while (0)

#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        long long a_ = (long long)(a), b_ = (long long)(b);                      \
        dc_checks++;                                                             \
        if (a_ != b_) {                                                          \
            dc_failed++;                                                         \
            printf("  FAIL %s:%d  %s == %s  (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, a_, b_); \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                    \
    do {                                                                         \
        long long a_ = (long long)(a), b_ = (long long)(b), t_ = (long long)(tol); \
        dc_checks++;                                                             \
        if (a_ - b_ > t_ || b_ - a_ > t_) {                                      \
            dc_failed++;                                                         \
            printf("  FAIL %s:%d  %s ~ %s  (%lld vs %lld, tol %lld)\n", __FILE__, __LINE__, #a, #b, a_, b_, t_); \
        }                                                                        \
    } while (0)

#define TEST_END()                                                               \
    do {                                                                         \
        printf("%s: %d checks, %d failed\n", __FILE__, dc_checks, dc_failed);    \
        return dc_failed ? 1 : 0;                                                \
    } while (0)

#endif
