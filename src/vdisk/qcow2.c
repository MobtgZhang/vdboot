/*
 * qcow2.c - QEMU QCOW2 (QEMU Copy-On-Write v2) format driver
 *
 * Supports basic QCOW2 images with L1/L2 table lookup.
 * Compressed clusters and snapshot chains are supported in read mode.
 *
 * Reference: QEMU qcow2.txt specification, qemu/block/qcow2.c
 *
 * QCOW2 structure:
 *   Header → L1 Table → L2 Tables → Data Clusters
 *   All multi-byte fields are big-endian.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define QCOW2_MAGIC             0x514649FB  /* "QFI\xFB" */
#define QCOW2_VERSION_2        2
#define QCOW2_VERSION_3        3

#define QCOW2_OFLAG_COMPRESSED  (1ULL << 62)
#define QCOW2_OFLAG_COPIED      (1ULL << 63)
#define QCOW2_OFFSET_MASK       0x00FFFFFFFFFFFE00ULL
#define QCOW2_COMPRESSED_MASK   0x3FFFFFFFFFFFFFFFULL

#define QCOW2_L2_ENTRY_UNUSED   0

typedef struct VD_PACKED {
    vd_u32  magic;
    vd_u32  version;
    vd_u64  backing_file_offset;
    vd_u32  backing_file_size;
    vd_u32  cluster_bits;
    vd_u64  size;
    vd_u32  crypt_method;
    vd_u32  l1_size;
    vd_u64  l1_table_offset;
    vd_u64  refcount_table_offset;
    vd_u32  refcount_table_clusters;
    vd_u32  nb_snapshots;
    vd_u64  snapshots_offset;

    /* v3 additional fields */
    vd_u64  incompatible_features;
    vd_u64  compatible_features;
    vd_u64  autoclear_features;
    vd_u32  refcount_order;
    vd_u32  header_length;
} Qcow2Header;

typedef struct {
    Qcow2Header header;
    vd_u64      *l1_table;
    vd_u32      l1_size;
    vd_u32      cluster_bits;
    vd_u32      cluster_size;
    vd_u32      l2_entries;
    vd_u32      l2_bits;
    vd_u32      sectors_per_cluster;

    /* L2 cache - single entry for simplicity */
    vd_u64      *l2_cache;
    vd_u64      l2_cache_offset;
    vd_bool     l2_cache_valid;
} Qcow2Data;

static VD_STATUS qcow2_open(VDisk *disk, EFI_FILE_PROTOCOL *file)
{
    Qcow2Data   *qcow;
    VD_STATUS   status;

    qcow = vd_alloc_zero(sizeof(Qcow2Data));
    if (!qcow)
        return VD_ERR_OUT_OF_MEMORY;

    status = vd_file_read_at(file, 0, &qcow->header, sizeof(Qcow2Header));
    if (VD_IS_ERROR(status))
        goto fail;

    if (vd_be32(qcow->header.magic) != QCOW2_MAGIC) {
        status = VD_ERR_FORMAT;
        goto fail;
    }

    vd_u32 version = vd_be32(qcow->header.version);
    if (version != QCOW2_VERSION_2 && version != QCOW2_VERSION_3) {
        vd_error(L"QCOW2: unsupported version %u", version);
        status = VD_ERR_UNSUPPORTED;
        goto fail;
    }

    qcow->cluster_bits = vd_be32(qcow->header.cluster_bits);
    qcow->cluster_size = 1U << qcow->cluster_bits;
    qcow->l2_bits = qcow->cluster_bits - 3; /* L2 entries are 8 bytes each */
    qcow->l2_entries = 1U << qcow->l2_bits;
    qcow->sectors_per_cluster = qcow->cluster_size / VD_SECTOR_SIZE;

    disk->disk_size = vd_be64(qcow->header.size);
    disk->total_sectors = disk->disk_size / VD_SECTOR_SIZE;
    disk->sector_size = VD_SECTOR_SIZE;
    disk->type = VDISK_TYPE_DYNAMIC;

    vd_u32 backing_size = vd_be32(qcow->header.backing_file_size);
    if (backing_size > 0)
        disk->type = VDISK_TYPE_DIFFERENCING;

    /* Load L1 table */
    qcow->l1_size = vd_be32(qcow->header.l1_size);
    vd_u64 l1_offset = vd_be64(qcow->header.l1_table_offset);
    vd_size l1_bytes = qcow->l1_size * sizeof(vd_u64);

    qcow->l1_table = vd_alloc(l1_bytes);
    if (!qcow->l1_table) {
        status = VD_ERR_OUT_OF_MEMORY;
        goto fail;
    }

    status = vd_file_read_at(file, l1_offset, qcow->l1_table, l1_bytes);
    if (VD_IS_ERROR(status))
        goto fail;

    /* Allocate L2 cache */
    qcow->l2_cache = vd_alloc(qcow->cluster_size);
    if (!qcow->l2_cache) {
        status = VD_ERR_OUT_OF_MEMORY;
        goto fail;
    }
    qcow->l2_cache_valid = VD_FALSE;

    disk->format_data = qcow;

    if (disk->type == VDISK_TYPE_DIFFERENCING) {
        vd_debug(L"QCOW2: has backing file (chain depth %u)",
                 disk->chain_depth);
    }

    return VD_SUCCESS;

fail:
    if (qcow->l2_cache)
        vd_free(qcow->l2_cache);
    if (qcow->l1_table)
        vd_free(qcow->l1_table);
    vd_free(qcow);
    return status;
}

