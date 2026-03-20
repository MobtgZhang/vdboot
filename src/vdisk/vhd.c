/*
 * vhd.c - Microsoft VHD (Virtual Hard Disk) format driver
 *
 * Supports Fixed, Dynamic, and Differencing VHD images.
 * Reference: Microsoft VHD Specification (2006)
 *
 * Fixed VHD:   Raw data followed by a 512-byte footer
 * Dynamic VHD: Footer + Sparse Header + BAT (Block Allocation Table) + Data
 * Differencing: Same as Dynamic, but with a parent locator chain
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define VHD_FOOTER_COOKIE       0x636F6E6563746978ULL  /* "conectix" (BE) */
#define VHD_DYNAMIC_COOKIE      0x6378737061727365ULL  /* "cxsparse" (BE) */

#define VHD_DISK_TYPE_FIXED         2
#define VHD_DISK_TYPE_DYNAMIC       3
#define VHD_DISK_TYPE_DIFFERENCING  4

#define VHD_SECTOR_SIZE     512
#define VHD_BAT_ENTRY_UNUSED 0xFFFFFFFF

typedef struct VD_PACKED {
    vd_u64  cookie;
    vd_u32  features;
    vd_u32  file_format_version;
    vd_u64  data_offset;
    vd_u32  timestamp;
    vd_u32  creator_app;
    vd_u32  creator_version;
    vd_u32  creator_host_os;
    vd_u64  original_size;
    vd_u64  current_size;
    vd_u32  disk_geometry;
    vd_u32  disk_type;
    vd_u32  checksum;
    vd_u8   unique_id[16];
    vd_u8   saved_state;
    vd_u8   reserved[427];
} VhdFooter;

typedef struct VD_PACKED {
    vd_u64  cookie;
    vd_u64  data_offset;
    vd_u64  table_offset;
    vd_u32  header_version;
    vd_u32  max_table_entries;
    vd_u32  block_size;
    vd_u32  checksum;
    vd_u8   parent_unique_id[16];
    vd_u32  parent_timestamp;
    vd_u32  reserved1;
    vd_u16  parent_name[256];
    vd_u8   parent_locator[8][24];
    vd_u8   reserved2[256];
} VhdDynamicHeader;

typedef struct {
    VhdFooter           footer;
    VhdDynamicHeader    dyn_header;
    vd_u32              *bat;
    vd_u32              bat_entries;
    vd_u32              block_size;
    vd_u32              sectors_per_block;
    vd_u32              bitmap_size;
} VhdData;

static VD_STATUS vhd_open(VDisk *disk, EFI_FILE_PROTOCOL *file)
{
    VhdData     *vhd;
    VD_STATUS   status;
    vd_u64      file_size;

    vhd = vd_alloc_zero(sizeof(VhdData));
    if (!vhd)
        return VD_ERR_OUT_OF_MEMORY;

    status = vd_file_get_size(file, &file_size);
    if (VD_IS_ERROR(status))
        goto fail;

    /* Read footer from end of file */
    status = vd_file_read_at(file, file_size - sizeof(VhdFooter),
                             &vhd->footer, sizeof(VhdFooter));
    if (VD_IS_ERROR(status))
        goto fail;

    if (vd_be64(vhd->footer.cookie) != VHD_FOOTER_COOKIE) {
        status = VD_ERR_FORMAT;
        goto fail;
    }

    disk->disk_size = vd_be64(vhd->footer.current_size);
    disk->total_sectors = disk->disk_size / VHD_SECTOR_SIZE;
    disk->sector_size = VHD_SECTOR_SIZE;

    vd_u32 disk_type = vd_be32(vhd->footer.disk_type);

    switch (disk_type) {
    case VHD_DISK_TYPE_FIXED:
        disk->type = VDISK_TYPE_FIXED;
        break;

    case VHD_DISK_TYPE_DYNAMIC:
        disk->type = VDISK_TYPE_DYNAMIC;
        break;

    case VHD_DISK_TYPE_DIFFERENCING:
        disk->type = VDISK_TYPE_DIFFERENCING;
        break;

    default:
        vd_error(L"VHD: unsupported disk type %u", disk_type);
        status = VD_ERR_UNSUPPORTED;
        goto fail;
    }

    if (disk->type == VDISK_TYPE_DYNAMIC ||
        disk->type == VDISK_TYPE_DIFFERENCING) {

        vd_u64 dyn_offset = vd_be64(vhd->footer.data_offset);

        status = vd_file_read_at(file, dyn_offset,
                                 &vhd->dyn_header, sizeof(VhdDynamicHeader));
        if (VD_IS_ERROR(status))
            goto fail;

        if (vd_be64(vhd->dyn_header.cookie) != VHD_DYNAMIC_COOKIE) {
            status = VD_ERR_FORMAT;
            goto fail;
        }

        vhd->block_size = vd_be32(vhd->dyn_header.block_size);
        vhd->bat_entries = vd_be32(vhd->dyn_header.max_table_entries);
        vhd->sectors_per_block = vhd->block_size / VHD_SECTOR_SIZE;
        /*
         * Each block is preceded by a sector bitmap: one bit per sector,
         * rounded up to the next 512-byte boundary.
         */
        vhd->bitmap_size = VD_ALIGN_UP(vhd->sectors_per_block / 8,
                                        VHD_SECTOR_SIZE);

        vd_u64 bat_offset = vd_be64(vhd->dyn_header.table_offset);
        vd_size bat_size = vhd->bat_entries * sizeof(vd_u32);

        vhd->bat = vd_alloc(bat_size);
        if (!vhd->bat) {
            status = VD_ERR_OUT_OF_MEMORY;
            goto fail;
        }

        status = vd_file_read_at(file, bat_offset, vhd->bat, bat_size);
        if (VD_IS_ERROR(status))
            goto fail;
    }

    disk->format_data = vhd;
    return VD_SUCCESS;

fail:
    if (vhd->bat)
        vd_free(vhd->bat);
    vd_free(vhd);
    return status;
}

