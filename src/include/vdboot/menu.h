/*
 * menu.h - Boot entry selection menu
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_MENU_H_
#define _VDBOOT_MENU_H_

#include "types.h"
#include "config.h"

VDBootEntry *vd_menu_select(VDConfig *config);

#endif /* _VDBOOT_MENU_H_ */
