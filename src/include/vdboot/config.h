/*
 * config.h - INI-style configuration parser
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_CONFIG_H_
#define _VDBOOT_CONFIG_H_

#include "types.h"

#define VD_CONFIG_MAX_ENTRIES    32
#define VD_CONFIG_MAX_KEY_LEN   64
#define VD_CONFIG_MAX_VAL_LEN   256

typedef enum {
    VD_BOOT_TYPE_LINUX = 0,
    VD_BOOT_TYPE_WINDOWS,
    VD_BOOT_TYPE_FREEBSD,
    VD_BOOT_TYPE_UNKNOWN
} VDBootType;

typedef struct {
    vd_wchar    name[VD_CONFIG_MAX_KEY_LEN];
    VDBootType  type;
    vd_wchar    disk_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    kernel_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    initrd_path[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    cmdline[VD_CONFIG_MAX_VAL_LEN];
    vd_wchar    loader_path[VD_CONFIG_MAX_VAL_LEN];
} VDBootEntry;

typedef struct {
    vd_u32      timeout;
    vd_wchar    default_entry[VD_CONFIG_MAX_KEY_LEN];
    vd_u32      entry_count;
    VDBootEntry entries[VD_CONFIG_MAX_ENTRIES];
} VDConfig;

VD_STATUS vd_config_load(VDConfig *config, EFI_FILE_PROTOCOL *root_dir,
                         const vd_wchar *path);
VD_STATUS vd_config_parse(VDConfig *config, const vd_char *data,
                          vd_size data_len);
VD_STATUS vd_config_parse_cfg(VDConfig *config, const vd_char *data,
                              vd_size data_len);
VDBootEntry *vd_config_find_entry(VDConfig *config, const vd_wchar *name);
VDBootEntry *vd_config_get_default(VDConfig *config);

#endif /* _VDBOOT_CONFIG_H_ */