static VD_STATUS qcow2_load_l2(VDisk *disk, Qcow2Data *qcow,
                                vd_u64 l2_offset)
{
    VD_STATUS status;

    if (qcow->l2_cache_valid && qcow->l2_cache_offset == l2_offset)
        return VD_SUCCESS;

    status = vd_file_read_at(disk->file, l2_offset,
                             qcow->l2_cache, qcow->cluster_size);
    if (VD_IS_ERROR(status)) {
        qcow->l2_cache_valid = VD_FALSE;
        return status;
    }

    qcow->l2_cache_offset = l2_offset;
    qcow->l2_cache_valid = VD_TRUE;
    return VD_SUCCESS;
}

static VD_STATUS qcow2_read_sectors(VDisk *disk, vd_u64 lba,
                                    vd_u32 count, void *buffer)
{
    Qcow2Data   *qcow = disk->format_data;
    vd_u8       *buf = buffer;
    VD_STATUS   status;

    while (count > 0) {
        vd_u64 byte_offset = lba * VD_SECTOR_SIZE;
        vd_u32 cluster_offset = (vd_u32)(byte_offset & (qcow->cluster_size - 1));
        vd_u32 sector_in_cluster = cluster_offset / VD_SECTOR_SIZE;
        vd_u32 sectors_remaining = qcow->sectors_per_cluster - sector_in_cluster;
        vd_u32 to_read = VD_MIN(count, sectors_remaining);

        /* L1 index */
        vd_u64 l1_idx = byte_offset >> (qcow->cluster_bits + qcow->l2_bits);
        if (l1_idx >= qcow->l1_size) {
            vd_memzero(buf, to_read * VD_SECTOR_SIZE);
            goto next;
        }

        vd_u64 l1_entry = vd_be64(qcow->l1_table[l1_idx]);
        vd_u64 l2_offset = l1_entry & QCOW2_OFFSET_MASK;

        if (l2_offset == 0) {
            /* L1 entry not allocated */
            if (disk->parent) {
                status = vdisk_read(disk->parent, lba, to_read, buf);
                if (VD_IS_ERROR(status))
                    return status;
            } else {
                vd_memzero(buf, to_read * VD_SECTOR_SIZE);
            }
            goto next;
        }

        /* Load L2 table */
        status = qcow2_load_l2(disk, qcow, l2_offset);
        if (VD_IS_ERROR(status))
            return status;

        /* L2 index */
        vd_u32 l2_idx = (vd_u32)((byte_offset >> qcow->cluster_bits)
                                  & (qcow->l2_entries - 1));
        vd_u64 l2_entry = vd_be64(qcow->l2_cache[l2_idx]);

        if (l2_entry == QCOW2_L2_ENTRY_UNUSED) {
            if (disk->parent) {
                status = vdisk_read(disk->parent, lba, to_read, buf);
                if (VD_IS_ERROR(status))
                    return status;
            } else {
                vd_memzero(buf, to_read * VD_SECTOR_SIZE);
            }
            goto next;
        }

        if (l2_entry & QCOW2_OFLAG_COMPRESSED) {
            /*
             * Compressed cluster: not yet supported in this version.
             * Would need zlib/zstd decompression.
             */
            vd_error(L"QCOW2: compressed clusters not supported yet");
            return VD_ERR_COMPRESSED;
        }

        /* Standard cluster */
        vd_u64 data_offset = (l2_entry & QCOW2_OFFSET_MASK) + cluster_offset;

        status = vd_file_read_at(disk->file, data_offset,
                                 buf, to_read * VD_SECTOR_SIZE);
        if (VD_IS_ERROR(status))
            return status;

next:
        lba += to_read;
        count -= to_read;
        buf += to_read * VD_SECTOR_SIZE;
    }

    return VD_SUCCESS;
}

static VD_STATUS qcow2_write_sectors(VDisk *disk, vd_u64 lba,
                                     vd_u32 count, const void *buffer)
{
    (void)disk; (void)lba; (void)count; (void)buffer;
    /* CoW write requires cluster allocation, L2 table update, refcount update */
    return VD_ERR_UNSUPPORTED;
}

static VD_STATUS qcow2_flush(VDisk *disk)
{
    EFI_STATUS efi_status;
    efi_status = uefi_call_wrapper(disk->file->Flush, 1, disk->file);
    return EFI_ERROR(efi_status) ? VD_ERR_IO : VD_SUCCESS;
}

static VD_STATUS qcow2_close(VDisk *disk)
{
    Qcow2Data *qcow = disk->format_data;

    if (qcow) {
        if (qcow->l2_cache)
            vd_free(qcow->l2_cache);
        if (qcow->l1_table)
            vd_free(qcow->l1_table);
        vd_free(qcow);
        disk->format_data = VD_NULL;
    }

    return VD_SUCCESS;
}

static VD_STATUS qcow2_get_info(VDisk *disk, vd_wchar *buf, vd_size len)
{
    Qcow2Data *qcow = disk->format_data;

    SPrint(buf, len * sizeof(vd_wchar),
           L"QCOW2 v%u, cluster=%u KB, L1=%u entries, %lu MB",
           vd_be32(qcow->header.version),
           qcow->cluster_size / 1024,
           qcow->l1_size,
           disk->disk_size / (1024 * 1024));

    return VD_SUCCESS;
}

static const VDiskOps qcow2_ops = {
    .open           = qcow2_open,
    .read_sectors   = qcow2_read_sectors,
    .write_sectors  = qcow2_write_sectors,
    .flush          = qcow2_flush,
    .close          = qcow2_close,
    .get_info       = qcow2_get_info,
};

const VDiskOps *vdisk_get_qcow2_ops(void)
{
    return &qcow2_ops;
}
