/*
 * host_types.h - vdboot type definitions for host-side testing
 *
 * Mirrors src/include/vdboot/types.h but uses standard C types
 * instead of EFI types, enabling compilation on a regular Linux host.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _HOST_TYPES_H_
#define _HOST_TYPES_H_

#include <stdint.h>
#include <stddef.h>

typedef uint8_t     vd_u8;
typedef uint16_t    vd_u16;
typedef uint32_t    vd_u32;
typedef uint64_t    vd_u64;
typedef int8_t      vd_i8;
typedef int16_t     vd_i16;
typedef int32_t     vd_i32;
typedef int64_t     vd_i64;
typedef size_t      vd_size;
typedef uint8_t     vd_bool;
typedef uint16_t    vd_wchar;
typedef char        vd_char;

#define VD_TRUE     1
#define VD_FALSE    0
#define VD_NULL     NULL

#define VD_SECTOR_SIZE          512
#define VD_MAX_PATH             260
#define VD_MAX_CHAIN_DEPTH      16
#define VD_ALLOC_POOL_SIZE      (64 * 1024 * 1024)

#define VD_ALIGN_UP(x, align)   (((x) + ((align) - 1)) & ~((align) - 1))
#define VD_ALIGN_DOWN(x, align) ((x) & ~((align) - 1))
#define VD_MIN(a, b)            ((a) < (b) ? (a) : (b))
#define VD_MAX(a, b)            ((a) > (b) ? (a) : (b))

#define VD_ARRAY_SIZE(arr)      (sizeof(arr) / sizeof((arr)[0]))

#define VD_PACKED               __attribute__((packed))
#define VD_UNUSED               __attribute__((unused))

/* Error codes (mirrors error.h) */
typedef enum {
    VD_SUCCESS = 0,
    VD_ERR_INVALID_PARAM,
    VD_ERR_OUT_OF_MEMORY,
    VD_ERR_NOT_FOUND,
    VD_ERR_UNSUPPORTED,
    VD_ERR_IO,
    VD_ERR_CORRUPT,
    VD_ERR_FORMAT,
    VD_ERR_CHAIN_TOO_DEEP,
    VD_ERR_COMPRESSED,
    VD_ERR_WRITE_PROTECTED,
    VD_ERR_PROTOCOL,
    VD_ERR_LOAD_FAILED,
    VD_ERR_CONFIG,
    VD_ERR_TIMEOUT,
    VD_ERR_ABORTED,
    VD_ERR_UNKNOWN,
    VD_ERR_MAX
} VD_STATUS;

#define VD_IS_ERROR(status) ((status) != VD_SUCCESS)

/* Config types (mirrors config.h) */
#define VD_CONFIG_MAX_ENTRIES    32
#define VD_CONFIG_MAX_KEY_LEN   64
#define VD_CONFIG_MAX_VAL_LEN   256

typedef enum {
    VD_BOOT_TYPE_LINUX = 0,
    VD_BOOT_TYPE_WINDOWS,
    VD_BOOT_TYPE_FREEBSD,
    VD_BOOT_TYPE_UNKNOWN
} VDBootType;

typedef struct {
    vd_wchar    name[VD_CONFIG_MAX_KEY_LEN];
    VDBootType  type;
    vd_wchar    disk_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    kernel_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    initrd_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    cmdline[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    loader_path[VD_CONFIG_MAX_VAL_LEN];
} VDBootEntry;

typedef struct {
    vd_u32      timeout;
    vd_wchar    default_entry[VD_CONFIG_MAX_KEY_LEN];
    vd_u32      entry_count;
    VDBootEntry entries[VD_CONFIG_MAX_ENTRIES];
} VDConfig;

#endif /* _HOST_TYPES_H_ */
