/*
 * test_framework.h - Minimal unit test framework for vdboot
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _TEST_FRAMEWORK_H_
#define _TEST_FRAMEWORK_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int _tf_total __attribute__((unused)) = 0;
static int _tf_passed __attribute__((unused)) = 0;
static int _tf_failed __attribute__((unused)) = 0;

#define TEST_COLOR_RED      "\033[1;31m"
#define TEST_COLOR_GREEN    "\033[1;32m"
#define TEST_COLOR_YELLOW   "\033[1;33m"
#define TEST_COLOR_CYAN     "\033[1;36m"
#define TEST_COLOR_RESET    "\033[0m"

#define TEST_SUITE_BEGIN(name) \
    printf(TEST_COLOR_CYAN "\n=== Test Suite: %s ===\n" TEST_COLOR_RESET, name)

#define TEST_SUITE_END() \
    printf(TEST_COLOR_CYAN "\n--- Results: %d total, " \
           TEST_COLOR_GREEN "%d passed" TEST_COLOR_CYAN ", " \
           "%s%d failed" TEST_COLOR_RESET "\n", \
           _tf_total, _tf_passed, \
           _tf_failed > 0 ? TEST_COLOR_RED : TEST_COLOR_GREEN, \
           _tf_failed)

#define RUN_TEST(func) do { \
    _tf_total++; \
    printf("  %-50s ", #func); \
    fflush(stdout); \
    if (func() == 0) { \
        _tf_passed++; \
        printf(TEST_COLOR_GREEN "[PASS]" TEST_COLOR_RESET "\n"); \
    } else { \
        _tf_failed++; \
        printf(TEST_COLOR_RED "[FAIL]" TEST_COLOR_RESET "\n"); \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_EQ failed: %s == %s (got %lld vs %lld) at %s:%d" \
                TEST_COLOR_RESET, \
                #a, #b, (long long)(a), (long long)(b), __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_NE failed: %s != %s at %s:%d" \
                TEST_COLOR_RESET, \
                #a, #b, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_TRUE failed: %s at %s:%d" \
                TEST_COLOR_RESET, \
                #expr, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_FALSE(expr) do { \
    if ((expr)) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_FALSE failed: %s at %s:%d" \
                TEST_COLOR_RESET, \
                #expr, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_STR_EQ failed: \"%s\" vs \"%s\" at %s:%d" \
                TEST_COLOR_RESET, \
                (a), (b), __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_MEM_EQ(a, b, n) do { \
    if (memcmp((a), (b), (n)) != 0) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_MEM_EQ failed at %s:%d" \
                TEST_COLOR_RESET, \
                __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_NULL(ptr) do { \
    if ((ptr) != NULL) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_NULL failed: %s at %s:%d" \
                TEST_COLOR_RESET, \
                #ptr, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

#define ASSERT_NOT_NULL(ptr) do { \
    if ((ptr) == NULL) { \
        fprintf(stderr, "\n    " TEST_COLOR_RED \
                "ASSERT_NOT_NULL failed: %s at %s:%d" \
                TEST_COLOR_RESET, \
                #ptr, __FILE__, __LINE__); \
        return 1; \
    } \
} while (0)

static inline int test_get_fail_count(void) { return _tf_failed; }

#endif /* _TEST_FRAMEWORK_H_ */
