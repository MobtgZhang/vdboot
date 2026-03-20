/*
 * config.c - INI-style configuration file parser
 *
 * Parses vdboot.ini to extract boot entries and global settings.
 *
 * Format:
 *   [general]
 *   timeout = 5
 *   default = linux-qcow2
 *
 *   [entry:linux-qcow2]
 *   type = linux
 *   disk = /images/ubuntu.qcow2
 *   kernel = /boot/vmlinuz
 *   initrd = /boot/initrd.img
 *   cmdline = root=/dev/sda1 ro quiet
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define MAX_LINE_LEN    512

static void skip_whitespace(const vd_char **p)
{
    while (**p == ' ' || **p == '\t')
        (*p)++;
}

static void trim_trailing(vd_char *s)
{
    vd_size len = vd_strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
           s[len - 1] == '\r' || s[len - 1] == '\n')) {
        s[--len] = '\0';
    }
}

static VDBootType parse_boot_type(const vd_char *s)
{
    if (vd_strcmp(s, VD_S("linux")) == 0)   return VD_BOOT_TYPE_LINUX;
    if (vd_strcmp(s, VD_S("windows")) == 0) return VD_BOOT_TYPE_WINDOWS;
    if (vd_strcmp(s, VD_S("freebsd")) == 0) return VD_BOOT_TYPE_FREEBSD;
    return VD_BOOT_TYPE_UNKNOWN;
}

static void set_wide_value(vd_wchar *dst, const vd_char *src, vd_size max_len)
{
    vd_ascii_to_wide(dst, src, max_len);
}

typedef enum {
    SECTION_NONE,
    SECTION_GENERAL,
    SECTION_ENTRY,
} SectionType;

VD_STATUS vd_config_parse(VDConfig *config, const vd_char *data,
                          vd_size data_len)
{
    const vd_char   *p = data;
    const vd_char   *end = data + data_len;
    vd_char         line[MAX_LINE_LEN];
    SectionType     section = SECTION_NONE;
    VDBootEntry     *cur_entry = VD_NULL;

    vd_memzero(config, sizeof(VDConfig));
    config->timeout = 5;

    while (p < end) {
        /* Read a line */
        vd_size i = 0;
        while (p < end && *p != '\n' && i < MAX_LINE_LEN - 1) {
            line[i++] = *p++;
        }
        line[i] = '\0';
        if (p < end && *p == '\n')
            p++;

        trim_trailing(line);

        const vd_char *lp = line;
        skip_whitespace(&lp);

        if (*lp == '\0' || *lp == '#' || *lp == ';')
            continue;

        /* Section header */
        if (*lp == '[') {
            lp++;
            vd_char section_name[MAX_LINE_LEN];
            vd_size si = 0;

            while (*lp && *lp != ']' && si < MAX_LINE_LEN - 1)
                section_name[si++] = *lp++;
            section_name[si] = '\0';

            if (vd_strcmp(section_name, VD_S("general")) == 0) {
                section = SECTION_GENERAL;
                cur_entry = VD_NULL;
            } else if (vd_strncmp(section_name, VD_S("entry:"), 6) == 0) {
                if (config->entry_count >= VD_CONFIG_MAX_ENTRIES) {
                    vd_error(L"Config: too many entries");
                    continue;
                }
                section = SECTION_ENTRY;
                cur_entry = &config->entries[config->entry_count++];
                vd_memzero(cur_entry, sizeof(VDBootEntry));
                set_wide_value(cur_entry->name, section_name + 6,
                               VD_CONFIG_MAX_KEY_LEN);
            } else {
                section = SECTION_NONE;
                cur_entry = VD_NULL;
            }
            continue;
        }

        /* Key = Value */
        vd_char key[128] = {0};
        vd_char value[MAX_LINE_LEN] = {0};
        vd_size ki = 0, vi = 0;

        while (*lp && *lp != '=' && ki < sizeof(key) - 1) {
            key[ki++] = *lp++;
        }
        key[ki] = '\0';
        trim_trailing(key);

        if (*lp == '=')
            lp++;
        skip_whitespace(&lp);

        while (*lp && vi < sizeof(value) - 1)
            value[vi++] = *lp++;
        value[vi] = '\0';
        trim_trailing(value);

        if (section == SECTION_GENERAL) {
            if (vd_strcmp(key, VD_S("timeout")) == 0) {
                config->timeout = (vd_u32)vd_atou64(value);
            } else if (vd_strcmp(key, VD_S("default")) == 0) {
                set_wide_value(config->default_entry, value,
                               VD_CONFIG_MAX_KEY_LEN);
            }
        } else if (section == SECTION_ENTRY && cur_entry) {
            if (vd_strcmp(key, VD_S("type")) == 0) {
                cur_entry->type = parse_boot_type(value);
            } else if (vd_strcmp(key, VD_S("disk")) == 0) {
                set_wide_value(cur_entry->disk_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("kernel")) == 0) {
                set_wide_value(cur_entry->kernel_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("initrd")) == 0) {
                set_wide_value(cur_entry->initrd_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("cmdline")) == 0) {
                set_wide_value(cur_entry->cmdline, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("loader")) == 0) {
                set_wide_value(cur_entry->loader_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            }
        }
    }

    return VD_SUCCESS;
}

