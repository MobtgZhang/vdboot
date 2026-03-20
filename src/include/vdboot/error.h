/*
 * error.h - Error codes and status handling
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _VDBOOT_ERROR_H_
#define _VDBOOT_ERROR_H_

#include "types.h"

typedef enum {
    VD_SUCCESS = 0,
    VD_ERR_INVALID_PARAM,
    VD_ERR_OUT_OF_MEMORY,
    VD_ERR_NOT_FOUND,
    VD_ERR_UNSUPPORTED,
    VD_ERR_IO,
    VD_ERR_CORRUPT,
    VD_ERR_FORMAT,
    VD_ERR_CHAIN_TOO_DEEP,
    VD_ERR_COMPRESSED,
    VD_ERR_WRITE_PROTECTED,
    VD_ERR_PROTOCOL,
    VD_ERR_LOAD_FAILED,
    VD_ERR_CONFIG,
    VD_ERR_TIMEOUT,
    VD_ERR_ABORTED,
    VD_ERR_UNKNOWN,
    VD_ERR_MAX
} VD_STATUS;

#define VD_IS_ERROR(status) ((status) != VD_SUCCESS)

const vd_wchar *vd_status_string(VD_STATUS status);

#endif /* _VDBOOT_ERROR_H_ */
