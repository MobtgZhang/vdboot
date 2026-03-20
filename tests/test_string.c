/*
 * test_string.c - Unit tests for string operations
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "test_framework.h"
#include "host_types.h"

/* Forward declarations of functions under test */
void vd_memcpy(void *dst, const void *src, vd_size n);
void vd_memzero(void *dst, vd_size n);

/* Wide string functions (reproduced from string.c) */
static vd_size vd_wstrlen(const vd_wchar *s)
{
    vd_size len = 0;
    while (*s++)
        len++;
    return len;
}

static int vd_wstrcmp(const vd_wchar *a, const vd_wchar *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a - *b;
}

static int vd_wstrncmp(const vd_wchar *a, const vd_wchar *b, vd_size n)
{
    while (n && *a && *a == *b) { a++; b++; n--; }
    if (n == 0) return 0;
    return *a - *b;
}

static vd_wchar *vd_wstrcpy(vd_wchar *dst, const vd_wchar *src)
{
    vd_wchar *ret = dst;
    while ((*dst++ = *src++))
        ;
    return ret;
}

static vd_wchar *vd_wstrncpy(vd_wchar *dst, const vd_wchar *src, vd_size n)
{
    vd_wchar *ret = dst;
    while (n && (*dst++ = *src++))
        n--;
    while (n--)
        *dst++ = 0;
    return ret;
}

/* ASCII string functions */
static vd_size vd_strlen(const vd_char *s)
{
    vd_size len = 0;
    while (*s++) len++;
    return len;
}

static int vd_strcmp(const vd_char *a, const vd_char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (vd_u8)*a - (vd_u8)*b;
}

static int vd_strncmp(const vd_char *a, const vd_char *b, vd_size n)
{
    while (n && *a && *a == *b) { a++; b++; n--; }
    if (n == 0) return 0;
    return (vd_u8)*a - (vd_u8)*b;
}

static vd_char *vd_strcpy(vd_char *dst, const vd_char *src)
{
    vd_char *ret = dst;
    while ((*dst++ = *src++))
        ;
    return ret;
}

/* Conversion functions */
static vd_u64 vd_atou64(const vd_char *s)
{
    vd_u64 result = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        while (*s) {
            vd_u8 digit;
            if (*s >= '0' && *s <= '9')       digit = *s - '0';
            else if (*s >= 'a' && *s <= 'f')  digit = *s - 'a' + 10;
            else if (*s >= 'A' && *s <= 'F')  digit = *s - 'A' + 10;
            else break;
            result = result * 16 + digit;
            s++;
        }
    } else {
        while (*s >= '0' && *s <= '9') {
            result = result * 10 + (*s - '0');
            s++;
        }
    }
    return result;
}

static void vd_ascii_to_wide(vd_wchar *dst, const vd_char *src, vd_size max_len)
{
    vd_size i;
    for (i = 0; i < max_len - 1 && src[i]; i++)
        dst[i] = (vd_wchar)src[i];
    dst[i] = 0;
}

static void vd_wide_to_ascii(vd_char *dst, const vd_wchar *src, vd_size max_len)
{
    vd_size i;
    for (i = 0; i < max_len - 1 && src[i]; i++)
        dst[i] = (vd_char)(src[i] & 0x7F);
    dst[i] = '\0';
}

/* --- Wide String Tests --- */

static int test_wstrlen_empty(void)
{
    vd_wchar s[] = {0};
    ASSERT_EQ(vd_wstrlen(s), 0);
    return 0;
}

static int test_wstrlen_basic(void)
{
    vd_wchar s[] = {'H', 'e', 'l', 'l', 'o', 0};
    ASSERT_EQ(vd_wstrlen(s), 5);
    return 0;
}

static int test_wstrcmp_equal(void)
{
    vd_wchar a[] = {'a', 'b', 'c', 0};
    vd_wchar b[] = {'a', 'b', 'c', 0};
    ASSERT_EQ(vd_wstrcmp(a, b), 0);
    return 0;
}

static int test_wstrcmp_less(void)
{
    vd_wchar a[] = {'a', 'b', 'c', 0};
    vd_wchar b[] = {'a', 'b', 'd', 0};
    ASSERT_TRUE(vd_wstrcmp(a, b) < 0);
    return 0;
}

static int test_wstrcmp_greater(void)
{
    vd_wchar a[] = {'x', 'y', 'z', 0};
    vd_wchar b[] = {'x', 'y', 'a', 0};
    ASSERT_TRUE(vd_wstrcmp(a, b) > 0);
    return 0;
}

static int test_wstrcmp_different_length(void)
{
    vd_wchar a[] = {'a', 'b', 0};
    vd_wchar b[] = {'a', 'b', 'c', 0};
    ASSERT_TRUE(vd_wstrcmp(a, b) < 0);
    return 0;
}

static int test_wstrncmp_equal(void)
{
    vd_wchar a[] = {'a', 'b', 'c', 'd', 0};
    vd_wchar b[] = {'a', 'b', 'c', 'x', 0};
    ASSERT_EQ(vd_wstrncmp(a, b, 3), 0);
    return 0;
}

static int test_wstrcpy_basic(void)
{
    vd_wchar src[] = {'t', 'e', 's', 't', 0};
    vd_wchar dst[8] = {0};
    vd_wstrcpy(dst, src);
    ASSERT_EQ(vd_wstrcmp(dst, src), 0);
    return 0;
}

