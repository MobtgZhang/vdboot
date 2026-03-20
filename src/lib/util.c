/*
 * util.c - File I/O helpers and error code strings
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

static const vd_wchar *status_strings[] = {
    [VD_SUCCESS]            = L"Success",
    [VD_ERR_INVALID_PARAM]  = L"Invalid parameter",
    [VD_ERR_OUT_OF_MEMORY]  = L"Out of memory",
    [VD_ERR_NOT_FOUND]      = L"Not found",
    [VD_ERR_UNSUPPORTED]    = L"Unsupported",
    [VD_ERR_IO]             = L"I/O error",
    [VD_ERR_CORRUPT]        = L"Data corrupt",
    [VD_ERR_FORMAT]         = L"Invalid format",
    [VD_ERR_CHAIN_TOO_DEEP] = L"Chain too deep",
    [VD_ERR_COMPRESSED]     = L"Compressed data",
    [VD_ERR_WRITE_PROTECTED]= L"Write protected",
    [VD_ERR_PROTOCOL]       = L"Protocol error",
    [VD_ERR_LOAD_FAILED]    = L"Load failed",
    [VD_ERR_CONFIG]         = L"Configuration error",
    [VD_ERR_TIMEOUT]        = L"Timeout",
    [VD_ERR_ABORTED]        = L"Aborted",
    [VD_ERR_UNKNOWN]        = L"Unknown error",
};

const vd_wchar *vd_status_string(VD_STATUS status)
{
    if (status < VD_ERR_MAX)
        return status_strings[status];
    return L"Unknown error";
}

VD_STATUS vd_file_read_at(EFI_FILE_PROTOCOL *file, vd_u64 offset,
                          void *buffer, vd_size size)
{
    EFI_STATUS efi_status;
    UINTN read_size = size;

    efi_status = uefi_call_wrapper(file->SetPosition, 2, file, offset);
    if (EFI_ERROR(efi_status))
        return VD_ERR_IO;

    efi_status = uefi_call_wrapper(file->Read, 3, file, &read_size, buffer);
    if (EFI_ERROR(efi_status))
        return VD_ERR_IO;

    if (read_size != size)
        return VD_ERR_IO;

    return VD_SUCCESS;
}

VD_STATUS vd_file_write_at(EFI_FILE_PROTOCOL *file, vd_u64 offset,
                           const void *buffer, vd_size size)
{
    EFI_STATUS efi_status;
    UINTN write_size = size;

    efi_status = uefi_call_wrapper(file->SetPosition, 2, file, offset);
    if (EFI_ERROR(efi_status))
        return VD_ERR_IO;

    efi_status = uefi_call_wrapper(file->Write, 3, file,
                                   &write_size, (void *)buffer);
    if (EFI_ERROR(efi_status))
        return VD_ERR_IO;

    return VD_SUCCESS;
}

VD_STATUS vd_file_get_size(EFI_FILE_PROTOCOL *file, vd_u64 *size)
{
    EFI_STATUS  efi_status;
    EFI_GUID    fi_guid = EFI_FILE_INFO_ID;
    UINTN       info_size = 0;
    EFI_FILE_INFO *info;

    /* First call to get required buffer size */
    efi_status = uefi_call_wrapper(file->GetInfo, 4, file,
                                   &fi_guid, &info_size, VD_NULL);
    if (efi_status != EFI_BUFFER_TOO_SMALL)
        return VD_ERR_IO;

    info = vd_alloc(info_size);
    if (!info)
        return VD_ERR_OUT_OF_MEMORY;

    efi_status = uefi_call_wrapper(file->GetInfo, 4, file,
                                   &fi_guid, &info_size, info);
    if (EFI_ERROR(efi_status)) {
        vd_free(info);
        return VD_ERR_IO;
    }

    *size = info->FileSize;
    vd_free(info);

    return VD_SUCCESS;
}
