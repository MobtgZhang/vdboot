/*
 * test_byteorder.c - Unit tests for byte-order conversion helpers
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "test_framework.h"
#include "host_types.h"

/* Byte-order helpers (reproduced from util.h) */
static inline vd_u16 vd_be16(vd_u16 v) {
    return (v >> 8) | (v << 8);
}

static inline vd_u32 vd_be32(vd_u32 v) {
    return ((v >> 24) & 0xFF) | ((v >> 8) & 0xFF00) |
           ((v << 8) & 0xFF0000) | ((v << 24) & 0xFF000000);
}

static inline vd_u64 vd_be64(vd_u64 v) {
    return ((vd_u64)vd_be32((vd_u32)v) << 32) | vd_be32((vd_u32)(v >> 32));
}

static inline vd_u16 vd_le16(vd_u16 v) { return v; }
static inline vd_u32 vd_le32(vd_u32 v) { return v; }
static inline vd_u64 vd_le64(vd_u64 v) { return v; }

/* --- Tests --- */

static int test_be16_swap(void)
{
    ASSERT_EQ(vd_be16(0x0102), 0x0201);
    return 0;
}

static int test_be16_zero(void)
{
    ASSERT_EQ(vd_be16(0x0000), 0x0000);
    return 0;
}

static int test_be16_ff(void)
{
    ASSERT_EQ(vd_be16(0xFFFF), 0xFFFF);
    return 0;
}

static int test_be16_double_swap(void)
{
    vd_u16 orig = 0xDEAD;
    ASSERT_EQ(vd_be16(vd_be16(orig)), orig);
    return 0;
}

static int test_be32_swap(void)
{
    ASSERT_EQ(vd_be32(0x01020304), 0x04030201U);
    return 0;
}

static int test_be32_zero(void)
{
    ASSERT_EQ(vd_be32(0), 0U);
    return 0;
}

static int test_be32_double_swap(void)
{
    vd_u32 orig = 0xDEADBEEF;
    ASSERT_EQ(vd_be32(vd_be32(orig)), orig);
    return 0;
}

static int test_be32_known_magic(void)
{
    /* QCOW2 magic: big-endian 0x514649FB -> LE bytes FB 49 46 51 */
    vd_u32 be_magic = 0x514649FB;
    vd_u32 swapped = vd_be32(be_magic);
    ASSERT_EQ(swapped, 0xFB494651U);
    return 0;
}

static int test_be64_swap(void)
{
    vd_u64 v = 0x0102030405060708ULL;
    ASSERT_EQ(vd_be64(v), 0x0807060504030201ULL);
    return 0;
}

static int test_be64_double_swap(void)
{
    vd_u64 orig = 0xDEADBEEFCAFEBABEULL;
    ASSERT_EQ(vd_be64(vd_be64(orig)), orig);
    return 0;
}

static int test_be64_vhd_magic(void)
{
    /*
     * VHD footer "conectix" = 0x636F6E6563746978 in big-endian.
     * On LE host: stored bytes are 78 69 74 63 65 6E 6F 63
     */
    vd_u64 stored_le = 0x78697463656E6F63ULL;
    ASSERT_EQ(vd_be64(stored_le), 0x636F6E6563746978ULL);
    return 0;
}

static int test_le16_identity(void)
{
    ASSERT_EQ(vd_le16(0x1234), 0x1234);
    return 0;
}

static int test_le32_identity(void)
{
    ASSERT_EQ(vd_le32(0x12345678), 0x12345678U);
    return 0;
}

static int test_le64_identity(void)
{
    ASSERT_EQ(vd_le64(0x123456789ABCDEF0ULL), 0x123456789ABCDEF0ULL);
    return 0;
}

/* Macro tests */

static int test_align_up(void)
{
    ASSERT_EQ(VD_ALIGN_UP(0, 512), 0);
    ASSERT_EQ(VD_ALIGN_UP(1, 512), 512);
    ASSERT_EQ(VD_ALIGN_UP(511, 512), 512);
    ASSERT_EQ(VD_ALIGN_UP(512, 512), 512);
    ASSERT_EQ(VD_ALIGN_UP(513, 512), 1024);
    return 0;
}

static int test_align_down(void)
{
    ASSERT_EQ(VD_ALIGN_DOWN(0, 512), 0);
    ASSERT_EQ(VD_ALIGN_DOWN(1, 512), 0);
    ASSERT_EQ(VD_ALIGN_DOWN(511, 512), 0);
    ASSERT_EQ(VD_ALIGN_DOWN(512, 512), 512);
    ASSERT_EQ(VD_ALIGN_DOWN(1023, 512), 512);
    return 0;
}

static int test_min_max(void)
{
    ASSERT_EQ(VD_MIN(3, 5), 3);
    ASSERT_EQ(VD_MIN(5, 3), 3);
    ASSERT_EQ(VD_MAX(3, 5), 5);
    ASSERT_EQ(VD_MAX(5, 3), 5);
    ASSERT_EQ(VD_MIN(0, 0), 0);
    ASSERT_EQ(VD_MAX(0, 0), 0);
    return 0;
}

void test_byteorder_run(void)
{
    TEST_SUITE_BEGIN("Byte Order & Macros");

    RUN_TEST(test_be16_swap);
    RUN_TEST(test_be16_zero);
    RUN_TEST(test_be16_ff);
    RUN_TEST(test_be16_double_swap);
    RUN_TEST(test_be32_swap);
    RUN_TEST(test_be32_zero);
    RUN_TEST(test_be32_double_swap);
    RUN_TEST(test_be32_known_magic);
    RUN_TEST(test_be64_swap);
    RUN_TEST(test_be64_double_swap);
    RUN_TEST(test_be64_vhd_magic);
    RUN_TEST(test_le16_identity);
    RUN_TEST(test_le32_identity);
    RUN_TEST(test_le64_identity);
    RUN_TEST(test_align_up);
    RUN_TEST(test_align_down);
    RUN_TEST(test_min_max);

    TEST_SUITE_END();
}
