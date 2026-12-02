/*
 * fat32.c - Minimal FAT32 file system reader
 *
 * Provides enough FAT32 support to locate kernel/initrd/loader files
 * within a virtual disk's EFI System Partition.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define FAT32_SIGNATURE     0xAA55
#define FAT32_ENTRY_MASK    0x0FFFFFFF
#define FAT32_EOC           0x0FFFFFF8
#define FAT32_DIR_ENTRY_SIZE 32

typedef struct VD_PACKED {
    vd_u8   jmp_boot[3];
    vd_char oem_name[8];
    vd_u16  bytes_per_sector;
    vd_u8   sectors_per_cluster;
    vd_u16  reserved_sectors;
    vd_u8   num_fats;
    vd_u16  root_entry_count;
    vd_u16  total_sectors_16;
    vd_u8   media_type;
    vd_u16  fat_size_16;
    vd_u16  sectors_per_track;
    vd_u16  num_heads;
    vd_u32  hidden_sectors;
    vd_u32  total_sectors_32;

    /* FAT32 extended BPB */
    vd_u32  fat_size_32;
    vd_u16  ext_flags;
    vd_u16  fs_version;
    vd_u32  root_cluster;
    vd_u16  fs_info;
    vd_u16  backup_boot_sector;
    vd_u8   reserved[12];
    vd_u8   drive_number;
    vd_u8   reserved1;
    vd_u8   boot_sig;
    vd_u32  volume_id;
    vd_char volume_label[11];
    vd_char fs_type[8];
} Fat32Bpb;

typedef struct VD_PACKED {
    vd_char name[11];
    vd_u8   attr;
    vd_u8   nt_res;
    vd_u8   crt_time_tenth;
    vd_u16  crt_time;
    vd_u16  crt_date;
    vd_u16  last_access_date;
    vd_u16  first_cluster_hi;
    vd_u16  wrt_time;
    vd_u16  wrt_date;
    vd_u16  first_cluster_lo;
    vd_u32  file_size;
} Fat32DirEntry;

typedef struct {
    VDBlockDevice   *blk_dev;
    Fat32Bpb        bpb;
    vd_u32          fat_start_lba;
    vd_u32          data_start_lba;
    vd_u32          sectors_per_cluster;
    vd_u32          cluster_size;
    vd_u32          root_cluster;
} Fat32Context;

static vd_u32 fat32_cluster_to_lba(Fat32Context *ctx, vd_u32 cluster)
{
    return ctx->data_start_lba +
           (cluster - 2) * ctx->sectors_per_cluster;
}

static VD_STATUS fat32_read_cluster(Fat32Context *ctx, vd_u32 cluster,
                                    void *buffer)
{
    vd_u32 lba = fat32_cluster_to_lba(ctx, cluster);
    return vdisk_read(ctx->blk_dev->disk, lba,
                      ctx->sectors_per_cluster, buffer);
}

static VD_STATUS fat32_next_cluster(Fat32Context *ctx, vd_u32 cluster,
                                    vd_u32 *next)
{
    vd_u32      fat_entry;
    vd_u64      fat_offset;
    VD_STATUS   status;

    fat_offset = (vd_u64)ctx->fat_start_lba * VD_SECTOR_SIZE
                 + (vd_u64)cluster * sizeof(vd_u32);

    status = vd_file_read_at(ctx->blk_dev->disk->file, fat_offset,
                             &fat_entry, sizeof(fat_entry));
    if (VD_IS_ERROR(status))
        return status;

    fat_entry = vd_le32(fat_entry) & FAT32_ENTRY_MASK;

    if (fat_entry >= FAT32_EOC) {
        *next = 0;
        return VD_SUCCESS;
    }

    *next = fat_entry;
    return VD_SUCCESS;
}

VD_STATUS vd_fat32_init(Fat32Context *ctx, VDBlockDevice *blk_dev,
                        vd_u64 partition_lba)
{
    VD_STATUS status;
    vd_u32 fat_size;
    vd_u8 sector[VD_SECTOR_SIZE];

    ctx->blk_dev = blk_dev;

    if (blk_dev->disk->sector_size != sizeof(sector))
        return VD_ERR_UNSUPPORTED;

    status = vdisk_read(blk_dev->disk, partition_lba, 1, sector);
    if (VD_IS_ERROR(status))
        return status;

    vd_u16 sig = sector[510] | ((vd_u16)sector[511] << 8);
    if (sig != FAT32_SIGNATURE)
        return VD_ERR_FORMAT;

    vd_memcpy(&ctx->bpb, sector, sizeof(ctx->bpb));
    ctx->sectors_per_cluster = ctx->bpb.sectors_per_cluster;
    ctx->cluster_size = ctx->sectors_per_cluster * vd_le16(ctx->bpb.bytes_per_sector);

    fat_size = vd_le32(ctx->bpb.fat_size_32);
    if (fat_size == 0)
        fat_size = vd_le16(ctx->bpb.fat_size_16);

    ctx->fat_start_lba = (vd_u32)partition_lba +
                         vd_le16(ctx->bpb.reserved_sectors);
    ctx->data_start_lba = ctx->fat_start_lba +
                          ctx->bpb.num_fats * fat_size;
    ctx->root_cluster = vd_le32(ctx->bpb.root_cluster);

    return VD_SUCCESS;
}

VD_STATUS vd_fat32_read_file(Fat32Context *ctx, vd_u32 start_cluster,
                             void *buffer, vd_u32 file_size)
{
    vd_u8       *buf = buffer;
    vd_u32      cluster = start_cluster;
    vd_u32      remaining = file_size;
    vd_u8       *cluster_buf;
    VD_STATUS   status;

    cluster_buf = vd_alloc(ctx->cluster_size);
    if (!cluster_buf)
        return VD_ERR_OUT_OF_MEMORY;

    while (cluster != 0 && remaining > 0) {
        status = fat32_read_cluster(ctx, cluster, cluster_buf);
        if (VD_IS_ERROR(status)) {
            vd_free(cluster_buf);
            return status;
        }

        vd_u32 to_copy = VD_MIN(remaining, ctx->cluster_size);
        vd_memcpy(buf, cluster_buf, to_copy);

        buf += to_copy;
        remaining -= to_copy;

        status = fat32_next_cluster(ctx, cluster, &cluster);
        if (VD_IS_ERROR(status)) {
            vd_free(cluster_buf);
            return status;
        }
    }

    vd_free(cluster_buf);
    return VD_SUCCESS;
}
