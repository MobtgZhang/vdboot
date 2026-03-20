/*
 * menu.c - GRUB-style boot entry selection menu
 *
 * Displays a graphical text-mode menu similar to GRUB2's boot selection
 * screen, with a centered box, highlight bar, and countdown timer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#define MENU_BOX_WIDTH      72
#define MENU_VISIBLE_ITEMS  10
#define MENU_TOP_ROW        2
#define MENU_LEFT_COL       4

#define BG_COLOR    VD_COLOR_BLUE
#define FG_COLOR    VD_COLOR_WHITE
#define SEL_FG      VD_COLOR_BLACK
#define SEL_BG_CLR  VD_COLOR_LGRAY
#define TITLE_FG    VD_COLOR_WHITE
#define HELP_FG     VD_COLOR_LGRAY
#define BORDER_FG   VD_COLOR_WHITE

static const vd_wchar *boot_type_label(VDBootType type)
{
    switch (type) {
    case VD_BOOT_TYPE_LINUX:   return L"linux";
    case VD_BOOT_TYPE_WINDOWS: return L"windows";
    case VD_BOOT_TYPE_FREEBSD: return L"freebsd";
    default:                   return L"unknown";
    }
}

static void set_cursor(vd_u32 col, vd_u32 row)
{
    uefi_call_wrapper(gST->ConOut->SetCursorPosition, 3,
                      gST->ConOut, (UINTN)col, (UINTN)row);
}

static void fill_line(vd_u32 row, vd_wchar ch, vd_u8 fg, vd_u8 bg)
{
    UINTN cols = 80, rows = 25;
    uefi_call_wrapper(gST->ConOut->QueryMode, 4, gST->ConOut,
                      gST->ConOut->Mode->Mode, &cols, &rows);
    vd_set_color(fg, bg);
    set_cursor(0, row);
    vd_u32 i;
    for (i = 0; i < (vd_u32)cols; i++)
        Print(L"%c", ch);
}

static void fill_background(void)
{
    UINTN cols = 80, rows = 25;
    uefi_call_wrapper(gST->ConOut->QueryMode, 4, gST->ConOut,
                      gST->ConOut->Mode->Mode, &cols, &rows);
    vd_set_color(FG_COLOR, BG_COLOR);
    vd_clear_screen();
    vd_u32 r;
    for (r = 0; r < (vd_u32)rows; r++)
        fill_line(r, L' ', FG_COLOR, BG_COLOR);
}

static void draw_hline(vd_u32 row, vd_u32 left, vd_u32 width,
                        vd_wchar lc, vd_wchar mc, vd_wchar rc)
{
    vd_u32 i;
    vd_set_color(BORDER_FG, BG_COLOR);
    set_cursor(left, row);
    Print(L"%c", lc);
    for (i = 0; i < width - 2; i++)
        Print(L"%c", mc);
    Print(L"%c", rc);
}

static void draw_text_line(vd_u32 row, vd_u32 left, vd_u32 width,
                            const vd_wchar *text, vd_u8 fg, vd_u8 bg)
{
    vd_u32 text_len = 0;
    const vd_wchar *p = text;
    while (*p++) text_len++;

    vd_set_color(BORDER_FG, BG_COLOR);
    set_cursor(left, row);
    Print(L"|");

    vd_set_color(fg, bg);
    vd_u32 i;
    vd_u32 inner = width - 2;
    vd_u32 pad = (text_len < inner) ? inner - text_len : 0;

    for (i = 0; i < inner; i++) {
        if (i < text_len)
            Print(L"%c", text[i]);
        else
            Print(L" ");
    }
    (void)pad;

    vd_set_color(BORDER_FG, BG_COLOR);
    Print(L"|");
}

static void draw_empty_line(vd_u32 row, vd_u32 left, vd_u32 width)
{
    vd_set_color(BORDER_FG, BG_COLOR);
    set_cursor(left, row);
    Print(L"|");
    vd_set_color(FG_COLOR, BG_COLOR);
    vd_u32 i;
    for (i = 0; i < width - 2; i++)
        Print(L" ");
    vd_set_color(BORDER_FG, BG_COLOR);
    Print(L"|");
}

static void draw_entry_line(vd_u32 row, vd_u32 left, vd_u32 width,
                             VDBootEntry *entry, vd_bool is_selected)
{
    vd_wchar buf[128];
    vd_u32 inner = width - 2;
    vd_u32 i, len;

    SPrint(buf, sizeof(buf), L" %s  (%s)", entry->name,
           boot_type_label(entry->type));

    len = 0;
    while (buf[len]) len++;

    vd_set_color(BORDER_FG, BG_COLOR);
    set_cursor(left, row);
    Print(L"|");

    if (is_selected)
        vd_set_color(SEL_FG, SEL_BG_CLR);
    else
        vd_set_color(FG_COLOR, BG_COLOR);

    for (i = 0; i < inner; i++) {
        if (i < len)
            Print(L"%c", buf[i]);
        else
            Print(L" ");
    }

    vd_set_color(BORDER_FG, BG_COLOR);
    Print(L"|");
}

static void draw_menu(VDConfig *config, vd_u32 selected, vd_u32 remaining)
{
    vd_u32 row = MENU_TOP_ROW;
    vd_u32 left = MENU_LEFT_COL;
    vd_u32 width = MENU_BOX_WIDTH;
    vd_u32 i;

    vd_u32 visible = config->entry_count;
    if (visible > MENU_VISIBLE_ITEMS)
        visible = MENU_VISIBLE_ITEMS;

    vd_u32 scroll_top = 0;
    if (selected >= visible)
        scroll_top = selected - visible + 1;
    if (scroll_top + visible > config->entry_count)
        scroll_top = config->entry_count - visible;

    fill_background();

    /* Title */
    vd_wchar title[80];
    SPrint(title, sizeof(title),
           L"  vdboot %s - Virtual Disk Boot Loader  ", VDBOOT_VERSION_STRING);
    draw_hline(row++, left, width, L'+', L'-', L'+');
    draw_text_line(row++, left, width, title, TITLE_FG, BG_COLOR);
    draw_hline(row++, left, width, L'+', L'-', L'+');
    draw_empty_line(row++, left, width);

    /* Boot entries */
    for (i = 0; i < visible; i++) {
        vd_u32 idx = scroll_top + i;
        draw_entry_line(row++, left, width,
                        &config->entries[idx],
                        (idx == selected) ? VD_TRUE : VD_FALSE);
    }

    draw_empty_line(row++, left, width);

    /* Scroll indicators */
    if (config->entry_count > MENU_VISIBLE_ITEMS) {
        vd_wchar scroll_info[80];
        SPrint(scroll_info, sizeof(scroll_info),
               L"   [%u/%u entries shown]",
               visible, config->entry_count);
        draw_text_line(row++, left, width, scroll_info, HELP_FG, BG_COLOR);
    }

    draw_hline(row++, left, width, L'+', L'-', L'+');

    /* Help text */
    row++;
    vd_set_color(HELP_FG, BG_COLOR);
    set_cursor(left + 1, row++);
    Print(L"Use the Up and Down keys to select which entry is highlighted.");
    set_cursor(left + 1, row++);
    Print(L"Press Enter to boot the selected OS, or ESC to cancel.");

    row++;
    set_cursor(left + 1, row++);
    if (remaining > 0) {
        vd_set_color(VD_COLOR_YELLOW, BG_COLOR);
        Print(L"The highlighted entry will be executed automatically in %us.",
              remaining);
    } else {
        vd_set_color(VD_COLOR_LGREEN, BG_COLOR);
        Print(L"Booting selected entry...");
    }

    /* Hide cursor */
    uefi_call_wrapper(gST->ConOut->EnableCursor, 2, gST->ConOut, FALSE);
}

