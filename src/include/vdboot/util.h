/*
 * util.h - Utility functions
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_UTIL_H_
#define _VDBOOT_UTIL_H_

#include "types.h"

/* Memory management wrappers */
void *vd_alloc(vd_size size);
void *vd_alloc_zero(vd_size size);
void *vd_realloc(void *ptr, vd_size old_size, vd_size new_size);
void  vd_free(void *ptr);

/* Memory operations */
void  vd_memcpy(void *dst, const void *src, vd_size n);
void  vd_memset(void *dst, vd_u8 val, vd_size n);
int   vd_memcmp(const void *a, const void *b, vd_size n);
void  vd_memzero(void *dst, vd_size n);

/* String operations (wide) */
vd_size vd_wstrlen(const vd_wchar *s);
int     vd_wstrcmp(const vd_wchar *a, const vd_wchar *b);
int     vd_wstrncmp(const vd_wchar *a, const vd_wchar *b, vd_size n);
vd_wchar *vd_wstrcpy(vd_wchar *dst, const vd_wchar *src);
vd_wchar *vd_wstrncpy(vd_wchar *dst, const vd_wchar *src, vd_size n);

/* String operations (ASCII) */
vd_size vd_strlen(const vd_char *s);
int     vd_strcmp(const vd_char *a, const vd_char *b);
int     vd_strncmp(const vd_char *a, const vd_char *b, vd_size n);
vd_char *vd_strcpy(vd_char *dst, const vd_char *src);

/* Conversion */
vd_u64  vd_atou64(const vd_char *s);
void    vd_ascii_to_wide(vd_wchar *dst, const vd_char *src, vd_size max_len);
void    vd_wide_to_ascii(vd_char *dst, const vd_wchar *src, vd_size max_len);

/* Byte order helpers (virtual disk headers are often little/big endian) */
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

/* File I/O helpers */
VD_STATUS vd_file_read_at(EFI_FILE_PROTOCOL *file, vd_u64 offset,
                          void *buffer, vd_size size);
VD_STATUS vd_file_write_at(EFI_FILE_PROTOCOL *file, vd_u64 offset,
                           const void *buffer, vd_size size);
VD_STATUS vd_file_get_size(EFI_FILE_PROTOCOL *file, vd_u64 *size);

#endif /* _VDBOOT_UTIL_H_ */
