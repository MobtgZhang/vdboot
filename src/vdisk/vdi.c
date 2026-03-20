/*
 * vdi.c - VirtualBox VDI (Virtual Disk Image) format driver
 *
 * Supports VDI normal (dynamic) images.
 * Reference: VirtualBox source code (VDI format)
 *
 * VDI structure:
 *   Pre-Header (64 bytes) → Header → Block Map → Data Blocks
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define VDI_SIGNATURE       0xBEDA107F
#define VDI_VERSION_1_1     0x00010001

#define VDI_IMAGE_TYPE_DYNAMIC      1
#define VDI_IMAGE_TYPE_FIXED        2
#define VDI_IMAGE_TYPE_DIFF         4

#define VDI_BLOCK_FREE      ((vd_u32)~0)
#define VDI_BLOCK_ZERO      ((vd_u32)~1)

typedef struct VD_PACKED {
    vd_char     file_info[64];
    vd_u32      signature;
    vd_u32      version;
} VdiPreHeader;

typedef struct VD_PACKED {
    vd_u32      header_size;
    vd_u32      image_type;
    vd_u32      image_flags;
    vd_char     description[256];
    vd_u32      offset_blocks;
    vd_u32      offset_data;
    vd_u32      cylinders;
    vd_u32      heads;
    vd_u32      sectors;
    vd_u32      sector_size;
    vd_u32      unused;
    vd_u64      disk_size;
    vd_u32      block_size;
    vd_u32      block_extra;
    vd_u32      blocks_in_image;
    vd_u32      blocks_allocated;
    vd_u8       uuid_image[16];
    vd_u8       uuid_last_snap[16];
    vd_u8       uuid_link[16];
    vd_u8       uuid_parent[16];
} VdiHeader;

typedef struct {
    VdiPreHeader    pre_header;
    VdiHeader       header;
    vd_u32          *block_map;
    vd_u32          block_count;
    vd_u32          block_size;
    vd_u32          data_offset;
    vd_u32          sectors_per_block;
} VdiData;

static VD_STATUS vdi_open(VDisk *disk, EFI_FILE_PROTOCOL *file)
{
    VdiData     *vdi;
    VD_STATUS   status;

    vdi = vd_alloc_zero(sizeof(VdiData));
    if (!vdi)
        return VD_ERR_OUT_OF_MEMORY;

    status = vd_file_read_at(file, 0, &vdi->pre_header,
                             sizeof(VdiPreHeader));
    if (VD_IS_ERROR(status))
        goto fail;

    if (vd_le32(vdi->pre_header.signature) != VDI_SIGNATURE) {
        status = VD_ERR_FORMAT;
        goto fail;
    }

    status = vd_file_read_at(file, sizeof(VdiPreHeader),
                             &vdi->header, sizeof(VdiHeader));
    if (VD_IS_ERROR(status))
        goto fail;

    vdi->block_size = vd_le32(vdi->header.block_size);
    vdi->block_count = vd_le32(vdi->header.blocks_in_image);
    vdi->data_offset = vd_le32(vdi->header.offset_data);
    vdi->sectors_per_block = vdi->block_size / VD_SECTOR_SIZE;

    disk->disk_size = vd_le64(vdi->header.disk_size);
    disk->total_sectors = disk->disk_size / VD_SECTOR_SIZE;
    disk->sector_size = VD_SECTOR_SIZE;

    vd_u32 img_type = vd_le32(vdi->header.image_type);
    switch (img_type) {
    case VDI_IMAGE_TYPE_DYNAMIC:
        disk->type = VDISK_TYPE_DYNAMIC;
        break;
    case VDI_IMAGE_TYPE_FIXED:
        disk->type = VDISK_TYPE_FIXED;
        break;
    case VDI_IMAGE_TYPE_DIFF:
        disk->type = VDISK_TYPE_DIFFERENCING;
        break;
    default:
        status = VD_ERR_UNSUPPORTED;
        goto fail;
    }

    /* Load block map */
    vd_u32 bm_offset = vd_le32(vdi->header.offset_blocks);
    vd_size bm_size = vdi->block_count * sizeof(vd_u32);

    vdi->block_map = vd_alloc(bm_size);
    if (!vdi->block_map) {
        status = VD_ERR_OUT_OF_MEMORY;
        goto fail;
    }

    status = vd_file_read_at(file, bm_offset, vdi->block_map, bm_size);
    if (VD_IS_ERROR(status))
        goto fail;

    disk->format_data = vdi;
    return VD_SUCCESS;

