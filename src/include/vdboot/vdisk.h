/*
 * vdisk.h - Virtual Disk Abstraction Layer (VAL) interface
 *
 * Core abstraction for all virtual disk formats. Each format driver
 * implements the VDiskOps function table. The VAL handles format
 * detection, snapshot chain traversal, and sector-level I/O routing.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_VDISK_H_
#define _VDBOOT_VDISK_H_

#include "types.h"

typedef struct _VDisk VDisk;

typedef enum {
    VDISK_FORMAT_UNKNOWN = 0,
    VDISK_FORMAT_VHD,
    VDISK_FORMAT_VMDK,
    VDISK_FORMAT_VDI,
    VDISK_FORMAT_QCOW2,
    VDISK_FORMAT_RAW,
    VDISK_FORMAT_MAX
} VDiskFormat;

typedef enum {
    VDISK_TYPE_FIXED = 0,
    VDISK_TYPE_DYNAMIC,
    VDISK_TYPE_DIFFERENCING,
} VDiskType;

typedef enum {
    VDISK_FLAG_READONLY     = (1 << 0),
    VDISK_FLAG_COW          = (1 << 1),
    VDISK_FLAG_COMPRESSED   = (1 << 2),
} VDiskFlags;

/*
 * Operations table - each virtual disk format driver implements these.
 * read_sectors/write_sectors operate in units of sector_size bytes.
 */
typedef struct {
    VD_STATUS (*open)(VDisk *disk, EFI_FILE_PROTOCOL *file);
    VD_STATUS (*read_sectors)(VDisk *disk, vd_u64 lba,
                              vd_u32 count, void *buffer);
    VD_STATUS (*write_sectors)(VDisk *disk, vd_u64 lba,
                               vd_u32 count, const void *buffer);
    VD_STATUS (*flush)(VDisk *disk);
    VD_STATUS (*close)(VDisk *disk);
    VD_STATUS (*get_info)(VDisk *disk, vd_wchar *info_buf, vd_size buf_len);
} VDiskOps;

struct _VDisk {
    VDiskFormat         format;
    VDiskType           type;
    vd_u32              flags;

    vd_u64              total_sectors;
    vd_u32              sector_size;
    vd_u64              disk_size;

    EFI_FILE_PROTOCOL   *file;
    VDisk               *parent;        /* backing disk for differencing */
    vd_u32              chain_depth;

    const VDiskOps      *ops;
    void                *format_data;   /* format-specific private data */
};

/*
 * Public API
 */
VD_STATUS vdisk_open(VDisk **out_disk, EFI_FILE_PROTOCOL *file);
VD_STATUS vdisk_open_path(VDisk **out_disk, EFI_FILE_PROTOCOL *root_dir,
                          const vd_wchar *path);
VD_STATUS vdisk_read(VDisk *disk, vd_u64 lba, vd_u32 count, void *buffer);
VD_STATUS vdisk_write(VDisk *disk, vd_u64 lba, vd_u32 count,
                      const void *buffer);
VD_STATUS vdisk_flush(VDisk *disk);
void      vdisk_close(VDisk *disk);

VDiskFormat vdisk_detect_format(EFI_FILE_PROTOCOL *file);
const vd_wchar *vdisk_format_name(VDiskFormat fmt);

/* Format driver registration */
const VDiskOps *vdisk_get_vhd_ops(void);
const VDiskOps *vdisk_get_vmdk_ops(void);
const VDiskOps *vdisk_get_vdi_ops(void);
const VDiskOps *vdisk_get_qcow2_ops(void);

#endif /* _VDBOOT_VDISK_H_ */