VDBootEntry *vd_menu_select(VDConfig *config)
{
    vd_u32      selected = 0;
    vd_u32      i;
    EFI_INPUT_KEY key;
    EFI_EVENT   timer_event;
    EFI_STATUS  efi_status;
    UINTN       index;
    vd_u32      remaining;

    for (i = 0; i < config->entry_count; i++) {
        if (vd_wstrcmp(config->entries[i].name,
                       config->default_entry) == 0) {
            selected = i;
            break;
        }
    }

    remaining = config->timeout;

    efi_status = uefi_call_wrapper(gBS->CreateEvent, 5,
                                   EVT_TIMER, TPL_CALLBACK,
                                   VD_NULL, VD_NULL, &timer_event);
    if (EFI_ERROR(efi_status))
        return &config->entries[selected];

    uefi_call_wrapper(gBS->SetTimer, 3, timer_event,
                      TimerPeriodic, 10000000ULL); /* 1 second */

    draw_menu(config, selected, remaining);

    while (remaining > 0) {
        EFI_EVENT events[2];
        events[0] = gST->ConIn->WaitForKey;
        events[1] = timer_event;

        efi_status = uefi_call_wrapper(gBS->WaitForEvent, 3,
                                       2, events, &index);
        if (EFI_ERROR(efi_status))
            break;

        if (index == 1) {
            remaining--;
            draw_menu(config, selected, remaining);
            if (remaining == 0)
                break;
            continue;
        }

        efi_status = uefi_call_wrapper(gST->ConIn->ReadKeyStroke, 2,
                                       gST->ConIn, &key);
        if (EFI_ERROR(efi_status))
            continue;

        remaining = config->timeout;

        switch (key.ScanCode) {
        case 0x01: /* Up arrow */
            if (selected > 0)
                selected--;
            break;
        case 0x02: /* Down arrow */
            if (selected < config->entry_count - 1)
                selected++;
            break;
        case 0x17: /* ESC */
            uefi_call_wrapper(gBS->CloseEvent, 1, timer_event);
            vd_clear_screen();
            vd_reset_color();
            return VD_NULL;
        default:
            if (key.UnicodeChar == L'\r' || key.UnicodeChar == L'\n') {
                uefi_call_wrapper(gBS->CloseEvent, 1, timer_event);
                vd_clear_screen();
                vd_reset_color();
                return &config->entries[selected];
            }
            break;
        }

        draw_menu(config, selected, remaining);
    }

    uefi_call_wrapper(gBS->CloseEvent, 1, timer_event);
    vd_clear_screen();
    vd_reset_color();
    return &config->entries[selected];
}
