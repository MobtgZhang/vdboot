/*
 * vmdk.c - VMware VMDK (Virtual Machine Disk) format driver
 *
 * Supports monolithic sparse VMDK images.
 * Reference: VMware Virtual Disk Format specification
 *
 * Sparse VMDK structure:
 *   Header (512 bytes) → Grain Directory → Grain Tables → Grain Data
 *   Grain = allocation unit (typically 64KB = 128 sectors)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define VMDK_MAGIC          0x564D444B  /* "VMDK" */
#define VMDK_VERSION        1
#define VMDK_GD_AT_END      0xFFFFFFFFFFFFFFFFULL

#define VMDK_GRAIN_UNUSED   0
#define VMDK_DEFAULT_GRAIN_SIZE 128  /* sectors (64 KB) */

typedef struct VD_PACKED {
    vd_u32  magic;
    vd_u32  version;
    vd_u32  flags;
    vd_u64  capacity;
    vd_u64  grain_size;
    vd_u64  descriptor_offset;
    vd_u64  descriptor_size;
    vd_u32  num_gtes_per_gt;
    vd_u64  rgd_offset;
    vd_u64  gd_offset;
    vd_u64  overhead;
    vd_u8   unclean_shutdown;
    vd_char single_end_line_char;
    vd_char non_end_line_char;
    vd_char double_end_line_char1;
    vd_char double_end_line_char2;
    vd_u16  compress_algorithm;
    vd_u8   pad[433];
} VmdkSparseHeader;

typedef struct {
    VmdkSparseHeader    header;
    vd_u32              *grain_directory;
    vd_u32              gd_entries;
    vd_u32              gtes_per_gt;
    vd_u64              grain_size;         /* in sectors */
    vd_u64              grain_table_coverage; /* sectors covered per GD entry */
} VmdkData;

static VD_STATUS vmdk_open(VDisk *disk, EFI_FILE_PROTOCOL *file)
{
    VmdkData    *vmdk;
    VD_STATUS   status;

    vmdk = vd_alloc_zero(sizeof(VmdkData));
    if (!vmdk)
        return VD_ERR_OUT_OF_MEMORY;

    status = vd_file_read_at(file, 0, &vmdk->header, sizeof(VmdkSparseHeader));
    if (VD_IS_ERROR(status))
        goto fail;

    if (vd_le32(vmdk->header.magic) != VMDK_MAGIC) {
        status = VD_ERR_FORMAT;
        goto fail;
    }

    vmdk->grain_size = vd_le64(vmdk->header.grain_size);
    vmdk->gtes_per_gt = vd_le32(vmdk->header.num_gtes_per_gt);
    if (vmdk->gtes_per_gt == 0)
        vmdk->gtes_per_gt = 512;

    vmdk->grain_table_coverage = vmdk->grain_size * vmdk->gtes_per_gt;

    vd_u64 capacity = vd_le64(vmdk->header.capacity);
    disk->total_sectors = capacity;
    disk->disk_size = capacity * VD_SECTOR_SIZE;
    disk->sector_size = VD_SECTOR_SIZE;
    disk->type = VDISK_TYPE_DYNAMIC;

    /* Load grain directory */
    vd_u64 gd_offset = vd_le64(vmdk->header.gd_offset);
    if (gd_offset == VMDK_GD_AT_END) {
        vd_error(L"VMDK: grain directory at end not supported yet");
        status = VD_ERR_UNSUPPORTED;
        goto fail;
    }

    vmdk->gd_entries = (vd_u32)((capacity + vmdk->grain_table_coverage - 1)
                                 / vmdk->grain_table_coverage);
    vd_size gd_size = vmdk->gd_entries * sizeof(vd_u32);

    vmdk->grain_directory = vd_alloc(gd_size);
    if (!vmdk->grain_directory) {
        status = VD_ERR_OUT_OF_MEMORY;
        goto fail;
    }

    status = vd_file_read_at(file, gd_offset * VD_SECTOR_SIZE,
                             vmdk->grain_directory, gd_size);
    if (VD_IS_ERROR(status))
        goto fail;

    disk->format_data = vmdk;
    return VD_SUCCESS;

fail:
    if (vmdk->grain_directory)
        vd_free(vmdk->grain_directory);
    vd_free(vmdk);
    return status;
}

