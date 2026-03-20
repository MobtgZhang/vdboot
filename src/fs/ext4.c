/*
 * ext4.c - Minimal ext4 file system reader (read-only)
 *
 * Provides enough ext4 support to locate Linux kernel and initrd
 * within a virtual disk. Handles basic extents-based file reading.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define EXT4_SUPER_MAGIC    0xEF53
#define EXT4_SUPERBLOCK_OFF 1024
#define EXT4_ROOT_INO       2

#define EXT4_FT_REG_FILE    1
#define EXT4_FT_DIR         2

#define EXT4_EXTENT_MAGIC   0xF30A

typedef struct VD_PACKED {
    vd_u32  s_inodes_count;
    vd_u32  s_blocks_count_lo;
    vd_u32  s_r_blocks_count_lo;
    vd_u32  s_free_blocks_count_lo;
    vd_u32  s_free_inodes_count;
    vd_u32  s_first_data_block;
    vd_u32  s_log_block_size;
    vd_u32  s_log_cluster_size;
    vd_u32  s_blocks_per_group;
    vd_u32  s_clusters_per_group;
    vd_u32  s_inodes_per_group;
    vd_u32  s_mtime;
    vd_u32  s_wtime;
    vd_u16  s_mnt_count;
    vd_u16  s_max_mnt_count;
    vd_u16  s_magic;
    vd_u16  s_state;
    vd_u16  s_errors;
    vd_u16  s_minor_rev_level;
    vd_u32  s_lastcheck;
    vd_u32  s_checkinterval;
    vd_u32  s_creator_os;
    vd_u32  s_rev_level;
    vd_u16  s_def_resuid;
    vd_u16  s_def_resgid;

    /* EXT4_DYNAMIC_REV fields */
    vd_u32  s_first_ino;
    vd_u16  s_inode_size;
    vd_u16  s_block_group_nr;
    vd_u32  s_feature_compat;
    vd_u32  s_feature_incompat;
    vd_u32  s_feature_ro_compat;
    vd_u8   s_uuid[16];
    vd_char s_volume_name[16];
    vd_u8   s_pad[820];    /* remaining superblock fields */
} Ext4Superblock;

typedef struct VD_PACKED {
    vd_u32  bg_block_bitmap_lo;
    vd_u32  bg_inode_bitmap_lo;
    vd_u32  bg_inode_table_lo;
    vd_u16  bg_free_blocks_count_lo;
    vd_u16  bg_free_inodes_count_lo;
    vd_u16  bg_used_dirs_count_lo;
    vd_u16  bg_flags;
    vd_u32  bg_exclude_bitmap_lo;
    vd_u16  bg_block_bitmap_csum_lo;
    vd_u16  bg_inode_bitmap_csum_lo;
    vd_u16  bg_itable_unused_lo;
    vd_u16  bg_checksum;

    /* 64-bit extensions */
    vd_u32  bg_block_bitmap_hi;
    vd_u32  bg_inode_bitmap_hi;
    vd_u32  bg_inode_table_hi;
    vd_u16  bg_free_blocks_count_hi;
    vd_u16  bg_free_inodes_count_hi;
    vd_u16  bg_used_dirs_count_hi;
    vd_u16  bg_itable_unused_hi;
    vd_u32  bg_exclude_bitmap_hi;
    vd_u16  bg_block_bitmap_csum_hi;
    vd_u16  bg_inode_bitmap_csum_hi;
    vd_u32  bg_reserved;
} Ext4GroupDesc;

typedef struct VD_PACKED {
    vd_u16  i_mode;
    vd_u16  i_uid;
    vd_u32  i_size_lo;
    vd_u32  i_atime;
    vd_u32  i_ctime;
    vd_u32  i_mtime;
    vd_u32  i_dtime;
    vd_u16  i_gid;
    vd_u16  i_links_count;
    vd_u32  i_blocks_lo;
    vd_u32  i_flags;
    vd_u32  i_osd1;
    vd_u8   i_block[60];   /* extent tree or block pointers */
    vd_u32  i_generation;
    vd_u32  i_file_acl_lo;
    vd_u32  i_size_high;
    vd_u32  i_obso_faddr;
    vd_u8   i_osd2[12];
    vd_u16  i_extra_isize;
    vd_u16  i_checksum_hi;
    vd_u32  i_ctime_extra;
    vd_u32  i_mtime_extra;
    vd_u32  i_atime_extra;
    vd_u32  i_crtime;
    vd_u32  i_crtime_extra;
    vd_u32  i_version_hi;
    vd_u32  i_projid;
} Ext4Inode;

