/*
 * test_error.c - Unit tests for error codes and status handling
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "test_framework.h"
#include "host_types.h"

/* --- Tests --- */

static int test_success_is_not_error(void)
{
    ASSERT_FALSE(VD_IS_ERROR(VD_SUCCESS));
    return 0;
}

static int test_errors_are_errors(void)
{
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_INVALID_PARAM));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_OUT_OF_MEMORY));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_NOT_FOUND));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_UNSUPPORTED));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_IO));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_CORRUPT));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_FORMAT));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_CHAIN_TOO_DEEP));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_COMPRESSED));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_WRITE_PROTECTED));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_PROTOCOL));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_LOAD_FAILED));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_CONFIG));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_TIMEOUT));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_ABORTED));
    ASSERT_TRUE(VD_IS_ERROR(VD_ERR_UNKNOWN));
    return 0;
}

static int test_error_enum_values(void)
{
    ASSERT_EQ(VD_SUCCESS, 0);
    ASSERT_TRUE(VD_ERR_MAX > VD_ERR_UNKNOWN);
    ASSERT_TRUE(VD_ERR_INVALID_PARAM > VD_SUCCESS);
    return 0;
}

static int test_error_code_ordering(void)
{
    VD_STATUS prev = VD_SUCCESS;
    VD_STATUS codes[] = {
        VD_ERR_INVALID_PARAM, VD_ERR_OUT_OF_MEMORY, VD_ERR_NOT_FOUND,
        VD_ERR_UNSUPPORTED, VD_ERR_IO, VD_ERR_CORRUPT, VD_ERR_FORMAT,
        VD_ERR_CHAIN_TOO_DEEP, VD_ERR_COMPRESSED, VD_ERR_WRITE_PROTECTED,
        VD_ERR_PROTOCOL, VD_ERR_LOAD_FAILED, VD_ERR_CONFIG, VD_ERR_TIMEOUT,
        VD_ERR_ABORTED, VD_ERR_UNKNOWN
    };

    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        ASSERT_TRUE(codes[i] > prev);
        prev = codes[i];
    }
    return 0;
}

static int test_vdisk_type_enums(void)
{
    ASSERT_EQ(VD_BOOT_TYPE_LINUX, 0);
    ASSERT_EQ(VD_BOOT_TYPE_WINDOWS, 1);
    ASSERT_EQ(VD_BOOT_TYPE_FREEBSD, 2);
    ASSERT_EQ(VD_BOOT_TYPE_UNKNOWN, 3);
    return 0;
}

void test_error_run(void)
{
    TEST_SUITE_BEGIN("Error Codes");

    RUN_TEST(test_success_is_not_error);
    RUN_TEST(test_errors_are_errors);
    RUN_TEST(test_error_enum_values);
    RUN_TEST(test_error_code_ordering);
    RUN_TEST(test_vdisk_type_enums);

    TEST_SUITE_END();
}
