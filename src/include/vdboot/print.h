/*
 * print.h - Console output for UEFI environment
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_PRINT_H_
#define _VDBOOT_PRINT_H_

#include "types.h"

void vd_print(const vd_wchar *fmt, ...);
void vd_println(const vd_wchar *fmt, ...);
void vd_error(const vd_wchar *fmt, ...);
void vd_debug(const vd_wchar *fmt, ...);
void vd_clear_screen(void);
void vd_set_color(vd_u8 foreground, vd_u8 background);
void vd_reset_color(void);

/* Color constants */
#define VD_COLOR_BLACK      0x00
#define VD_COLOR_BLUE       0x01
#define VD_COLOR_GREEN      0x02
#define VD_COLOR_CYAN       0x03
#define VD_COLOR_RED        0x04
#define VD_COLOR_MAGENTA    0x05
#define VD_COLOR_BROWN      0x06
#define VD_COLOR_LGRAY      0x07
#define VD_COLOR_DGRAY      0x08
#define VD_COLOR_LBLUE      0x09
#define VD_COLOR_LGREEN     0x0A
#define VD_COLOR_LCYAN      0x0B
#define VD_COLOR_LRED       0x0C
#define VD_COLOR_LMAGENTA   0x0D
#define VD_COLOR_YELLOW     0x0E
#define VD_COLOR_WHITE      0x0F

/* Wait for keypress */
EFI_INPUT_KEY vd_wait_key(void);
vd_bool vd_key_available(void);

#endif /* _VDBOOT_PRINT_H_ */
