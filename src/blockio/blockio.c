/*
 * blockio.c - UEFI EFI_BLOCK_IO_PROTOCOL emulation
 *
 * Wraps a VDisk as a standard UEFI block device. This allows OS loaders
 * and UEFI file system drivers to access the virtual disk transparently
 * through InstallMultipleProtocolInterfaces.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

static EFI_GUID gBlockIoGuid = BLOCK_IO_PROTOCOL;

static EFI_STATUS EFIAPI
vd_blkio_reset(EFI_BLOCK_IO *this, BOOLEAN extended_verification)
{
    (void)this;
    (void)extended_verification;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI
vd_blkio_read(EFI_BLOCK_IO *this, UINT32 media_id,
              EFI_LBA lba, UINTN buffer_size, VOID *buffer)
{
    VDBlockDevice *dev = (VDBlockDevice *)this;
    VD_STATUS status;
    vd_u32 count;

    if (!dev || !dev->disk || !buffer)
        return EFI_INVALID_PARAMETER;

    if (media_id != dev->media.MediaId)
        return EFI_MEDIA_CHANGED;

    if (buffer_size == 0)
        return EFI_SUCCESS;

    if (buffer_size % dev->media.BlockSize != 0)
        return EFI_BAD_BUFFER_SIZE;

    count = (vd_u32)(buffer_size / dev->media.BlockSize);

    if (lba + count > dev->disk->total_sectors)
        return EFI_INVALID_PARAMETER;

    status = vdisk_read(dev->disk, lba, count, buffer);

    return VD_IS_ERROR(status) ? EFI_DEVICE_ERROR : EFI_SUCCESS;
}

static EFI_STATUS EFIAPI
vd_blkio_write(EFI_BLOCK_IO *this, UINT32 media_id,
               EFI_LBA lba, UINTN buffer_size, VOID *buffer)
{
    VDBlockDevice *dev = (VDBlockDevice *)this;
    VD_STATUS status;
    vd_u32 count;

    if (!dev || !dev->disk || !buffer)
        return EFI_INVALID_PARAMETER;

    if (media_id != dev->media.MediaId)
        return EFI_MEDIA_CHANGED;

    if (dev->media.ReadOnly)
        return EFI_WRITE_PROTECTED;

    if (buffer_size == 0)
        return EFI_SUCCESS;

    if (buffer_size % dev->media.BlockSize != 0)
        return EFI_BAD_BUFFER_SIZE;

    count = (vd_u32)(buffer_size / dev->media.BlockSize);

    status = vdisk_write(dev->disk, lba, count, buffer);

    return VD_IS_ERROR(status) ? EFI_DEVICE_ERROR : EFI_SUCCESS;
}

static EFI_STATUS EFIAPI
vd_blkio_flush(EFI_BLOCK_IO *this)
{
    VDBlockDevice *dev = (VDBlockDevice *)this;

    if (!dev || !dev->disk)
        return EFI_INVALID_PARAMETER;

    VD_STATUS status = vdisk_flush(dev->disk);

    return VD_IS_ERROR(status) ? EFI_DEVICE_ERROR : EFI_SUCCESS;
}

VD_STATUS vd_blockio_install(VDisk *disk, VDBlockDevice **out_dev)
{
    VDBlockDevice *dev;
    EFI_STATUS efi_status;

    if (!disk || !out_dev)
        return VD_ERR_INVALID_PARAM;

    dev = vd_alloc_zero(sizeof(VDBlockDevice));
    if (!dev)
        return VD_ERR_OUT_OF_MEMORY;

    dev->disk = disk;

    /* Set up media descriptor */
    dev->media.MediaId = 1;
    dev->media.RemovableMedia = FALSE;
    dev->media.MediaPresent = TRUE;
    dev->media.LogicalPartition = FALSE;
    dev->media.ReadOnly = (disk->flags & VDISK_FLAG_READONLY) ? TRUE : FALSE;
    dev->media.WriteCaching = FALSE;
    dev->media.BlockSize = disk->sector_size;
    dev->media.IoAlign = 0;
    dev->media.LastBlock = disk->total_sectors - 1;

    /* Set up Block I/O protocol */
    dev->block_io.Revision = EFI_BLOCK_IO_INTERFACE_REVISION;
    dev->block_io.Media = &dev->media;
    dev->block_io.Reset = vd_blkio_reset;
    dev->block_io.ReadBlocks = vd_blkio_read;
    dev->block_io.WriteBlocks = vd_blkio_write;
    dev->block_io.FlushBlocks = vd_blkio_flush;

    /* Install protocol on a new handle */
    dev->handle = VD_NULL;
    efi_status = uefi_call_wrapper(gBS->InstallMultipleProtocolInterfaces, 4,
                                   &dev->handle,
                                   &gBlockIoGuid, &dev->block_io,
                                   VD_NULL);
    if (EFI_ERROR(efi_status)) {
        vd_free(dev);
        return VD_ERR_PROTOCOL;
    }

    vd_debug(L"Block I/O installed: handle=%p, sectors=%lu, bs=%u",
             dev->handle, disk->total_sectors, disk->sector_size);

    *out_dev = dev;
    return VD_SUCCESS;
}

VD_STATUS vd_blockio_uninstall(VDBlockDevice *dev)
{
    EFI_STATUS efi_status;

    if (!dev)
        return VD_ERR_INVALID_PARAM;

    efi_status = uefi_call_wrapper(gBS->UninstallMultipleProtocolInterfaces, 4,
                                   dev->handle,
                                   &gBlockIoGuid, &dev->block_io,
                                   VD_NULL);
    if (EFI_ERROR(efi_status))
        return VD_ERR_PROTOCOL;

    vd_free(dev);
    return VD_SUCCESS;
}
