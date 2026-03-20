/*
 * main.c - UEFI application entry point for vdboot
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

EFI_HANDLE          gImageHandle;
EFI_SYSTEM_TABLE    *gST;
EFI_BOOT_SERVICES   *gBS;
EFI_RUNTIME_SERVICES *gRT;

static VDConfig     gConfig;

static EFI_FILE_PROTOCOL *open_root_volume(void)
{
    EFI_STATUS                      status;
    EFI_LOADED_IMAGE                *loaded_image;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
    EFI_FILE_PROTOCOL               *root;
    EFI_GUID li_guid = LOADED_IMAGE_PROTOCOL;
    EFI_GUID fs_guid = SIMPLE_FILE_SYSTEM_PROTOCOL;

    status = uefi_call_wrapper(gBS->HandleProtocol, 3,
                               gImageHandle, &li_guid, (void **)&loaded_image);
    if (EFI_ERROR(status))
        return VD_NULL;

    status = uefi_call_wrapper(gBS->HandleProtocol, 3,
                               loaded_image->DeviceHandle, &fs_guid,
                               (void **)&fs);
    if (EFI_ERROR(status))
        return VD_NULL;

    status = uefi_call_wrapper(fs->OpenVolume, 2, fs, &root);
    if (EFI_ERROR(status))
        return VD_NULL;

    return root;
}

VD_STATUS vdboot_init(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *systab)
{
    gImageHandle = image_handle;
    gST = systab;
    gBS = systab->BootServices;
    gRT = systab->RuntimeServices;

    InitializeLib(image_handle, systab);
    return VD_SUCCESS;
}

static VD_STATUS boot_entry(EFI_FILE_PROTOCOL *root, VDBootEntry *entry)
{
    VD_STATUS       status;
    VDisk           *disk = VD_NULL;
    VDBlockDevice   *blk_dev = VD_NULL;

    vd_println(L"Opening virtual disk: %s", entry->disk_path);

    status = vdisk_open_path(&disk, root, entry->disk_path);
    if (VD_IS_ERROR(status)) {
        vd_error(L"Failed to open disk: %s", vd_status_string(status));
        return status;
    }

    vd_println(L"  Format: %s, Sectors: %lu, Sector size: %u",
               vdisk_format_name(disk->format),
               disk->total_sectors, disk->sector_size);

    status = vd_blockio_install(disk, &blk_dev);
    if (VD_IS_ERROR(status)) {
        vd_error(L"Failed to install Block I/O: %s",
                 vd_status_string(status));
        vdisk_close(disk);
        return status;
    }

    vd_println(L"Block I/O protocol installed, booting %s...",
               entry->name);

    status = vd_loader_boot(blk_dev, entry);
    if (VD_IS_ERROR(status)) {
        vd_error(L"Boot failed: %s", vd_status_string(status));
        vd_blockio_uninstall(blk_dev);
        vdisk_close(disk);
        return status;
    }

    /* Should not reach here if boot succeeds */
    return VD_SUCCESS;
}

VD_STATUS vdboot_run(void)
{
    VD_STATUS       status;
    EFI_FILE_PROTOCOL *root;
    VDBootEntry     *entry;

    root = open_root_volume();
    if (!root) {
        vd_error(L"Failed to open root volume");
        return VD_ERR_IO;
    }

    status = vd_config_load(&gConfig, root, L"\\EFI\\vdboot\\vdboot.ini");
    if (VD_IS_ERROR(status)) {
        vd_error(L"Failed to load config: %s", vd_status_string(status));
        vd_println(L"Using default configuration...");
    }

    if (gConfig.entry_count == 0) {
        vd_error(L"No boot entries configured");
        return VD_ERR_CONFIG;
    }

    if (gConfig.entry_count == 1 || gConfig.timeout == 0) {
        entry = vd_config_get_default(&gConfig);
        if (!entry)
            entry = &gConfig.entries[0];
        return boot_entry(root, entry);
    }

    entry = vd_menu_select(&gConfig);
    if (!entry) {
        vd_println(L"Boot cancelled.");
        return VD_ERR_ABORTED;
    }

    return boot_entry(root, entry);
}

void vdboot_shutdown(void)
{
    vd_println(L"vdboot shutdown.");
}

EFI_STATUS
EFIAPI
efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *systab)
{
    VD_STATUS status;

    status = vdboot_init(image_handle, systab);
    if (VD_IS_ERROR(status))
        return EFI_LOAD_ERROR;

    vd_clear_screen();
    vd_set_color(VD_COLOR_LGREEN, VD_COLOR_BLACK);
    vd_println(L"vdboot %s - Virtual Disk Boot Loader", VDBOOT_VERSION_STRING);
    vd_reset_color();
    vd_println(L"");

    status = vdboot_run();
    if (VD_IS_ERROR(status)) {
        vd_error(L"Boot failed. Press any key to exit.");
        vd_wait_key();
    }

    vdboot_shutdown();
    return EFI_SUCCESS;
}
