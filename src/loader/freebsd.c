/*
 * freebsd.c - FreeBSD boot loader
 *
 * Boots FreeBSD by chaining to its loader.efi. FreeBSD's UEFI loader
 * can discover devices through standard EFI_BLOCK_IO_PROTOCOL, so
 * once our virtual disk is registered, loader.efi handles the rest.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

static const vd_wchar *freebsd_loader_paths[] = {
    L"\\boot\\loader.efi",
    L"\\EFI\\freebsd\\loader.efi",
    L"\\EFI\\Boot\\bootx64.efi",
    VD_NULL
};

VD_STATUS vd_loader_freebsd_boot(VDBlockDevice *dev, VDBootEntry *entry)
{
    EFI_STATUS          efi_status;
    EFI_HANDLE          loader_handle = VD_NULL;
    EFI_FILE_PROTOCOL   *root;
    EFI_FILE_PROTOCOL   *file;
    vd_u64              file_size;
    void                *buffer;
    VD_STATUS           status;
    vd_u32              i;
    const vd_wchar      *found_path = VD_NULL;

    (void)dev;

    vd_println(L"FreeBSD loader: searching for loader.efi...");

    /* Get ESP root */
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

    /* Try config-specified path first */
    if (entry->loader_path[0] != L'\0') {
        efi_status = uefi_call_wrapper(root->Open, 5, root, &file,
                                       (CHAR16 *)entry->loader_path,
                                       EFI_FILE_MODE_READ, 0);
        if (!EFI_ERROR(efi_status)) {
            found_path = entry->loader_path;
            goto load;
        }
    }

    /* Search standard paths */
    for (i = 0; freebsd_loader_paths[i] != VD_NULL; i++) {
        efi_status = uefi_call_wrapper(root->Open, 5, root, &file,
                                       (CHAR16 *)freebsd_loader_paths[i],
                                       EFI_FILE_MODE_READ, 0);
        if (!EFI_ERROR(efi_status)) {
            found_path = freebsd_loader_paths[i];
            goto load;
        }
    }

    vd_error(L"No FreeBSD loader found");
    return VD_ERR_NOT_FOUND;

load:
    vd_println(L"  Found: %s", found_path);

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
                                   buffer, file_size, &loader_handle);
    vd_free(buffer);

    if (EFI_ERROR(efi_status)) {
        vd_error(L"LoadImage failed: 0x%lx", efi_status);
        return VD_ERR_LOAD_FAILED;
    }

    vd_println(L"  Starting FreeBSD loader...");

    efi_status = uefi_call_wrapper(gBS->StartImage, 3,
                                   loader_handle, VD_NULL, VD_NULL);
    if (EFI_ERROR(efi_status)) {
        vd_error(L"FreeBSD boot failed: 0x%lx", efi_status);
        return VD_ERR_LOAD_FAILED;
    }

    return VD_SUCCESS;
}

/* Loader dispatch table */
static const VDLoader loaders[] = {
    { L"Linux",   VD_BOOT_TYPE_LINUX,   vd_loader_linux_boot   },
    { L"Windows", VD_BOOT_TYPE_WINDOWS, vd_loader_windows_boot },
    { L"FreeBSD", VD_BOOT_TYPE_FREEBSD, vd_loader_freebsd_boot },
};

VD_STATUS vd_loader_boot(VDBlockDevice *dev, VDBootEntry *entry)
{
    vd_u32 i;

    for (i = 0; i < VD_ARRAY_SIZE(loaders); i++) {
        if (loaders[i].type == entry->type)
            return loaders[i].boot(dev, entry);
    }

    vd_error(L"No loader for boot type %u", entry->type);
    return VD_ERR_UNSUPPORTED;
}

const VDLoader *vd_loader_get_all(vd_u32 *count)
{
    *count = VD_ARRAY_SIZE(loaders);
    return loaders;
}
