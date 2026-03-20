/*
 * windows.c - Windows boot loader
 *
 * Boots Windows by chaining to bootmgfw.efi found on the virtual disk's
 * EFI System Partition. For Vista SP1+, the Windows Boot Manager natively
 * supports VHD boot once the Block I/O protocol is properly installed.
 *
 * For Windows XP/Vista (non-UEFI), a DUET/CSM compatibility layer
 * would be needed (not implemented in this version).
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

static const vd_wchar *win_loader_paths[] = {
    L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi",
    L"\\EFI\\Boot\\bootx64.efi",
    L"\\bootmgr.efi",
    VD_NULL
};

static VD_STATUS find_and_load_efi(EFI_FILE_PROTOCOL *root,
                                   const vd_wchar *path,
                                   EFI_HANDLE *out_handle)
{
    EFI_STATUS          efi_status;
    EFI_FILE_PROTOCOL   *file;
    vd_u64              file_size;
    void                *buffer;
    VD_STATUS           status;

    efi_status = uefi_call_wrapper(root->Open, 5, root, &file,
                                   (CHAR16 *)path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(efi_status))
        return VD_ERR_NOT_FOUND;

    status = vd_file_get_size(file, &file_size);
    if (VD_IS_ERROR(status)) {
        uefi_call_wrapper(file->Close, 1, file);
        return status;
    }

    buffer = vd_alloc(file_size);
    if (!buffer) {
        uefi_call_wrapper(file->Close, 1, file);
        return VD_ERR_OUT_OF_MEMORY;
    }

    status = vd_file_read_at(file, 0, buffer, file_size);
    uefi_call_wrapper(file->Close, 1, file);

    if (VD_IS_ERROR(status)) {
        vd_free(buffer);
        return status;
    }

    efi_status = uefi_call_wrapper(gBS->LoadImage, 6,
                                   FALSE, gImageHandle, VD_NULL,
                                   buffer, file_size, out_handle);
    vd_free(buffer);

    if (EFI_ERROR(efi_status))
        return VD_ERR_LOAD_FAILED;

    return VD_SUCCESS;
}

VD_STATUS vd_loader_windows_boot(VDBlockDevice *dev, VDBootEntry *entry)
{
    EFI_STATUS  efi_status;
    EFI_HANDLE  loader_handle = VD_NULL;
    VD_STATUS   status;
    vd_u32      i;
    EFI_FILE_PROTOCOL *root;

    (void)dev;

    vd_println(L"Windows loader: searching for bootmgfw.efi...");

    /* Get root directory */
    {
        EFI_LOADED_IMAGE *li;
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
        EFI_GUID li_guid = LOADED_IMAGE_PROTOCOL;
        EFI_GUID fs_guid = SIMPLE_FILE_SYSTEM_PROTOCOL;

        efi_status = uefi_call_wrapper(gBS->HandleProtocol, 3,
                                       gImageHandle, &li_guid, (void **)&li);
        if (EFI_ERROR(efi_status))
            return VD_ERR_PROTOCOL;

        efi_status = uefi_call_wrapper(gBS->HandleProtocol, 3,
                                       li->DeviceHandle, &fs_guid,
                                       (void **)&fs);
        if (EFI_ERROR(efi_status))
            return VD_ERR_PROTOCOL;

        efi_status = uefi_call_wrapper(fs->OpenVolume, 2, fs, &root);
        if (EFI_ERROR(efi_status))
            return VD_ERR_IO;
    }

    /* Try specific loader path from config first */
    if (entry->loader_path[0] != L'\0') {
        status = find_and_load_efi(root, entry->loader_path, &loader_handle);
        if (!VD_IS_ERROR(status))
            goto start;
    }

    /* Search standard Windows loader paths */
    for (i = 0; win_loader_paths[i] != VD_NULL; i++) {
        vd_debug(L"  Trying: %s", win_loader_paths[i]);
        status = find_and_load_efi(root, win_loader_paths[i], &loader_handle);
        if (!VD_IS_ERROR(status)) {
            vd_println(L"  Found: %s", win_loader_paths[i]);
            goto start;
        }
    }

    vd_error(L"No Windows boot manager found");
    return VD_ERR_NOT_FOUND;

start:
    vd_println(L"  Starting Windows Boot Manager...");

    efi_status = uefi_call_wrapper(gBS->StartImage, 3,
                                   loader_handle, VD_NULL, VD_NULL);
    if (EFI_ERROR(efi_status)) {
        vd_error(L"Windows boot failed: 0x%lx", efi_status);
        return VD_ERR_LOAD_FAILED;
    }

    return VD_SUCCESS;
}
