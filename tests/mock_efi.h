/*
 * mock_efi.h - Mock EFI types and functions for host-side unit testing
 *
 * Provides minimal type definitions and stubs so that vdboot's pure-logic
 * functions (string ops, memory ops, config parser, byte-order helpers)
 * can be compiled and tested on a regular Linux host without gnu-efi.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _MOCK_EFI_H_
#define _MOCK_EFI_H_

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* EFI base types */
typedef uint8_t     UINT8;
typedef uint16_t    UINT16;
typedef uint32_t    UINT32;
typedef uint64_t    UINT64;
typedef int8_t      INT8;
typedef int16_t     INT16;
typedef int32_t     INT32;
typedef int64_t     INT64;
typedef size_t      UINTN;
typedef uint8_t     BOOLEAN;
typedef uint16_t    CHAR16;
typedef char        CHAR8;

#define TRUE  1
#define FALSE 0
#ifndef NULL
#define NULL  ((void *)0)
#endif

typedef UINTN       EFI_STATUS;
typedef void*       EFI_HANDLE;

#define EFI_SUCCESS             0
#define EFI_BUFFER_TOO_SMALL    5
#define EFI_ERROR(s)            ((s) != EFI_SUCCESS)

/* Stub protocol structures */
typedef struct _EFI_FILE_PROTOCOL {
    void *dummy;
} EFI_FILE_PROTOCOL;

typedef struct {
    void *dummy;
} EFI_SYSTEM_TABLE;

typedef struct {
    EFI_STATUS (*AllocatePool)(int, UINTN, void **);
    EFI_STATUS (*FreePool)(void *);
    void *dummy[32];
} EFI_BOOT_SERVICES;

typedef struct {
    void *dummy;
} EFI_RUNTIME_SERVICES;

typedef struct {
    void *dummy;
} EFI_LOADED_IMAGE;

typedef struct {
    void *dummy;
} EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;

typedef struct {
    UINT16 ScanCode;
    CHAR16 UnicodeChar;
} EFI_INPUT_KEY;

typedef struct {
    UINT32 MediaId;
    BOOLEAN RemovableMedia;
    BOOLEAN MediaPresent;
    BOOLEAN LogicalPartition;
    BOOLEAN ReadOnly;
    BOOLEAN WriteCaching;
    UINT32 BlockSize;
    UINT32 IoAlign;
    UINT64 LastBlock;
} EFI_BLOCK_IO_MEDIA;

typedef struct _EFI_BLOCK_IO {
    UINT64 Revision;
    EFI_BLOCK_IO_MEDIA *Media;
    void *Reset;
    void *ReadBlocks;
    void *WriteBlocks;
    void *FlushBlocks;
} EFI_BLOCK_IO;

typedef struct {
    UINT64 Size;
    UINT64 FileSize;
    UINT64 PhysicalSize;
} EFI_FILE_INFO;

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

#define EFI_FILE_INFO_ID            {0,0,0,{0}}
#define LOADED_IMAGE_PROTOCOL       {0,0,0,{0}}
#define SIMPLE_FILE_SYSTEM_PROTOCOL {0,0,0,{0}}
#define EFI_FILE_MODE_READ          0x0000000000000001ULL

#define EFIAPI

/* uefi_call_wrapper is a no-op in mock mode (won't actually be called) */
#define uefi_call_wrapper(func, nargs, ...) (0)
#define InitializeLib(a, b) ((void)0)
#define SPrint(buf, size, fmt, ...) ((void)0)

/* Mock global UEFI handles */
static EFI_HANDLE mock_image_handle;
static EFI_BOOT_SERVICES mock_bs;
static EFI_SYSTEM_TABLE mock_st;
static EFI_RUNTIME_SERVICES mock_rt;

/* Replacement memory allocator using host malloc/free */
static inline EFI_STATUS mock_alloc_pool(int type, UINTN size, void **ptr)
{
    (void)type;
    *ptr = malloc(size);
    return *ptr ? EFI_SUCCESS : 1;
}

static inline EFI_STATUS mock_free_pool(void *ptr)
{
    free(ptr);
    return EFI_SUCCESS;
}

static inline void mock_efi_init(void)
{
    mock_bs.AllocatePool = mock_alloc_pool;
    mock_bs.FreePool = mock_free_pool;
}

#endif /* _MOCK_EFI_H_ */