static VD_STATUS vhd_read_fixed(VDisk *disk, vd_u64 lba,
                                vd_u32 count, void *buffer)
{
    vd_u64 offset = lba * disk->sector_size;
    vd_size size = (vd_size)count * disk->sector_size;

    return vd_file_read_at(disk->file, offset, buffer, size);
}

static VD_STATUS vhd_read_dynamic(VDisk *disk, vd_u64 lba,
                                  vd_u32 count, void *buffer)
{
    VhdData     *vhd = disk->format_data;
    vd_u8       *buf = buffer;
    VD_STATUS   status;

    while (count > 0) {
        vd_u32 block_idx = (vd_u32)(lba / vhd->sectors_per_block);
        vd_u32 sector_in_block = (vd_u32)(lba % vhd->sectors_per_block);
        vd_u32 sectors_left = vhd->sectors_per_block - sector_in_block;
        vd_u32 to_read = VD_MIN(count, sectors_left);

        vd_u32 bat_entry = vd_be32(vhd->bat[block_idx]);

        if (bat_entry == VHD_BAT_ENTRY_UNUSED) {
            if (disk->type == VDISK_TYPE_DIFFERENCING && disk->parent) {
                status = vdisk_read(disk->parent, lba, to_read, buf);
                if (VD_IS_ERROR(status))
                    return status;
            } else {
                vd_memzero(buf, to_read * VHD_SECTOR_SIZE);
            }
        } else {
            /* BAT entry is in sectors, skip the bitmap */
            vd_u64 data_offset = (vd_u64)bat_entry * VHD_SECTOR_SIZE
                                 + vhd->bitmap_size
                                 + (vd_u64)sector_in_block * VHD_SECTOR_SIZE;

            status = vd_file_read_at(disk->file, data_offset,
                                     buf, to_read * VHD_SECTOR_SIZE);
            if (VD_IS_ERROR(status))
                return status;
        }

        lba += to_read;
        count -= to_read;
        buf += to_read * VHD_SECTOR_SIZE;
    }

    return VD_SUCCESS;
}

static VD_STATUS vhd_read_sectors(VDisk *disk, vd_u64 lba,
                                  vd_u32 count, void *buffer)
{
    if (disk->type == VDISK_TYPE_FIXED)
        return vhd_read_fixed(disk, lba, count, buffer);

    if (disk->type == VDISK_TYPE_DYNAMIC ||
        disk->type == VDISK_TYPE_DIFFERENCING)
        return vhd_read_dynamic(disk, lba, count, buffer);

    return VD_ERR_UNSUPPORTED;
}

static VD_STATUS vhd_write_sectors(VDisk *disk, vd_u64 lba,
                                   vd_u32 count, const void *buffer)
{
    if (disk->type == VDISK_TYPE_FIXED) {
        vd_u64 offset = lba * disk->sector_size;
        vd_size size = (vd_size)count * disk->sector_size;
        return vd_file_write_at(disk->file, offset, buffer, size);
    }

    /* TODO: CoW write for dynamic/differencing disks */
    return VD_ERR_UNSUPPORTED;
}

static VD_STATUS vhd_flush(VDisk *disk)
{
    EFI_STATUS efi_status;
    efi_status = uefi_call_wrapper(disk->file->Flush, 1, disk->file);
    return EFI_ERROR(efi_status) ? VD_ERR_IO : VD_SUCCESS;
}

static VD_STATUS vhd_close(VDisk *disk)
{
    VhdData *vhd = disk->format_data;

    if (vhd) {
        if (vhd->bat)
            vd_free(vhd->bat);
        vd_free(vhd);
        disk->format_data = VD_NULL;
    }

    return VD_SUCCESS;
}

static VD_STATUS vhd_get_info(VDisk *disk, vd_wchar *buf, vd_size len)
{
    VhdData *vhd = disk->format_data;
    const vd_wchar *type_str;

    switch (disk->type) {
    case VDISK_TYPE_FIXED:       type_str = L"Fixed";       break;
    case VDISK_TYPE_DYNAMIC:     type_str = L"Dynamic";     break;
    case VDISK_TYPE_DIFFERENCING: type_str = L"Differencing"; break;
    default:                     type_str = L"Unknown";     break;
    }

    (void)vhd;
    (void)len;
    SPrint(buf, len * sizeof(vd_wchar),
           L"VHD %s, %lu MB, %lu sectors",
           type_str,
           disk->disk_size / (1024 * 1024),
           disk->total_sectors);

    return VD_SUCCESS;
}

static const VDiskOps vhd_ops = {
    .open           = vhd_open,
    .read_sectors   = vhd_read_sectors,
    .write_sectors  = vhd_write_sectors,
    .flush          = vhd_flush,
    .close          = vhd_close,
    .get_info       = vhd_get_info,
};

const VDiskOps *vdisk_get_vhd_ops(void)
{
    return &vhd_ops;
}
