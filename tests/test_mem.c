/*
 * test_mem.c - Unit tests for memory operations (vd_memcpy, vd_memset, etc.)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "test_framework.h"
#include "host_types.h"

/* Pull in the implementations directly */
void vd_memcpy(void *dst, const void *src, vd_size n)
{
    vd_u8 *d = dst;
    const vd_u8 *s = src;
    while (n--)
        *d++ = *s++;
}

void vd_memset(void *dst, vd_u8 val, vd_size n)
{
    vd_u8 *d = dst;
    while (n--)
        *d++ = val;
}

int vd_memcmp(const void *a, const void *b, vd_size n)
{
    const vd_u8 *pa = a;
    const vd_u8 *pb = b;
    while (n--) {
        if (*pa != *pb)
            return *pa - *pb;
        pa++;
        pb++;
    }
    return 0;
}

void vd_memzero(void *dst, vd_size n)
{
    vd_memset(dst, 0, n);
}

/* --- Tests --- */

static int test_memcpy_basic(void)
{
    vd_u8 src[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    vd_u8 dst[16] = {0};

    vd_memcpy(dst, src, 16);
    ASSERT_MEM_EQ(dst, src, 16);
    return 0;
}

static int test_memcpy_zero_length(void)
{
    vd_u8 src[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    vd_u8 dst[4] = {0};

    vd_memcpy(dst, src, 0);
    ASSERT_EQ(dst[0], 0);
    ASSERT_EQ(dst[1], 0);
    return 0;
}

static int test_memcpy_single_byte(void)
{
    vd_u8 src = 0x42;
    vd_u8 dst = 0;

    vd_memcpy(&dst, &src, 1);
    ASSERT_EQ(dst, 0x42);
    return 0;
}

static int test_memset_basic(void)
{
    vd_u8 buf[32];
    vd_memset(buf, 0xAB, 32);

    for (int i = 0; i < 32; i++)
        ASSERT_EQ(buf[i], 0xAB);
    return 0;
}

static int test_memset_zero(void)
{
    vd_u8 buf[16];
    memset(buf, 0xFF, 16);

    vd_memset(buf, 0, 16);
    for (int i = 0; i < 16; i++)
        ASSERT_EQ(buf[i], 0);
    return 0;
}

static int test_memset_partial(void)
{
    vd_u8 buf[8] = {0};
    vd_memset(buf + 2, 0xFF, 4);

    ASSERT_EQ(buf[0], 0);
    ASSERT_EQ(buf[1], 0);
    ASSERT_EQ(buf[2], 0xFF);
    ASSERT_EQ(buf[5], 0xFF);
    ASSERT_EQ(buf[6], 0);
    ASSERT_EQ(buf[7], 0);
    return 0;
}

static int test_memcmp_equal(void)
{
    vd_u8 a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    vd_u8 b[8] = {1, 2, 3, 4, 5, 6, 7, 8};

    ASSERT_EQ(vd_memcmp(a, b, 8), 0);
    return 0;
}

static int test_memcmp_less(void)
{
    vd_u8 a[4] = {1, 2, 3, 4};
    vd_u8 b[4] = {1, 2, 4, 4};

    ASSERT_TRUE(vd_memcmp(a, b, 4) < 0);
    return 0;
}

static int test_memcmp_greater(void)
{
    vd_u8 a[4] = {1, 2, 5, 4};
    vd_u8 b[4] = {1, 2, 3, 4};

    ASSERT_TRUE(vd_memcmp(a, b, 4) > 0);
    return 0;
}

static int test_memcmp_zero_length(void)
{
    vd_u8 a[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    vd_u8 b[4] = {0, 0, 0, 0};

    ASSERT_EQ(vd_memcmp(a, b, 0), 0);
    return 0;
}

static int test_memzero(void)
{
    vd_u8 buf[64];
    memset(buf, 0xDE, 64);

    vd_memzero(buf, 64);
    for (int i = 0; i < 64; i++)
        ASSERT_EQ(buf[i], 0);
    return 0;
}

void test_mem_run(void)
{
    TEST_SUITE_BEGIN("Memory Operations");

    RUN_TEST(test_memcpy_basic);
    RUN_TEST(test_memcpy_zero_length);
    RUN_TEST(test_memcpy_single_byte);
    RUN_TEST(test_memset_basic);
    RUN_TEST(test_memset_zero);
    RUN_TEST(test_memset_partial);
    RUN_TEST(test_memcmp_equal);
    RUN_TEST(test_memcmp_less);
    RUN_TEST(test_memcmp_greater);
    RUN_TEST(test_memcmp_zero_length);
    RUN_TEST(test_memzero);

    TEST_SUITE_END();
}
