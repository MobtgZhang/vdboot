/*
 * vdisk.c - Virtual Disk Abstraction Layer core
 *
 * Handles format detection, disk open/close, and sector-level I/O
 * routing through the format-specific driver.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

/* Magic signatures for format detection */
#define VHD_FOOTER_MAGIC    0x636F6E6563746978ULL  /* "conectix" */
#define VMDK_MAGIC          0x564D444B             /* "VMDK" */
#define VDI_MAGIC           0xBEDA107F
#define QCOW2_MAGIC         0x514649FB             /* "QFI\xFB" */

static const struct {
    VDiskFormat     format;
    const vd_wchar  *name;
} format_names[] = {
    { VDISK_FORMAT_VHD,     L"VHD"     },
    { VDISK_FORMAT_VMDK,    L"VMDK"    },
    { VDISK_FORMAT_VDI,     L"VDI"     },
    { VDISK_FORMAT_QCOW2,   L"QCOW2"   },
    { VDISK_FORMAT_RAW,     L"RAW"     },
    { VDISK_FORMAT_UNKNOWN, L"Unknown" },
};

const vd_wchar *vdisk_format_name(VDiskFormat fmt)
{
    vd_u32 i;
    for (i = 0; i < VD_ARRAY_SIZE(format_names); i++) {
        if (format_names[i].format == fmt)
            return format_names[i].name;
    }
    return L"Unknown";
}

VDiskFormat vdisk_detect_format(EFI_FILE_PROTOCOL *file)
{
    vd_u8       header[512];
    VD_STATUS   status;
    vd_u32      magic32;
    vd_u64      magic64;
    vd_u64      file_size;

    status = vd_file_read_at(file, 0, header, sizeof(header));
    if (VD_IS_ERROR(status))
        return VDISK_FORMAT_UNKNOWN;

    /* QCOW2: big-endian magic at offset 0 */
    magic32 = vd_be32(*(vd_u32 *)header);
    if (magic32 == QCOW2_MAGIC)
        return VDISK_FORMAT_QCOW2;

    /* VDI: magic at offset 0x40 */
    magic32 = vd_le32(*(vd_u32 *)(header + 0x40));
    if (magic32 == VDI_MAGIC)
        return VDISK_FORMAT_VDI;

    /* VMDK: sparse header magic at offset 0 */
    magic32 = vd_le32(*(vd_u32 *)header);
    if (magic32 == VMDK_MAGIC)
        return VDISK_FORMAT_VMDK;

    /* VHD: footer at end of file - check "conectix" signature */
    status = vd_file_get_size(file, &file_size);
    if (!VD_IS_ERROR(status) && file_size >= 512) {
        vd_u8 footer[512];
        status = vd_file_read_at(file, file_size - 512, footer, 512);
        if (!VD_IS_ERROR(status)) {
            magic64 = *(vd_u64 *)footer;
            if (vd_be64(magic64) == VHD_FOOTER_MAGIC)
                return VDISK_FORMAT_VHD;
        }

        /* VHD also has a copy of footer at offset 0 for dynamic disks */
        magic64 = *(vd_u64 *)header;
        if (vd_be64(magic64) == VHD_FOOTER_MAGIC)
            return VDISK_FORMAT_VHD;
    }

    return VDISK_FORMAT_UNKNOWN;
}

static const VDiskOps *get_format_ops(VDiskFormat format)
{
    switch (format) {
    case VDISK_FORMAT_VHD:   return vdisk_get_vhd_ops();
    case VDISK_FORMAT_VMDK:  return vdisk_get_vmdk_ops();
    case VDISK_FORMAT_VDI:   return vdisk_get_vdi_ops();
    case VDISK_FORMAT_QCOW2: return vdisk_get_qcow2_ops();
    default:                 return VD_NULL;
    }
}

VD_STATUS vdisk_open(VDisk **out_disk, EFI_FILE_PROTOCOL *file)
{
    VDisk       *disk;
    VDiskFormat format;
    VD_STATUS   status;

    if (!out_disk || !file)
        return VD_ERR_INVALID_PARAM;

    format = vdisk_detect_format(file);
    if (format == VDISK_FORMAT_UNKNOWN) {
        vd_error(L"Unknown virtual disk format");
        return VD_ERR_FORMAT;
    }

    disk = vd_alloc_zero(sizeof(VDisk));
    if (!disk)
        return VD_ERR_OUT_OF_MEMORY;

    disk->format = format;
    disk->file = file;
    disk->sector_size = VD_SECTOR_SIZE;
    disk->ops = get_format_ops(format);

    if (!disk->ops) {
        vd_free(disk);
        return VD_ERR_UNSUPPORTED;
    }

    status = disk->ops->open(disk, file);
    if (VD_IS_ERROR(status)) {
        vd_free(disk);
        return status;
    }

    *out_disk = disk;
    return VD_SUCCESS;
}

VD_STATUS vdisk_open_path(VDisk **out_disk, EFI_FILE_PROTOCOL *root_dir,
                          const vd_wchar *path)
{
    EFI_STATUS          efi_status;
    EFI_FILE_PROTOCOL   *file;

    efi_status = uefi_call_wrapper(root_dir->Open, 5, root_dir, &file,
                                   (CHAR16 *)path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(efi_status))
        return VD_ERR_NOT_FOUND;

    return vdisk_open(out_disk, file);
}

VD_STATUS vdisk_read(VDisk *disk, vd_u64 lba, vd_u32 count, void *buffer)
{
    if (!disk || !disk->ops || !disk->ops->read_sectors || !buffer)
        return VD_ERR_INVALID_PARAM;

    if (lba + count > disk->total_sectors)
        return VD_ERR_INVALID_PARAM;

    return disk->ops->read_sectors(disk, lba, count, buffer);
}

VD_STATUS vdisk_write(VDisk *disk, vd_u64 lba, vd_u32 count,
                      const void *buffer)
{
    if (!disk || !disk->ops || !buffer)
        return VD_ERR_INVALID_PARAM;

    if (disk->flags & VDISK_FLAG_READONLY)
        return VD_ERR_WRITE_PROTECTED;

    if (!disk->ops->write_sectors)
        return VD_ERR_UNSUPPORTED;

    if (lba + count > disk->total_sectors)
        return VD_ERR_INVALID_PARAM;

    return disk->ops->write_sectors(disk, lba, count, buffer);
}

VD_STATUS vdisk_flush(VDisk *disk)
{
    if (!disk || !disk->ops)
        return VD_ERR_INVALID_PARAM;

    if (disk->ops->flush)
        return disk->ops->flush(disk);

    return VD_SUCCESS;
}

void vdisk_close(VDisk *disk)
{
    if (!disk)
        return;

    if (disk->ops && disk->ops->close)
        disk->ops->close(disk);

    if (disk->parent)
        vdisk_close(disk->parent);

    if (disk->file)
        uefi_call_wrapper(disk->file->Close, 1, disk->file);

    vd_free(disk);
}