static int test_wstrncpy_truncate(void)
{
    vd_wchar src[] = {'H', 'e', 'l', 'l', 'o', 'W', 'o', 'r', 'l', 'd', 0};
    vd_wchar dst[6] = {0};
    vd_wstrncpy(dst, src, 5);
    ASSERT_EQ(vd_wstrlen(dst), 5);
    vd_wchar expected[] = {'H', 'e', 'l', 'l', 'o', 0};
    ASSERT_EQ(vd_wstrcmp(dst, expected), 0);
    return 0;
}

/* --- ASCII String Tests --- */

static int test_strlen_empty(void)
{
    ASSERT_EQ(vd_strlen(""), 0);
    return 0;
}

static int test_strlen_basic(void)
{
    ASSERT_EQ(vd_strlen("Hello"), 5);
    return 0;
}

static int test_strcmp_equal(void)
{
    ASSERT_EQ(vd_strcmp("hello", "hello"), 0);
    return 0;
}

static int test_strcmp_less(void)
{
    ASSERT_TRUE(vd_strcmp("abc", "abd") < 0);
    return 0;
}

static int test_strcmp_greater(void)
{
    ASSERT_TRUE(vd_strcmp("xyz", "xya") > 0);
    return 0;
}

static int test_strncmp_equal(void)
{
    ASSERT_EQ(vd_strncmp("abcdef", "abcxyz", 3), 0);
    return 0;
}

static int test_strncmp_different(void)
{
    ASSERT_TRUE(vd_strncmp("abcdef", "abcxyz", 4) != 0);
    return 0;
}

static int test_strcpy_basic(void)
{
    char dst[32] = {0};
    vd_strcpy(dst, "test string");
    ASSERT_STR_EQ(dst, "test string");
    return 0;
}

/* --- Conversion Tests --- */

static int test_atou64_decimal(void)
{
    ASSERT_EQ(vd_atou64("12345"), 12345ULL);
    return 0;
}

static int test_atou64_zero(void)
{
    ASSERT_EQ(vd_atou64("0"), 0ULL);
    return 0;
}

static int test_atou64_hex_lower(void)
{
    ASSERT_EQ(vd_atou64("0xff"), 255ULL);
    return 0;
}

static int test_atou64_hex_upper(void)
{
    ASSERT_EQ(vd_atou64("0xFF"), 255ULL);
    return 0;
}

static int test_atou64_hex_large(void)
{
    ASSERT_EQ(vd_atou64("0x100000000"), 0x100000000ULL);
    return 0;
}

static int test_atou64_leading_whitespace(void)
{
    ASSERT_EQ(vd_atou64("  \t42"), 42ULL);
    return 0;
}

static int test_ascii_to_wide(void)
{
    vd_wchar wide[16] = {0};
    vd_ascii_to_wide(wide, "Hi", 16);
    ASSERT_EQ(wide[0], 'H');
    ASSERT_EQ(wide[1], 'i');
    ASSERT_EQ(wide[2], 0);
    return 0;
}

static int test_wide_to_ascii(void)
{
    vd_wchar wide[] = {'H', 'i', 0};
    char ascii[16] = {0};
    vd_wide_to_ascii(ascii, wide, 16);
    ASSERT_STR_EQ(ascii, "Hi");
    return 0;
}

static int test_ascii_wide_roundtrip(void)
{
    const char *orig = "vdboot";
    vd_wchar wide[32] = {0};
    char back[32] = {0};

    vd_ascii_to_wide(wide, orig, 32);
    vd_wide_to_ascii(back, wide, 32);
    ASSERT_STR_EQ(back, orig);
    return 0;
}

void test_string_run(void)
{
    TEST_SUITE_BEGIN("String Operations");

    RUN_TEST(test_wstrlen_empty);
    RUN_TEST(test_wstrlen_basic);
    RUN_TEST(test_wstrcmp_equal);
    RUN_TEST(test_wstrcmp_less);
    RUN_TEST(test_wstrcmp_greater);
    RUN_TEST(test_wstrcmp_different_length);
    RUN_TEST(test_wstrncmp_equal);
    RUN_TEST(test_wstrcpy_basic);
    RUN_TEST(test_wstrncpy_truncate);

    RUN_TEST(test_strlen_empty);
    RUN_TEST(test_strlen_basic);
    RUN_TEST(test_strcmp_equal);
    RUN_TEST(test_strcmp_less);
    RUN_TEST(test_strcmp_greater);
    RUN_TEST(test_strncmp_equal);
    RUN_TEST(test_strncmp_different);
    RUN_TEST(test_strcpy_basic);

    RUN_TEST(test_atou64_decimal);
    RUN_TEST(test_atou64_zero);
    RUN_TEST(test_atou64_hex_lower);
    RUN_TEST(test_atou64_hex_upper);
    RUN_TEST(test_atou64_hex_large);
    RUN_TEST(test_atou64_leading_whitespace);
    RUN_TEST(test_ascii_to_wide);
    RUN_TEST(test_wide_to_ascii);
    RUN_TEST(test_ascii_wide_roundtrip);

    TEST_SUITE_END();
}
