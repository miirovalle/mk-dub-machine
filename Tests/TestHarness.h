#pragma once

// Minimal, dependency free test harness. Keeping the DSP tests free of JUCE
// means they build and run in about a second on any machine.

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace mkdub::test
{

struct TestCase
{
    const char* name;
    void (*fn)();
};

std::vector<TestCase>& registry();
void reportFailure (const char* file, int line, const std::string& message);
int failureTotal();

struct Registrar
{
    Registrar (const char* name, void (*fn)())
    {
        registry().push_back ({ name, fn });
    }
};

inline std::string describe (double value)
{
    char buffer[64];
    std::snprintf (buffer, sizeof (buffer), "%.6f", value);
    return buffer;
}

} // namespace mkdub::test

#define MK_TEST(name)                                                     \
    static void name();                                                   \
    static ::mkdub::test::Registrar mk_reg_##name (#name, name);          \
    static void name()

#define MK_CHECK(cond)                                                    \
    do {                                                                  \
        if (! (cond))                                                     \
            ::mkdub::test::reportFailure (__FILE__, __LINE__,             \
                                          "check failed: " #cond);        \
    } while (false)

#define MK_CHECK_NEAR(a, b, tol)                                          \
    do {                                                                  \
        const double mk_a = (double) (a);                                 \
        const double mk_b = (double) (b);                                 \
        if (std::abs (mk_a - mk_b) > (double) (tol))                      \
            ::mkdub::test::reportFailure (__FILE__, __LINE__,             \
                std::string ("expected ") + #a + " ~ " + #b + " ("          \
                + ::mkdub::test::describe (mk_a) + " vs "                   \
                + ::mkdub::test::describe (mk_b) + ")");                    \
    } while (false)

#define MK_CHECK_FINITE(v)                                                \
    do {                                                                  \
        if (! std::isfinite ((double) (v)))                               \
            ::mkdub::test::reportFailure (__FILE__, __LINE__,             \
                "not finite: " #v);                                       \
    } while (false)
