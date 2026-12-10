/*
 * TinyKernel - unit test framework
 *
 *   TEST(suite, name) {
 *       EXPECT_EQ(4, 2 + 2);
 *       ASSERT_TRUE(ptr != NULL);     // ASSERT_* leaves the test on failure
 *   }
 */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

struct unittest {
    const char *suite;
    const char *name;
    void (*fn)(void);
};

#define TEST(_suite, _name) \
    static void _test_##_suite##_##_name(void); \
    static const struct unittest _unittest_##_suite##_##_name \
        __USED __ALIGNED(sizeof(void *)) __SECTION("tk_tests") = { \
        .suite = #_suite, .name = #_name, .fn = _test_##_suite##_##_name }; \
    static void _test_##_suite##_##_name(void)

void unittest_fail(const char *file, int line, const char *expr, long long a, long long b, bool has_values);

#define EXPECT_TRUE(x) \
    do { if (!(x)) unittest_fail(__FILE__, __LINE__, #x, 0, 0, false); } while (0)
#define EXPECT_FALSE(x) EXPECT_TRUE(!(x))
#define _UT_CMP(a, op, b, fatal) \
    do { \
        long long _a = (long long)(a), _b = (long long)(b); \
        if (!(_a op _b)) { \
            unittest_fail(__FILE__, __LINE__, #a " " #op " " #b, _a, _b, true); \
            if (fatal) return; \
        } \
    } while (0)
#define EXPECT_EQ(a, b) _UT_CMP(a, ==, b, 0)
#define EXPECT_NE(a, b) _UT_CMP(a, !=, b, 0)
#define EXPECT_LT(a, b) _UT_CMP(a, <, b, 0)
#define EXPECT_LE(a, b) _UT_CMP(a, <=, b, 0)
#define EXPECT_GT(a, b) _UT_CMP(a, >, b, 0)
#define EXPECT_GE(a, b) _UT_CMP(a, >=, b, 0)
#define ASSERT_EQ(a, b) _UT_CMP(a, ==, b, 1)
#define ASSERT_NE(a, b) _UT_CMP(a, !=, b, 1)
#define ASSERT_TRUE(x) \
    do { if (!(x)) { unittest_fail(__FILE__, __LINE__, #x, 0, 0, false); return; } } while (0)

/* run all tests (suite == NULL) or one suite; returns the number of failed tests */
int unittest_run(const char *suite);
