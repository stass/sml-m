/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board tells the computer of its USB kinds, for the set of kinds that is
 * attached: one HID interface behind the board's own, with one endpoint to the
 * computer, and one report descriptor with a part for each kind.  Both are put
 * together once, in bytes of the caller's, which stay as they are for as long as
 * the computer can ask for them.
 */

#ifndef SMLM_USB_DESCRIPTORS_H
#define	SMLM_USB_DESCRIPTORS_H

#include <stdint.h>

#include "reports.h"

enum {
	/* The HID interface in a configuration: its own descriptor, the HID
	   descriptor and the endpoint's. */
	SMLM_USB_INTERFACE_BYTES = 9 + 9 + 7,
	/* The HID descriptor in it, which a computer can also ask for alone. */
	SMLM_USB_HID_DESCRIPTOR_AT = 9,
	SMLM_USB_HID_DESCRIPTOR_BYTES = 9,
	/* The report descriptor of every kind together. */
	SMLM_USB_REPORT_DESCRIPTOR_MOST = 171,
	/* The endpoint's largest packet, which a report always fits. */
	SMLM_USB_PACKET_BYTES = 8,
	/* How often the computer is to ask for a report, in milliseconds. */
	SMLM_USB_INTERVAL_MS = 8
};

/* Writes the report descriptor of a set of kinds and answers its bytes, 0 for none. */
uint32_t	smlm_usb_report_descriptor(uint32_t kinds,
		    uint8_t descriptor[static SMLM_USB_REPORT_DESCRIPTOR_MOST]);

/*
 * Writes the board's own configuration descriptor, of count bytes, with the HID
 * interface behind it whose report descriptor has report_bytes, and answers the bytes.
 * With no report descriptor it is the board's own, byte for byte.  The interface's
 * number is the next after the board's.  endpoint is an address to the computer that
 * the board does not use.  configuration has room for SMLM_USB_INTERFACE_BYTES more
 * than count.
 */
uint32_t	smlm_usb_configuration(const uint8_t *board, uint32_t count,
		    uint32_t report_bytes, uint8_t endpoint,
		    uint8_t *configuration);

#endif /* !SMLM_USB_DESCRIPTORS_H */