static VD_STATUS vmdk_read_sectors(VDisk *disk, vd_u64 lba,
                                   vd_u32 count, void *buffer)
{
    VmdkData    *vmdk = disk->format_data;
    vd_u8       *buf = buffer;
    VD_STATUS   status;

    while (count > 0) {
        vd_u32 gd_idx = (vd_u32)(lba / vmdk->grain_table_coverage);
        vd_u64 lba_in_gd = lba % vmdk->grain_table_coverage;
        vd_u32 gt_idx = (vd_u32)(lba_in_gd / vmdk->grain_size);
        vd_u32 sector_in_grain = (vd_u32)(lba_in_gd % vmdk->grain_size);
        vd_u32 sectors_left = (vd_u32)(vmdk->grain_size - sector_in_grain);
        vd_u32 to_read = VD_MIN(count, sectors_left);

        vd_u32 gt_offset = vd_le32(vmdk->grain_directory[gd_idx]);

        if (gt_offset == 0) {
            vd_memzero(buf, to_read * VD_SECTOR_SIZE);
        } else {
            /* Read grain table entry */
            vd_u32 grain_offset;
            vd_u64 gt_byte_offset = (vd_u64)gt_offset * VD_SECTOR_SIZE
                                    + gt_idx * sizeof(vd_u32);

            status = vd_file_read_at(disk->file, gt_byte_offset,
                                     &grain_offset, sizeof(vd_u32));
            if (VD_IS_ERROR(status))
                return status;

            grain_offset = vd_le32(grain_offset);

            if (grain_offset == VMDK_GRAIN_UNUSED) {
                vd_memzero(buf, to_read * VD_SECTOR_SIZE);
            } else {
                vd_u64 data_offset = (vd_u64)grain_offset * VD_SECTOR_SIZE
                                     + (vd_u64)sector_in_grain * VD_SECTOR_SIZE;

                status = vd_file_read_at(disk->file, data_offset,
                                         buf, to_read * VD_SECTOR_SIZE);
                if (VD_IS_ERROR(status))
                    return status;
            }
        }

        lba += to_read;
        count -= to_read;
        buf += to_read * VD_SECTOR_SIZE;
    }

    return VD_SUCCESS;
}

static VD_STATUS vmdk_write_sectors(VDisk *disk, vd_u64 lba,
                                    vd_u32 count, const void *buffer)
{
    (void)disk; (void)lba; (void)count; (void)buffer;
    return VD_ERR_UNSUPPORTED;
}

static VD_STATUS vmdk_flush(VDisk *disk)
{
    EFI_STATUS efi_status;
    efi_status = uefi_call_wrapper(disk->file->Flush, 1, disk->file);
    return EFI_ERROR(efi_status) ? VD_ERR_IO : VD_SUCCESS;
}

static VD_STATUS vmdk_close(VDisk *disk)
{
    VmdkData *vmdk = disk->format_data;

    if (vmdk) {
        if (vmdk->grain_directory)
            vd_free(vmdk->grain_directory);
        vd_free(vmdk);
        disk->format_data = VD_NULL;
    }

    return VD_SUCCESS;
}

static VD_STATUS vmdk_get_info(VDisk *disk, vd_wchar *buf, vd_size len)
{
    VmdkData *vmdk = disk->format_data;

    SPrint(buf, len * sizeof(vd_wchar),
           L"VMDK Sparse, grain=%lu sectors, %lu MB",
           vmdk->grain_size,
           disk->disk_size / (1024 * 1024));

    return VD_SUCCESS;
}

static const VDiskOps vmdk_ops = {
    .open           = vmdk_open,
    .read_sectors   = vmdk_read_sectors,
    .write_sectors  = vmdk_write_sectors,
    .flush          = vmdk_flush,
    .close          = vmdk_close,
    .get_info       = vmdk_get_info,
};

const VDiskOps *vdisk_get_vmdk_ops(void)
{
    return &vmdk_ops;
}
