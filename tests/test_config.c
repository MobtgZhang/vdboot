/*
 * test_config.c - Unit tests for INI configuration parser
 *
 * Tests vd_config_parse() which is pure logic and does not depend
 * on EFI file I/O.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "test_framework.h"
#include "host_types.h"

/* Helpers needed by config parser */
void vd_memcpy(void *dst, const void *src, vd_size n);
void vd_memzero(void *dst, vd_size n);

static vd_size vd_strlen_local(const vd_char *s)
{
    vd_size len = 0;
    while (*s++) len++;
    return len;
}

static int vd_strcmp_local(const vd_char *a, const vd_char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (vd_u8)*a - (vd_u8)*b;
}

static int vd_strncmp_local(const vd_char *a, const vd_char *b, vd_size n)
{
    while (n && *a && *a == *b) { a++; b++; n--; }
    if (n == 0) return 0;
    return (vd_u8)*a - (vd_u8)*b;
}

static vd_u64 vd_atou64_local(const vd_char *s)
{
    vd_u64 result = 0;
    while (*s == ' ' || *s == '\t') s++;
    while (*s >= '0' && *s <= '9') {
        result = result * 10 + (*s - '0');
        s++;
    }
    return result;
}

static void vd_ascii_to_wide_local(vd_wchar *dst, const vd_char *src, vd_size max_len)
{
    vd_size i;
    for (i = 0; i < max_len - 1 && src[i]; i++)
        dst[i] = (vd_wchar)src[i];
    dst[i] = 0;
}

static int vd_wstrcmp_local(const vd_wchar *a, const vd_wchar *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a - *b;
}

/* --- Config parser (reproduced from config.c, without EFI I/O) --- */

#define MAX_LINE_LEN    512

static void skip_whitespace(const vd_char **p)
{
    while (**p == ' ' || **p == '\t')
        (*p)++;
}

static void trim_trailing(vd_char *s)
{
    vd_size len = vd_strlen_local(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
           s[len - 1] == '\r' || s[len - 1] == '\n')) {
        s[--len] = '\0';
    }
}

static VDBootType parse_boot_type(const vd_char *s)
{
    if (vd_strcmp_local(s, "linux") == 0)   return VD_BOOT_TYPE_LINUX;
    if (vd_strcmp_local(s, "windows") == 0) return VD_BOOT_TYPE_WINDOWS;
    if (vd_strcmp_local(s, "freebsd") == 0) return VD_BOOT_TYPE_FREEBSD;
    return VD_BOOT_TYPE_UNKNOWN;
}

static void set_wide_value(vd_wchar *dst, const vd_char *src, vd_size max_len)
{
    vd_ascii_to_wide_local(dst, src, max_len);
}

typedef enum { SECTION_NONE, SECTION_GENERAL, SECTION_ENTRY } SectionType;

