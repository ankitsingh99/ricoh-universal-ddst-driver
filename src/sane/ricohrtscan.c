/*
 * Experimental SANE backend wrapper (libsane-ricohrtscan) over libricohscanner.a.
 *
 * Status: EXPERIMENTAL — requires sane-backends headers (`sane/sane.h`) and
 * libusb-1.0 (`make sane`). Never claims physical scan support until verified
 * against real SP 210SU (05ca:044f), SP 100SU (05ca:042c), or SP 111SU/112SU (05ca:0448).
 *
 * SPDX-License-Identifier: MIT
 */

#ifdef HAVE_SANE
#include "ricoh_scanner.h"
#include "ricoh_usb_scanner.h"

#include <sane/sane.h>
#include <stddef.h>
#include <string.h>

static const SANE_Device *k_empty_devices[] = { NULL };

SANE_Status sane_init(SANE_Int *version_code, SANE_Auth_Callback authorize)
{
    (void)authorize;
    if (version_code)
        *version_code = SANE_VERSION_CODE(0, 3, 0);
    return SANE_STATUS_GOOD;
}

void sane_exit(void) {}

SANE_Status sane_get_devices(const SANE_Device ***device_list, SANE_Bool local_only)
{
    (void)local_only;
    if (!device_list)
        return SANE_STATUS_INVAL;
    /* Hardware enumeration hooks directly into ricoh_usb_scanner when wired. */
    *device_list = k_empty_devices;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_open(SANE_String_Const devicename, SANE_Handle *handle)
{
    (void)devicename; (void)handle;
    return SANE_STATUS_UNSUPPORTED;
}

void sane_close(SANE_Handle handle) { (void)handle; }

const SANE_Option_Descriptor *sane_get_option_descriptor(SANE_Handle handle, SANE_Int option)
{
    (void)handle; (void)option;
    return NULL;
}

SANE_Status sane_control_option(SANE_Handle handle, SANE_Int option,
                                SANE_Action action, void *value, SANE_Int *info)
{
    (void)handle; (void)option; (void)action; (void)value; (void)info;
    return SANE_STATUS_UNSUPPORTED;
}

SANE_Status sane_get_parameters(SANE_Handle handle, SANE_Parameters *params)
{
    (void)handle; (void)params;
    return SANE_STATUS_UNSUPPORTED;
}

SANE_Status sane_start(SANE_Handle handle) { (void)handle; return SANE_STATUS_UNSUPPORTED; }
SANE_Status sane_read(SANE_Handle handle, SANE_Byte *data, SANE_Int max_length, SANE_Int *length)
{
    (void)handle; (void)data; (void)max_length; (void)length;
    return SANE_STATUS_UNSUPPORTED;
}
void sane_cancel(SANE_Handle handle) { (void)handle; }
SANE_Status sane_set_io_mode(SANE_Handle handle, SANE_Bool non_blocking)
{
    (void)handle; (void)non_blocking;
    return SANE_STATUS_UNSUPPORTED;
}
SANE_Status sane_get_select_fd(SANE_Handle handle, SANE_Int *fd)
{
    (void)handle; (void)fd;
    return SANE_STATUS_UNSUPPORTED;
}
#endif
