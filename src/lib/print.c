/*
 * print.c - Console output for UEFI environment
 *
 * Wraps UEFI Simple Text Output Protocol for formatted printing.
 * Uses gnu-efi's Print() for format string support.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "vdboot.h"

#include <stdarg.h>

void vd_print(const vd_wchar *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    VPrint((CHAR16 *)fmt, args);
    va_end(args);
}

void vd_println(const vd_wchar *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    VPrint((CHAR16 *)fmt, args);
    va_end(args);
    Print(L"\r\n");
}

void vd_error(const vd_wchar *fmt, ...)
{
    va_list args;

    vd_set_color(VD_COLOR_LRED, VD_COLOR_BLACK);
    Print(L"[ERROR] ");
    va_start(args, fmt);
    VPrint((CHAR16 *)fmt, args);
    va_end(args);
    Print(L"\r\n");
    vd_reset_color();
}

void vd_debug(const vd_wchar *fmt, ...)
{
#ifdef VDBOOT_DEBUG
    va_list args;

    vd_set_color(VD_COLOR_DGRAY, VD_COLOR_BLACK);
    Print(L"[DEBUG] ");
    va_start(args, fmt);
    VPrint((CHAR16 *)fmt, args);
    va_end(args);
    Print(L"\r\n");
    vd_reset_color();
#else
    (void)fmt;
#endif
}

void vd_clear_screen(void)
{
    uefi_call_wrapper(gST->ConOut->ClearScreen, 1, gST->ConOut);
}

void vd_set_color(vd_u8 foreground, vd_u8 background)
{
    UINTN attr = (UINTN)foreground | ((UINTN)background << 4);
    uefi_call_wrapper(gST->ConOut->SetAttribute, 2, gST->ConOut, attr);
}

void vd_reset_color(void)
{
    vd_set_color(VD_COLOR_LGRAY, VD_COLOR_BLACK);
}

EFI_INPUT_KEY vd_wait_key(void)
{
    EFI_INPUT_KEY key;
    UINTN index;

    uefi_call_wrapper(gBS->WaitForEvent, 3, 1,
                      &gST->ConIn->WaitForKey, &index);
    uefi_call_wrapper(gST->ConIn->ReadKeyStroke, 2,
                      gST->ConIn, &key);
    return key;
}

vd_bool vd_key_available(void)
{
    EFI_STATUS status;
    EFI_INPUT_KEY key;

    status = uefi_call_wrapper(gST->ConIn->ReadKeyStroke, 2,
                               gST->ConIn, &key);
    return (status == EFI_SUCCESS) ? VD_TRUE : VD_FALSE;
}
