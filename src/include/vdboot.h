/*
 * vdboot.h - Main header for Virtual Disk Boot Loader
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_H_
#define _VDBOOT_H_

#include <efi.h>
#include <efilib.h>

#include "vdboot/arch.h"
#include "vdboot/types.h"
#include "vdboot/error.h"
#include "vdboot/vdisk.h"
#include "vdboot/blockio.h"
#include "vdboot/config.h"
#include "vdboot/loader.h"
#include "vdboot/util.h"
#include "vdboot/print.h"
#include "vdboot/menu.h"

#define VDBOOT_VERSION_MAJOR    0
#define VDBOOT_VERSION_MINOR    1
#define VDBOOT_VERSION_PATCH    0
#define VDBOOT_VERSION_STRING   L"0.1.0"

extern EFI_HANDLE               gImageHandle;
extern EFI_SYSTEM_TABLE         *gST;
extern EFI_BOOT_SERVICES        *gBS;
extern EFI_RUNTIME_SERVICES     *gRT;

VD_STATUS vdboot_init(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *systab);
VD_STATUS vdboot_run(void);
void      vdboot_shutdown(void);

#endif /* _VDBOOT_H_ */
