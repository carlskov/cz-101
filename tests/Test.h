#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace testing
{
struct TestCase
{
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

// Global failure count, defined in test_main.cpp.
extern int& failureCount();

struct Registrar
{
    Registrar (const char* name, void (*fn)()) { registry().push_back ({ name, fn }); }
};

/** Registers a test case. */
#define TEST_CASE(name) \
    static void name(); \
    static testing::Registrar registrar_##name (#name, &name); \
    static void name()

/** Fails the current test if `cond` is false. */
#define CHECK(cond)                                                                        \
    do {                                                                                   \
        if (! (cond)) {                                                                    \
            std::printf ("  FAILED: %s  (%s:%d)\n", #cond, __FILE__, __LINE__);            \
            ++testing::failureCount();                                                     \
        }                                                                                  \
    } while (false)

#define CHECK_NEAR(actual, expected, tolerance)                                            \
    do {                                                                                   \
        const double a_ = (double) (actual);                                               \
        const double e_ = (double) (expected);                                             \
        if (std::abs (a_ - e_) > (double) (tolerance)) {                                   \
            std::printf ("  FAILED: %s ~= %s  (%g vs %g)  (%s:%d)\n",                      \
                         #actual, #expected, a_, e_, __FILE__, __LINE__);                  \
            ++testing::failureCount();                                                     \
        }                                                                                  \
    } while (false)

} // namespace testing
