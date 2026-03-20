/*
 * mem.c - Memory management wrappers for UEFI Boot Services
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

void *vd_alloc(vd_size size)
{
    EFI_STATUS status;
    void *ptr = VD_NULL;

    status = uefi_call_wrapper(gBS->AllocatePool, 3,
                               EfiBootServicesData, size, &ptr);
    if (EFI_ERROR(status))
        return VD_NULL;

    return ptr;
}

void *vd_alloc_zero(vd_size size)
{
    void *ptr = vd_alloc(size);
    if (ptr)
        vd_memzero(ptr, size);
    return ptr;
}

void *vd_realloc(void *ptr, vd_size old_size, vd_size new_size)
{
    void *new_ptr;

    if (!ptr)
        return vd_alloc(new_size);

    new_ptr = vd_alloc(new_size);
    if (!new_ptr)
        return VD_NULL;

    vd_memcpy(new_ptr, ptr, VD_MIN(old_size, new_size));
    vd_free(ptr);

    return new_ptr;
}

void vd_free(void *ptr)
{
    if (ptr)
        uefi_call_wrapper(gBS->FreePool, 1, ptr);
}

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
