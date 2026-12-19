#ifndef SCALE_CHECK_H
#define SCALE_CHECK_H

/*
 * The C twin of gina's check.hpp: CHECK and NEAR count and report, and a
 * suite's main returns summary(), so ctest sees a failure as a non-zero
 * exit. No framework, no dependencies. One suite per file, so the counters
 * can be static.
 */

#include <math.h>
#include <stdio.h>

static int check_count;
static int check_failures;

static inline int summary(const char *suite)
{
    printf("%d checks, %d failures (%s)\n", check_count, check_failures, suite);
    return check_failures == 0 ? 0 : 1;
}

#define CHECK(cond)                                                                                \
    do                                                                                             \
    {                                                                                              \
        ++check_count;                                                                             \
        if (!(cond))                                                                               \
        {                                                                                          \
            ++check_failures;                                                                      \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                 \
        }                                                                                          \
    } while (0)

#define NEAR(actual, want, tolerance)                                                              \
    do                                                                                             \
    {                                                                                              \
        ++check_count;                                                                             \
        const double near_a = (double)(actual);                                                    \
        const double near_w = (double)(want);                                                      \
        if (fabs(near_a - near_w) > (tolerance))                                                   \
        {                                                                                          \
            ++check_failures;                                                                      \
            printf("FAIL %s:%d: %s = %.17g, want %.17g (+-%g)\n", __FILE__, __LINE__, #actual,     \
                   near_a, near_w, (double)(tolerance));                                           \
        }                                                                                          \
    } while (0)

#endif