fail:
    if (vdi->block_map)
        vd_free(vdi->block_map);
    vd_free(vdi);
    return status;
}

static VD_STATUS vdi_read_sectors(VDisk *disk, vd_u64 lba,
                                  vd_u32 count, void *buffer)
{
    VdiData     *vdi = disk->format_data;
    vd_u8       *buf = buffer;
    VD_STATUS   status;

    while (count > 0) {
        vd_u32 block_idx = (vd_u32)(lba / vdi->sectors_per_block);
        vd_u32 sector_in_block = (vd_u32)(lba % vdi->sectors_per_block);
        vd_u32 sectors_left = vdi->sectors_per_block - sector_in_block;
        vd_u32 to_read = VD_MIN(count, sectors_left);

        vd_u32 phys_block = vd_le32(vdi->block_map[block_idx]);

        if (phys_block == VDI_BLOCK_FREE || phys_block == VDI_BLOCK_ZERO) {
            if (disk->type == VDISK_TYPE_DIFFERENCING && disk->parent) {
                status = vdisk_read(disk->parent, lba, to_read, buf);
                if (VD_IS_ERROR(status))
                    return status;
            } else {
                vd_memzero(buf, to_read * VD_SECTOR_SIZE);
            }
        } else {
            vd_u64 data_offset = (vd_u64)vdi->data_offset
                                 + (vd_u64)phys_block * vdi->block_size
                                 + (vd_u64)sector_in_block * VD_SECTOR_SIZE;

            status = vd_file_read_at(disk->file, data_offset,
                                     buf, to_read * VD_SECTOR_SIZE);
            if (VD_IS_ERROR(status))
                return status;
        }

        lba += to_read;
        count -= to_read;
        buf += to_read * VD_SECTOR_SIZE;
    }

    return VD_SUCCESS;
}

static VD_STATUS vdi_write_sectors(VDisk *disk, vd_u64 lba,
                                   vd_u32 count, const void *buffer)
{
    (void)disk; (void)lba; (void)count; (void)buffer;
    return VD_ERR_UNSUPPORTED;
}

static VD_STATUS vdi_flush(VDisk *disk)
{
    EFI_STATUS efi_status;
    efi_status = uefi_call_wrapper(disk->file->Flush, 1, disk->file);
    return EFI_ERROR(efi_status) ? VD_ERR_IO : VD_SUCCESS;
}

static VD_STATUS vdi_close(VDisk *disk)
{
    VdiData *vdi = disk->format_data;

    if (vdi) {
        if (vdi->block_map)
            vd_free(vdi->block_map);
        vd_free(vdi);
        disk->format_data = VD_NULL;
    }

    return VD_SUCCESS;
}

static VD_STATUS vdi_get_info(VDisk *disk, vd_wchar *buf, vd_size len)
{
    VdiData *vdi = disk->format_data;

    SPrint(buf, len * sizeof(vd_wchar),
           L"VDI, %u blocks (%u alloc), block=%u KB, %lu MB",
           vdi->block_count,
           vd_le32(vdi->header.blocks_allocated),
           vdi->block_size / 1024,
           disk->disk_size / (1024 * 1024));

    return VD_SUCCESS;
}

static const VDiskOps vdi_ops = {
    .open           = vdi_open,
    .read_sectors   = vdi_read_sectors,
    .write_sectors  = vdi_write_sectors,
    .flush          = vdi_flush,
    .close          = vdi_close,
    .get_info       = vdi_get_info,
};

const VDiskOps *vdisk_get_vdi_ops(void)
{
    return &vdi_ops;
}