static VD_STATUS test_config_parse(VDConfig *config, const vd_char *data,
                                   vd_size data_len)
{
    const vd_char *p = data;
    const vd_char *end = data + data_len;
    vd_char       line[MAX_LINE_LEN];
    SectionType   section = SECTION_NONE;
    VDBootEntry   *cur_entry = VD_NULL;

    vd_memzero(config, sizeof(VDConfig));
    config->timeout = 5;

    while (p < end) {
        vd_size i = 0;
        while (p < end && *p != '\n' && i < MAX_LINE_LEN - 1)
            line[i++] = *p++;
        line[i] = '\0';
        if (p < end && *p == '\n') p++;

        trim_trailing(line);
        const vd_char *lp = line;
        skip_whitespace(&lp);

        if (*lp == '\0' || *lp == '#' || *lp == ';')
            continue;

        if (*lp == '[') {
            lp++;
            vd_char section_name[MAX_LINE_LEN];
            vd_size si = 0;
            while (*lp && *lp != ']' && si < MAX_LINE_LEN - 1)
                section_name[si++] = *lp++;
            section_name[si] = '\0';

            if (vd_strcmp_local(section_name, "general") == 0) {
                section = SECTION_GENERAL;
                cur_entry = VD_NULL;
            } else if (vd_strncmp_local(section_name, "entry:", 6) == 0) {
                if (config->entry_count >= VD_CONFIG_MAX_ENTRIES)
                    continue;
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

        vd_char key[128] = {0};
        vd_char value[MAX_LINE_LEN] = {0};
        vd_size ki = 0, vi = 0;

        while (*lp && *lp != '=' && ki < sizeof(key) - 1)
            key[ki++] = *lp++;
        key[ki] = '\0';
        trim_trailing(key);

        if (*lp == '=') lp++;
        skip_whitespace(&lp);
        while (*lp && vi < sizeof(value) - 1)
            value[vi++] = *lp++;
        value[vi] = '\0';
        trim_trailing(value);

        if (section == SECTION_GENERAL) {
            if (vd_strcmp_local(key, "timeout") == 0)
                config->timeout = (vd_u32)vd_atou64_local(value);
            else if (vd_strcmp_local(key, "default") == 0)
                set_wide_value(config->default_entry, value,
                               VD_CONFIG_MAX_KEY_LEN);
        } else if (section == SECTION_ENTRY && cur_entry) {
            if (vd_strcmp_local(key, "type") == 0)
                cur_entry->type = parse_boot_type(value);
            else if (vd_strcmp_local(key, "disk") == 0)
                set_wide_value(cur_entry->disk_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            else if (vd_strcmp_local(key, "kernel") == 0)
                set_wide_value(cur_entry->kernel_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            else if (vd_strcmp_local(key, "initrd") == 0)
                set_wide_value(cur_entry->initrd_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
            else if (vd_strcmp_local(key, "cmdline") == 0)
                set_wide_value(cur_entry->cmdline, value,
                               VD_CONFIG_MAX_VAL_LEN);
            else if (vd_strcmp_local(key, "loader") == 0)
                set_wide_value(cur_entry->loader_path, value,
                               VD_CONFIG_MAX_VAL_LEN);
        }
    }

    return VD_SUCCESS;
}

static VDBootEntry *test_config_find_entry(VDConfig *config, const vd_wchar *name)
{
    for (vd_u32 i = 0; i < config->entry_count; i++) {
        if (vd_wstrcmp_local(config->entries[i].name, name) == 0)
            return &config->entries[i];
    }
    return VD_NULL;
}

static VDBootEntry *test_config_get_default(VDConfig *config)
{
    if (config->default_entry[0] != 0)
        return test_config_find_entry(config, config->default_entry);
    if (config->entry_count > 0)
        return &config->entries[0];
    return VD_NULL;
}

/* Helper: compare wide string with ASCII */
static int wide_eq_ascii(const vd_wchar *w, const char *a)
{
    while (*w && *a) {
        if (*w != (vd_wchar)*a) return 0;
        w++; a++;
    }
    return *w == 0 && *a == 0;
}

/* --- Tests --- */

static int test_parse_empty(void)
{
    VDConfig config;
    VD_STATUS status = test_config_parse(&config, "", 0);
    ASSERT_EQ(status, VD_SUCCESS);
    ASSERT_EQ(config.entry_count, 0);
    ASSERT_EQ(config.timeout, 5);
    return 0;
}

static int test_parse_comments_only(void)
{
    const char *data = "# this is a comment\n; another comment\n\n";
    VDConfig config;
    VD_STATUS status = test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(status, VD_SUCCESS);
    ASSERT_EQ(config.entry_count, 0);
    return 0;
}

static int test_parse_general_section(void)
{
    const char *data =
        "[general]\n"
        "timeout = 10\n"
        "default = my-linux\n";

    VDConfig config;
    VD_STATUS status = test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(status, VD_SUCCESS);
    ASSERT_EQ(config.timeout, 10);
    ASSERT_TRUE(wide_eq_ascii(config.default_entry, "my-linux"));
    return 0;
}

static int test_parse_single_linux_entry(void)
{
    const char *data =
        "[entry:ubuntu]\n"
        "type = linux\n"
        "disk = \\images\\ubuntu.qcow2\n"
        "kernel = \\boot\\vmlinuz\n"
        "initrd = \\boot\\initrd.img\n"
        "cmdline = root=/dev/sda1 ro quiet\n";

    VDConfig config;
    VD_STATUS status = test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(status, VD_SUCCESS);
    ASSERT_EQ(config.entry_count, 1);
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].name, "ubuntu"));
    ASSERT_EQ(config.entries[0].type, VD_BOOT_TYPE_LINUX);
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].disk_path,
                              "\\images\\ubuntu.qcow2"));
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].kernel_path,
                              "\\boot\\vmlinuz"));
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].initrd_path,
                              "\\boot\\initrd.img"));
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].cmdline,
                              "root=/dev/sda1 ro quiet"));
    return 0;
}

static int test_parse_windows_entry(void)
{
    const char *data =
        "[entry:win10]\n"
        "type = windows\n"
        "disk = \\images\\win10.vhd\n"
        "loader = \\EFI\\Microsoft\\Boot\\bootmgfw.efi\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(config.entry_count, 1);
    ASSERT_EQ(config.entries[0].type, VD_BOOT_TYPE_WINDOWS);
    ASSERT_TRUE(wide_eq_ascii(config.entries[0].loader_path,
                              "\\EFI\\Microsoft\\Boot\\bootmgfw.efi"));
    return 0;
}

