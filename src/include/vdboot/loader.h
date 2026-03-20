/*
 * loader.h - OS-specific boot loader interface
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_LOADER_H_
#define _VDBOOT_LOADER_H_

#include "types.h"
#include "vdisk.h"
#include "blockio.h"
#include "config.h"

typedef struct {
    const vd_wchar *name;
    VDBootType      type;
    VD_STATUS (*boot)(VDBlockDevice *dev, VDBootEntry *entry);
} VDLoader;

/* Linux loader: locates vmlinuz + initrd, boots via EFI stub */
VD_STATUS vd_loader_linux_boot(VDBlockDevice *dev, VDBootEntry *entry);

/* Windows loader: injects BCD or chains to bootmgfw.efi */
VD_STATUS vd_loader_windows_boot(VDBlockDevice *dev, VDBootEntry *entry);

/* FreeBSD loader: chains to loader.efi */
VD_STATUS vd_loader_freebsd_boot(VDBlockDevice *dev, VDBootEntry *entry);

/* Dispatch to correct loader based on boot type */
VD_STATUS vd_loader_boot(VDBlockDevice *dev, VDBootEntry *entry);

/* Get all registered loaders */
const VDLoader *vd_loader_get_all(vd_u32 *count);

#endif /* _VDBOOT_LOADER_H_ */