typedef struct VD_PACKED {
    vd_u16  eh_magic;
    vd_u16  eh_entries;
    vd_u16  eh_max;
    vd_u16  eh_depth;
    vd_u32  eh_generation;
} Ext4ExtentHeader;

typedef struct VD_PACKED {
    vd_u32  ee_block;
    vd_u16  ee_len;
    vd_u16  ee_start_hi;
    vd_u32  ee_start_lo;
} Ext4Extent;

typedef struct {
    VDBlockDevice   *blk_dev;
    Ext4Superblock  sb;
    vd_u32          block_size;
    vd_u32          inode_size;
    vd_u32          inodes_per_group;
    vd_u64          partition_lba;
} Ext4Context;

static VD_STATUS ext4_read_block(Ext4Context *ctx, vd_u64 block_no,
                                 void *buffer)
{
    vd_u64 lba = ctx->partition_lba +
                 block_no * (ctx->block_size / VD_SECTOR_SIZE);
    vd_u32 sectors = ctx->block_size / VD_SECTOR_SIZE;

    return vdisk_read(ctx->blk_dev->disk, lba, sectors, buffer);
}

VD_STATUS vd_ext4_init(Ext4Context *ctx, VDBlockDevice *blk_dev,
                       vd_u64 partition_lba)
{
    VD_STATUS status;
    vd_u8 sb_buf[1024];

    ctx->blk_dev = blk_dev;
    ctx->partition_lba = partition_lba;

    /* Superblock is at byte offset 1024 */
    vd_u64 sb_lba = partition_lba + EXT4_SUPERBLOCK_OFF / VD_SECTOR_SIZE;
    status = vdisk_read(blk_dev->disk, sb_lba, 2, sb_buf);
    if (VD_IS_ERROR(status))
        return status;

    vd_memcpy(&ctx->sb, sb_buf, sizeof(Ext4Superblock));

    if (vd_le16(ctx->sb.s_magic) != EXT4_SUPER_MAGIC)
        return VD_ERR_FORMAT;

    ctx->block_size = 1024U << vd_le32(ctx->sb.s_log_block_size);
    ctx->inode_size = vd_le16(ctx->sb.s_inode_size);
    ctx->inodes_per_group = vd_le32(ctx->sb.s_inodes_per_group);

    return VD_SUCCESS;
}

VD_STATUS vd_ext4_read_inode(Ext4Context *ctx, vd_u32 inode_no,
                             Ext4Inode *inode)
{
    vd_u32      group = (inode_no - 1) / ctx->inodes_per_group;
    vd_u32      index = (inode_no - 1) % ctx->inodes_per_group;
    vd_u8       *gd_buf;
    VD_STATUS   status;
    Ext4GroupDesc gd;

    /* Read group descriptor */
    vd_u64 gd_block = (ctx->block_size == 1024) ? 2 : 1;
    gd_buf = vd_alloc(ctx->block_size);
    if (!gd_buf)
        return VD_ERR_OUT_OF_MEMORY;

    vd_u64 gd_disk_block = gd_block + (group * sizeof(Ext4GroupDesc)) / ctx->block_size;
    status = ext4_read_block(ctx, gd_disk_block, gd_buf);
    if (VD_IS_ERROR(status)) {
        vd_free(gd_buf);
        return status;
    }

    vd_u32 gd_off = (group * sizeof(Ext4GroupDesc)) % ctx->block_size;
    vd_memcpy(&gd, gd_buf + gd_off, sizeof(Ext4GroupDesc));
    vd_free(gd_buf);

    /* Read inode from inode table */
    vd_u64 inode_table = vd_le32(gd.bg_inode_table_lo);
    vd_u64 inode_offset = (vd_u64)index * ctx->inode_size;
    vd_u64 inode_block = inode_table + inode_offset / ctx->block_size;

    vd_u8 *block_buf = vd_alloc(ctx->block_size);
    if (!block_buf)
        return VD_ERR_OUT_OF_MEMORY;

    status = ext4_read_block(ctx, inode_block, block_buf);
    if (VD_IS_ERROR(status)) {
        vd_free(block_buf);
        return status;
    }

    vd_u32 off_in_block = (vd_u32)(inode_offset % ctx->block_size);
    vd_memcpy(inode, block_buf + off_in_block, sizeof(Ext4Inode));
    vd_free(block_buf);

    return VD_SUCCESS;
}
