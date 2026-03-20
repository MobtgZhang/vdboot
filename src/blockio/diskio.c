/*
 * diskio.c - EFI_DISK_IO_PROTOCOL emulation (optional)
 *
 * Provides byte-level I/O on top of Block I/O, needed by some
 * UEFI file system drivers that don't want to deal with sector alignment.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

typedef struct {
    EFI_DISK_IO     disk_io;
    VDBlockDevice   *blk_dev;
    EFI_HANDLE      handle;
} VDDiskIoDevice;

static EFI_GUID gDiskIoGuid = DISK_IO_PROTOCOL;

static EFI_STATUS EFIAPI
vd_diskio_read(EFI_DISK_IO *this, UINT32 media_id,
               UINT64 offset, UINTN buffer_size, VOID *buffer)
{
    VDDiskIoDevice  *dev = (VDDiskIoDevice *)this;
    VDBlockDevice   *blk = dev->blk_dev;
    vd_u32          block_size = blk->media.BlockSize;
    vd_u8           *buf = buffer;
    vd_u8           *tmp = VD_NULL;
    EFI_STATUS      status;
    UINTN           done = 0;

    if (media_id != blk->media.MediaId)
        return EFI_MEDIA_CHANGED;

    if (buffer_size == 0)
        return EFI_SUCCESS;

    tmp = vd_alloc(block_size);
    if (!tmp)
        return EFI_OUT_OF_RESOURCES;

    while (done < buffer_size) {
        EFI_LBA lba = offset / block_size;
        UINTN   off_in_block = (UINTN)(offset % block_size);
        UINTN   to_copy = block_size - off_in_block;

        if (to_copy > buffer_size - done)
            to_copy = buffer_size - done;

        if (off_in_block == 0 && to_copy == block_size) {
            status = uefi_call_wrapper(blk->block_io.ReadBlocks, 5,
                                       &blk->block_io, media_id,
                                       lba, block_size, buf);
        } else {
            status = uefi_call_wrapper(blk->block_io.ReadBlocks, 5,
                                       &blk->block_io, media_id,
                                       lba, block_size, tmp);
            if (!EFI_ERROR(status))
                vd_memcpy(buf, tmp + off_in_block, to_copy);
        }

        if (EFI_ERROR(status)) {
            vd_free(tmp);
            return status;
        }

        offset += to_copy;
        buf += to_copy;
        done += to_copy;
    }

    vd_free(tmp);
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI
vd_diskio_write(EFI_DISK_IO *this, UINT32 media_id,
                UINT64 offset, UINTN buffer_size, VOID *buffer)
{
    VDDiskIoDevice  *dev = (VDDiskIoDevice *)this;
    VDBlockDevice   *blk = dev->blk_dev;
    vd_u32          block_size = blk->media.BlockSize;
    vd_u8           *buf = buffer;
    vd_u8           *tmp = VD_NULL;
    EFI_STATUS      status;
    UINTN           done = 0;

    if (media_id != blk->media.MediaId)
        return EFI_MEDIA_CHANGED;

    if (blk->media.ReadOnly)
        return EFI_WRITE_PROTECTED;

    if (buffer_size == 0)
        return EFI_SUCCESS;

    tmp = vd_alloc(block_size);
    if (!tmp)
        return EFI_OUT_OF_RESOURCES;

    while (done < buffer_size) {
        EFI_LBA lba = offset / block_size;
        UINTN   off_in_block = (UINTN)(offset % block_size);
        UINTN   to_copy = block_size - off_in_block;

        if (to_copy > buffer_size - done)
            to_copy = buffer_size - done;

        if (off_in_block == 0 && to_copy == block_size) {
            status = uefi_call_wrapper(blk->block_io.WriteBlocks, 5,
                                       &blk->block_io, media_id,
                                       lba, block_size, buf);
        } else {
            status = uefi_call_wrapper(blk->block_io.ReadBlocks, 5,
                                       &blk->block_io, media_id,
                                       lba, block_size, tmp);
            if (!EFI_ERROR(status)) {
                vd_memcpy(tmp + off_in_block, buf, to_copy);
                status = uefi_call_wrapper(blk->block_io.WriteBlocks, 5,
                                           &blk->block_io, media_id,
                                           lba, block_size, tmp);
            }
        }

        if (EFI_ERROR(status)) {
            vd_free(tmp);
            return status;
        }

        offset += to_copy;
        buf += to_copy;
        done += to_copy;
    }

    vd_free(tmp);
    return EFI_SUCCESS;
}

VD_STATUS vd_diskio_install(VDBlockDevice *blk_dev)
{
    VDDiskIoDevice  *dev;
    EFI_STATUS      efi_status;

    dev = vd_alloc_zero(sizeof(VDDiskIoDevice));
    if (!dev)
        return VD_ERR_OUT_OF_MEMORY;

    dev->blk_dev = blk_dev;
    dev->disk_io.Revision = EFI_DISK_IO_INTERFACE_REVISION;
    dev->disk_io.ReadDisk = vd_diskio_read;
    dev->disk_io.WriteDisk = vd_diskio_write;

    efi_status = uefi_call_wrapper(gBS->InstallMultipleProtocolInterfaces, 4,
                                   &blk_dev->handle,
                                   &gDiskIoGuid, &dev->disk_io,
                                   VD_NULL);
    if (EFI_ERROR(efi_status)) {
        vd_free(dev);
        return VD_ERR_PROTOCOL;
    }

    return VD_SUCCESS;
}

VD_STATUS vd_diskio_uninstall(VDBlockDevice *blk_dev)
{
    (void)blk_dev;
    /* TODO: track and free DiskIo device */
    return VD_SUCCESS;
}