static int test_parse_multiple_entries(void)
{
    const char *data =
        "[general]\n"
        "timeout = 3\n"
        "default = ubuntu\n"
        "\n"
        "[entry:ubuntu]\n"
        "type = linux\n"
        "disk = \\images\\ubuntu.qcow2\n"
        "\n"
        "[entry:win10]\n"
        "type = windows\n"
        "disk = \\images\\win10.vhd\n"
        "\n"
        "[entry:freebsd]\n"
        "type = freebsd\n"
        "disk = \\images\\freebsd.vdi\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(config.entry_count, 3);
    ASSERT_EQ(config.timeout, 3);

    ASSERT_TRUE(wide_eq_ascii(config.entries[0].name, "ubuntu"));
    ASSERT_TRUE(wide_eq_ascii(config.entries[1].name, "win10"));
    ASSERT_TRUE(wide_eq_ascii(config.entries[2].name, "freebsd"));

    ASSERT_EQ(config.entries[0].type, VD_BOOT_TYPE_LINUX);
    ASSERT_EQ(config.entries[1].type, VD_BOOT_TYPE_WINDOWS);
    ASSERT_EQ(config.entries[2].type, VD_BOOT_TYPE_FREEBSD);
    return 0;
}

static int test_find_entry_exists(void)
{
    const char *data =
        "[entry:alpha]\n"
        "type = linux\n"
        "[entry:beta]\n"
        "type = windows\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));

    vd_wchar name[] = {'b', 'e', 't', 'a', 0};
    VDBootEntry *e = test_config_find_entry(&config, name);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(e->type, VD_BOOT_TYPE_WINDOWS);
    return 0;
}

static int test_find_entry_not_found(void)
{
    const char *data = "[entry:alpha]\ntype = linux\n";
    VDConfig config;
    test_config_parse(&config, data, strlen(data));

    vd_wchar name[] = {'n', 'o', 'p', 'e', 0};
    VDBootEntry *e = test_config_find_entry(&config, name);
    ASSERT_NULL(e);
    return 0;
}

static int test_get_default_entry(void)
{
    const char *data =
        "[general]\n"
        "default = win10\n"
        "[entry:ubuntu]\n"
        "type = linux\n"
        "[entry:win10]\n"
        "type = windows\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    VDBootEntry *def = test_config_get_default(&config);
    ASSERT_NOT_NULL(def);
    ASSERT_EQ(def->type, VD_BOOT_TYPE_WINDOWS);
    return 0;
}

static int test_get_default_fallback(void)
{
    const char *data =
        "[entry:ubuntu]\n"
        "type = linux\n"
        "[entry:win10]\n"
        "type = windows\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    VDBootEntry *def = test_config_get_default(&config);
    ASSERT_NOT_NULL(def);
    ASSERT_EQ(def->type, VD_BOOT_TYPE_LINUX);
    return 0;
}

static int test_parse_unknown_type(void)
{
    const char *data = "[entry:foo]\ntype = haiku\n";
    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(config.entries[0].type, VD_BOOT_TYPE_UNKNOWN);
    return 0;
}

static int test_parse_whitespace_handling(void)
{
    const char *data =
        "  [general]  \n"
        "  timeout  =  15  \n"
        "  default  =  myentry  \n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(config.timeout, 15);
    ASSERT_TRUE(wide_eq_ascii(config.default_entry, "myentry"));
    return 0;
}

static int test_parse_crlf_line_endings(void)
{
    const char *data =
        "[general]\r\n"
        "timeout = 7\r\n"
        "[entry:test]\r\n"
        "type = linux\r\n";

    VDConfig config;
    test_config_parse(&config, data, strlen(data));
    ASSERT_EQ(config.timeout, 7);
    ASSERT_EQ(config.entry_count, 1);
    ASSERT_EQ(config.entries[0].type, VD_BOOT_TYPE_LINUX);
    return 0;
}

void test_config_run(void)
{
    TEST_SUITE_BEGIN("Configuration Parser");

    RUN_TEST(test_parse_empty);
    RUN_TEST(test_parse_comments_only);
    RUN_TEST(test_parse_general_section);
    RUN_TEST(test_parse_single_linux_entry);
    RUN_TEST(test_parse_windows_entry);
    RUN_TEST(test_parse_multiple_entries);
    RUN_TEST(test_find_entry_exists);
    RUN_TEST(test_find_entry_not_found);
    RUN_TEST(test_get_default_entry);
    RUN_TEST(test_get_default_fallback);
    RUN_TEST(test_parse_unknown_type);
    RUN_TEST(test_parse_whitespace_handling);
    RUN_TEST(test_parse_crlf_line_endings);

    TEST_SUITE_END();
}
