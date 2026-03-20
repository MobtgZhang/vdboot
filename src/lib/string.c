/*
 * string.c - String operations for both wide (UCS-2) and ASCII strings
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

/* Wide string operations */

vd_size vd_wstrlen(const vd_wchar *s)
{
    vd_size len = 0;
    while (*s++)
        len++;
    return len;
}

int vd_wstrcmp(const vd_wchar *a, const vd_wchar *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a - *b;
}

int vd_wstrncmp(const vd_wchar *a, const vd_wchar *b, vd_size n)
{
    while (n && *a && *a == *b) {
        a++;
        b++;
        n--;
    }
    if (n == 0)
        return 0;
    return *a - *b;
}

vd_wchar *vd_wstrcpy(vd_wchar *dst, const vd_wchar *src)
{
    vd_wchar *ret = dst;
    while ((*dst++ = *src++))
        ;
    return ret;
}

vd_wchar *vd_wstrncpy(vd_wchar *dst, const vd_wchar *src, vd_size n)
{
    vd_wchar *ret = dst;
    while (n && (*dst++ = *src++))
        n--;
    while (n--)
        *dst++ = L'\0';
    return ret;
}

/* ASCII string operations */

vd_size vd_strlen(const vd_char *s)
{
    vd_size len = 0;
    while (*s++)
        len++;
    return len;
}

int vd_strcmp(const vd_char *a, const vd_char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (vd_u8)*a - (vd_u8)*b;
}

int vd_strncmp(const vd_char *a, const vd_char *b, vd_size n)
{
    while (n && *a && *a == *b) {
        a++;
        b++;
        n--;
    }
    if (n == 0)
        return 0;
    return (vd_u8)*a - (vd_u8)*b;
}

vd_char *vd_strcpy(vd_char *dst, const vd_char *src)
{
    vd_char *ret = dst;
    while ((*dst++ = *src++))
        ;
    return ret;
}

/* Conversion functions */

vd_u64 vd_atou64(const vd_char *s)
{
    vd_u64 result = 0;

    while (*s == ' ' || *s == '\t')
        s++;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        while (*s) {
            vd_u8 digit;
            if (*s >= '0' && *s <= '9')
                digit = *s - '0';
            else if (*s >= 'a' && *s <= 'f')
                digit = *s - 'a' + 10;
            else if (*s >= 'A' && *s <= 'F')
                digit = *s - 'A' + 10;
            else
                break;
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

void vd_ascii_to_wide(vd_wchar *dst, const vd_char *src, vd_size max_len)
{
    vd_size i;
    for (i = 0; i < max_len - 1 && src[i]; i++)
        dst[i] = (vd_wchar)src[i];
    dst[i] = L'\0';
}

void vd_wide_to_ascii(vd_char *dst, const vd_wchar *src, vd_size max_len)
{
    vd_size i;
    for (i = 0; i < max_len - 1 && src[i]; i++)
        dst[i] = (vd_char)(src[i] & 0x7F);
    dst[i] = '\0';
}
