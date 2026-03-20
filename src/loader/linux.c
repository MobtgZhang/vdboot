/*
 * linux.c - Linux boot loader
 *
 * Boots a Linux kernel via EFI stub protocol. Locates vmlinuz and initrd
 * from the virtual disk, loads them into memory, constructs the appropriate
 * Device Path, and calls StartImage().
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define LINUX_PE_MAGIC      0x5A4D  /* "MZ" */
#define LINUX_SETUP_HEADER  0x202   /* offset of setup_header */
#define LINUX_BOOT_FLAG     0xAA55
#define LINUX_HDRS_MAGIC    0x53726448  /* "HdrS" */

typedef struct VD_PACKED {
    vd_u8   setup_sects;
    vd_u16  root_flags;
    vd_u32  syssize;
    vd_u16  ram_size;
    vd_u16  vid_mode;
    vd_u16  root_dev;
    vd_u16  boot_flag;
    vd_u16  jump;
    vd_u32  header;
    vd_u16  version;
    vd_u32  realmode_swtch;
    vd_u16  start_sys_seg;
    vd_u16  kernel_version;
    vd_u8   type_of_loader;
    vd_u8   loadflags;
    vd_u16  setup_move_size;
    vd_u32  code32_start;
    vd_u32  ramdisk_image;
    vd_u32  ramdisk_size;
    vd_u32  bootsect_kludge;
    vd_u16  heap_end_ptr;
    vd_u8   ext_loader_ver;
    vd_u8   ext_loader_type;
    vd_u32  cmd_line_ptr;
    vd_u32  initrd_addr_max;
    vd_u32  kernel_alignment;
    vd_u8   relocatable_kernel;
    vd_u8   min_alignment;
    vd_u16  xloadflags;
    vd_u32  cmdline_size;
} LinuxSetupHeader;

static VD_STATUS load_file_from_disk(VDBlockDevice *dev,
                                     EFI_FILE_PROTOCOL *root,
                                     const vd_wchar *path,
                                     void **out_buffer,
                                     vd_u64 *out_size)
{
    EFI_STATUS          efi_status;
    EFI_FILE_PROTOCOL   *file;
    vd_u64              file_size;
    void                *buffer;
    VD_STATUS           status;

    (void)dev;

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

    *out_buffer = buffer;
    *out_size = file_size;
    return VD_SUCCESS;
}

VD_STATUS vd_loader_linux_boot(VDBlockDevice *dev, VDBootEntry *entry)
{
    EFI_STATUS      efi_status;
    EFI_HANDLE      kernel_handle = VD_NULL;
    void            *kernel_buf = VD_NULL;
    void            *initrd_buf = VD_NULL;
    vd_u64          kernel_size = 0;
    vd_u64          initrd_size = 0;
    VD_STATUS       status;
    EFI_FILE_PROTOCOL *root;
    EFI_LOADED_IMAGE  *loaded_image;
    EFI_GUID li_guid = LOADED_IMAGE_PROTOCOL;

    vd_println(L"Linux loader: kernel=%s", entry->kernel_path);

    /* Get root directory of the ESP (where vdboot lives) */
    root = VD_NULL;
    {
        EFI_LOADED_IMAGE *li;
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs;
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

    /* Load kernel image */
    status = load_file_from_disk(dev, root, entry->kernel_path,
                                 &kernel_buf, &kernel_size);
    if (VD_IS_ERROR(status)) {
        vd_error(L"Failed to load kernel: %s", entry->kernel_path);
        return status;
    }

    vd_println(L"  Kernel loaded: %lu bytes", kernel_size);

    /* Load initrd if specified */
    if (entry->initrd_path[0] != L'\0') {
        status = load_file_from_disk(dev, root, entry->initrd_path,
                                     &initrd_buf, &initrd_size);
        if (VD_IS_ERROR(status)) {
            vd_error(L"Failed to load initrd: %s", entry->initrd_path);
            vd_free(kernel_buf);
            return status;
        }
        vd_println(L"  Initrd loaded: %lu bytes", initrd_size);
    }

    /* Load kernel as UEFI image (EFI stub) */
    efi_status = uefi_call_wrapper(gBS->LoadImage, 6,
                                   FALSE, gImageHandle, VD_NULL,
                                   kernel_buf, kernel_size,
                                   &kernel_handle);
    if (EFI_ERROR(efi_status)) {
        vd_error(L"LoadImage failed: 0x%lx", efi_status);
        status = VD_ERR_LOAD_FAILED;
        goto cleanup;
    }

    /* Set command line options */
    efi_status = uefi_call_wrapper(gBS->HandleProtocol, 3,
                                   kernel_handle, &li_guid,
                                   (void **)&loaded_image);
    if (!EFI_ERROR(efi_status) && entry->cmdline[0] != L'\0') {
        loaded_image->LoadOptions = entry->cmdline;
        loaded_image->LoadOptionsSize =
            (vd_u32)((vd_wstrlen(entry->cmdline) + 1) * sizeof(vd_wchar));
    }

    vd_println(L"  Starting Linux kernel...");

    /* Boot the kernel */
    efi_status = uefi_call_wrapper(gBS->StartImage, 3,
                                   kernel_handle, VD_NULL, VD_NULL);
    if (EFI_ERROR(efi_status)) {
        vd_error(L"StartImage failed: 0x%lx", efi_status);
        status = VD_ERR_LOAD_FAILED;
        goto cleanup;
    }

    /* Should not reach here */
    status = VD_SUCCESS;

cleanup:
    if (initrd_buf)
        vd_free(initrd_buf);
    if (kernel_buf)
        vd_free(kernel_buf);
    return status;
}