/*
 * vdboot.cfg parser - grub.cfg-like format:
 *
 *   set timeout=5
 *   set default=0
 *
 *   menuentry "Ubuntu 22.04" {
 *       type linux
 *       disk \images\ubuntu.qcow2
 *       kernel \boot\vmlinuz
 *       initrd \boot\initrd.img
 *       cmdline root=/dev/sda1 ro quiet
 *   }
 *
 *   menuentry "Windows 11" {
 *       type windows
 *       disk \images\win11.vhd
 *   }
 */

static vd_bool starts_with(const vd_char *line, const vd_char *prefix)
{
    while (*prefix) {
        if (*line != *prefix)
            return VD_FALSE;
        line++;
        prefix++;
    }
    return VD_TRUE;
}

static void extract_quoted(const vd_char *src, vd_char *dst, vd_size max)
{
    vd_size i = 0;
    while (*src && *src != '"')
        src++;
    if (*src == '"')
        src++;
    while (*src && *src != '"' && i < max - 1)
        dst[i++] = *src++;
    dst[i] = '\0';
}

VD_STATUS vd_config_parse_cfg(VDConfig *config, const vd_char *data,
                              vd_size data_len)
{
    const vd_char   *p = data;
    const vd_char   *end = data + data_len;
    vd_char         line[MAX_LINE_LEN];
    VDBootEntry     *cur_entry = VD_NULL;
    vd_bool         in_menuentry = VD_FALSE;
    vd_u32          unnamed_idx = 0;

    vd_memzero(config, sizeof(VDConfig));
    config->timeout = 5;

    while (p < end) {
        vd_size i = 0;
        while (p < end && *p != '\n' && i < MAX_LINE_LEN - 1)
            line[i++] = *p++;
        line[i] = '\0';
        if (p < end && *p == '\n')
            p++;

        trim_trailing(line);
        const vd_char *lp = line;
        skip_whitespace(&lp);

        if (*lp == '\0' || *lp == '#')
            continue;

        if (*lp == '}') {
            in_menuentry = VD_FALSE;
            cur_entry = VD_NULL;
            continue;
        }

        if (starts_with(lp, VD_S("set "))) {
            lp += 4;
            skip_whitespace(&lp);

            if (starts_with(lp, VD_S("timeout="))) {
                lp += 8;
                config->timeout = (vd_u32)vd_atou64(lp);
            } else if (starts_with(lp, VD_S("default="))) {
                lp += 8;
                vd_char val[128] = {0};
                vd_size vi = 0;
                while (*lp && vi < sizeof(val) - 1)
                    val[vi++] = *lp++;
                val[vi] = '\0';
                trim_trailing(val);
                set_wide_value(config->default_entry, val,
                               VD_CONFIG_MAX_KEY_LEN);
            }
            continue;
        }

        if (starts_with(lp, VD_S("menuentry "))) {
            if (config->entry_count >= VD_CONFIG_MAX_ENTRIES)
                continue;

            cur_entry = &config->entries[config->entry_count++];
            vd_memzero(cur_entry, sizeof(VDBootEntry));
            in_menuentry = VD_TRUE;

            vd_char name[128] = {0};
            extract_quoted(lp + 10, name, sizeof(name));
            if (name[0] == '\0') {
                vd_char idx_buf[16];
                vd_size k = 0;
                vd_u32 n = unnamed_idx++;
                if (n == 0) {
                    idx_buf[k++] = '0';
                } else {
                    vd_char tmp[16];
                    vd_size t = 0;
                    while (n > 0) {
                        tmp[t++] = '0' + (n % 10);
                        n /= 10;
                    }
                    while (t > 0)
                        idx_buf[k++] = tmp[--t];
                }
                idx_buf[k] = '\0';
                set_wide_value(cur_entry->name, idx_buf,
                               VD_CONFIG_MAX_KEY_LEN);
            } else {
                set_wide_value(cur_entry->name, name,
                               VD_CONFIG_MAX_KEY_LEN);
            }
            continue;
        }

        if (in_menuentry && cur_entry) {
            vd_char key[128] = {0};
            vd_char value[MAX_LINE_LEN] = {0};
            vd_size ki = 0, vi = 0;

            while (*lp && *lp != ' ' && *lp != '\t' && ki < sizeof(key) - 1)
                key[ki++] = *lp++;
            key[ki] = '\0';

            skip_whitespace(&lp);
            while (*lp && vi < sizeof(value) - 1)
                value[vi++] = *lp++;
            value[vi] = '\0';
            trim_trailing(value);

            if (vd_strcmp(key, VD_S("type")) == 0) {
                cur_entry->type = parse_boot_type(value);
            } else if (vd_strcmp(key, VD_S("disk")) == 0) {
                set_wide_value(cur_entry->disk_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("kernel")) == 0) {
                set_wide_value(cur_entry->kernel_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("initrd")) == 0) {
                set_wide_value(cur_entry->initrd_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("cmdline")) == 0) {
                set_wide_value(cur_entry->cmdline, value,
                               VD_CONFIG_MAX_VAL_LEN);
            } else if (vd_strcmp(key, VD_S("loader")) == 0) {
                set_wide_value(cur_entry->loader_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            }
        }
    }

    return VD_SUCCESS;
}

static vd_bool str_ends_with(const vd_wchar *s, const vd_wchar *suffix)
{
    vd_size slen = 0, suflen = 0;
    const vd_wchar *sp = s, *sfp = suffix;
    while (*sp++) slen++;
    while (*sfp++) suflen++;
    if (suflen > slen)
        return VD_FALSE;
    sp = s + slen - suflen;
    while (*suffix) {
        vd_wchar a = *sp++;
        vd_wchar b = *suffix++;
        if (a >= L'A' && a <= L'Z') a += 32;
        if (b >= L'A' && b <= L'Z') b += 32;
        if (a != b)
            return VD_FALSE;
    }
    return VD_TRUE;
}

static VD_STATUS load_config_file(VDConfig *config, EFI_FILE_PROTOCOL *root_dir,
                                  const vd_wchar *path)
{
    EFI_STATUS          efi_status;
    EFI_FILE_PROTOCOL   *file;
    vd_u64              file_size;
    vd_char             *data;
    VD_STATUS           status;

    efi_status = uefi_call_wrapper(root_dir->Open, 5, root_dir, &file,
                                   (CHAR16 *)path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(efi_status))
        return VD_ERR_NOT_FOUND;

    status = vd_file_get_size(file, &file_size);
    if (VD_IS_ERROR(status)) {
        uefi_call_wrapper(file->Close, 1, file);
        return status;
    }

    data = vd_alloc(file_size + 1);
    if (!data) {
        uefi_call_wrapper(file->Close, 1, file);
        return VD_ERR_OUT_OF_MEMORY;
    }

    status = vd_file_read_at(file, 0, data, file_size);
    uefi_call_wrapper(file->Close, 1, file);

    if (VD_IS_ERROR(status)) {
        vd_free(data);
        return status;
    }

    data[file_size] = '\0';

    if (str_ends_with(path, L".cfg"))
        status = vd_config_parse_cfg(config, data, file_size);
    else
        status = vd_config_parse(config, data, file_size);

    vd_free(data);
    return status;
}

VD_STATUS vd_config_load(VDConfig *config, EFI_FILE_PROTOCOL *root_dir,
                         const vd_wchar *path)
{
    VD_STATUS status;

    /* Try vdboot.cfg first (grub.cfg-like format) */
    status = load_config_file(config, root_dir,
                              L"\\EFI\\vdboot\\vdboot.cfg");
    if (!VD_IS_ERROR(status)) {
        vd_println(L"Loaded config: \\EFI\\vdboot\\vdboot.cfg");
        return status;
    }

    /* Fall back to the specified path (INI format) */
    status = load_config_file(config, root_dir, path);
    if (!VD_IS_ERROR(status)) {
        vd_println(L"Loaded config: %s", path);
        return status;
    }

    return status;
}

VDBootEntry *vd_config_find_entry(VDConfig *config, const vd_wchar *name)
{
    vd_u32 i;
    for (i = 0; i < config->entry_count; i++) {
        if (vd_wstrcmp(config->entries[i].name, name) == 0)
            return &config->entries[i];
    }
    return VD_NULL;
}

VDBootEntry *vd_config_get_default(VDConfig *config)
{
    if (config->default_entry[0] != L'\0')
        return vd_config_find_entry(config, config->default_entry);

    if (config->entry_count > 0)
        return &config->entries[0];

    return VD_NULL;
}
