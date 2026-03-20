/*
 * types.h - Fundamental type definitions for vdboot
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_TYPES_H_
#define _VDBOOT_TYPES_H_

#include <efi.h>

typedef UINT8       vd_u8;
typedef UINT16      vd_u16;
typedef UINT32      vd_u32;
typedef UINT64      vd_u64;
typedef INT8        vd_i8;
typedef INT16       vd_i16;
typedef INT32       vd_i32;
typedef INT64       vd_i64;
typedef UINTN       vd_size;
typedef BOOLEAN     vd_bool;
typedef CHAR16      vd_wchar;
typedef CHAR8       vd_char;

#define VD_TRUE     TRUE
#define VD_FALSE    FALSE
#define VD_NULL     NULL

#define VD_SECTOR_SIZE          512
#define VD_MAX_PATH             260
#define VD_MAX_CHAIN_DEPTH      16
#define VD_ALLOC_POOL_SIZE      (64 * 1024 * 1024) /* 64 MiB buffer pool */

#define VD_ALIGN_UP(x, align)   (((x) + ((align) - 1)) & ~((align) - 1))
#define VD_ALIGN_DOWN(x, align) ((x) & ~((align) - 1))
#define VD_MIN(a, b)            ((a) < (b) ? (a) : (b))
#define VD_MAX(a, b)            ((a) > (b) ? (a) : (b))

#define VD_ARRAY_SIZE(arr)      (sizeof(arr) / sizeof((arr)[0]))

#define VD_PACKED               __attribute__((packed))
#define VD_UNUSED               __attribute__((unused))

/* Cast a string literal to vd_char* (CHAR8 is unsigned char) */
#define VD_S(s)                 ((const vd_char *)(s))

#endif /* _VDBOOT_TYPES_H_ */
