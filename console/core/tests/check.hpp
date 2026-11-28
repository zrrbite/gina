#pragma once

/*
 * The assertion idiom every gina suite uses: CHECK and NEAR count and report,
 * and a suite's main returns summary(), so ctest sees a failure as a non-zero
 * exit. No framework, no dependencies.
 */

#include <cmath>
#include <cstdio>

namespace ginatest
{

inline int &checks()
{
    static int n = 0;
    return n;
}

inline int &failures()
{
    static int n = 0;
    return n;
}

inline int summary(const char *_suite)
{
    std::printf("%d checks, %d failures (%s)\n", checks(), failures(), _suite);
    return failures() == 0 ? 0 : 1;
}

} // namespace ginatest

#define CHECK(cond)                                                                                \
    do                                                                                             \
    {                                                                                              \
        ++ginatest::checks();                                                                      \
        if (!(cond))                                                                               \
        {                                                                                          \
            ++ginatest::failures();                                                                \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                            \
        }                                                                                          \
    } while (0)

#define NEAR(a, b, eps)                                                                            \
    do                                                                                             \
    {                                                                                              \
        ++ginatest::checks();                                                                      \
        const double va_ = (a), vb_ = (b);                                                         \
        if (!(std::fabs(va_ - vb_) <= (eps)))                                                      \
        {                                                                                          \
            ++ginatest::failures();                                                                \
            std::printf("FAIL %s:%d: %s = %g, want %g (+-%g)\n", __FILE__, __LINE__, #a, va_, vb_, \
                        static_cast<double>(eps));                                                 \
        }                                                                                          \
    } while (0)
