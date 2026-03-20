/*
 * blockio.h - UEFI Block I/O Protocol emulation
 *
 * Wraps a VDisk instance as a standard EFI_BLOCK_IO_PROTOCOL device,
 * allowing OS loaders and file system drivers to access the virtual
 * disk transparently.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_BLOCKIO_H_
#define _VDBOOT_BLOCKIO_H_

#include "types.h"
#include "vdisk.h"

typedef struct {
    EFI_BLOCK_IO        block_io;
    EFI_BLOCK_IO_MEDIA  media;
    EFI_HANDLE          handle;
    VDisk               *disk;
} VDBlockDevice;

VD_STATUS vd_blockio_install(VDisk *disk, VDBlockDevice **out_dev);
VD_STATUS vd_blockio_uninstall(VDBlockDevice *dev);

VD_STATUS vd_diskio_install(VDBlockDevice *blk_dev);
VD_STATUS vd_diskio_uninstall(VDBlockDevice *blk_dev);

#endif /* _VDBOOT_BLOCKIO_H_ */
