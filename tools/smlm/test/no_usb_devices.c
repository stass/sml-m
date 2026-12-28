/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A computer with nothing on its USB, in place of the system's list, for the
 * smlm of the tests: whatever is attached to the computer that runs them, no
 * test opens a board's port.  Nor does it have the program that reaches a watch: a
 * test that started that one would have the system ask the person for Bluetooth.
 */

#include "serial_ports.h"
#include "usb_devices.h"
#include "watch_port.h"

bool
usb_devices_list(usb_devices_t *out)
{
	out->count = 0;
	return (true);
}

bool
usb_devices_console(const usb_device_t *device,
    char path[static USB_CONSOLE_PATH])
{
	(void)device;
	(void)path;
	return (false);
}

bool
serial_ports_list(serial_ports_t *out)
{
	out->count = 0;
	return (true);
}

bool
watch_port_open(watch_port_t *w, char *const argv[])
{
	(void)argv;
	*w = (watch_port_t){ .fd = -1, .end = WATCH_END_FAILED };
	return (false);
}

void
watch_port_close(watch_port_t *w)
{
	(void)w;
}
