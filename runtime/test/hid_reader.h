/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A computer's side of USB's Human Interface Devices, for tests: what a report
 * descriptor and a configuration descriptor say, read by the Device Class Definition
 * for Human Interface Devices, version 1.11, and the example descriptors in its
 * appendix E.  It knows nothing of what a board sends and takes no constant from the code
 * that makes descriptors.  What it does not know it refuses, and it is stricter than
 * a computer has to be: a value that an item rests on has to have been set.
 */

#ifndef HID_READER_H
#define	HID_READER_H

#include <stdbool.h>
#include <stdint.h>

enum { HID_FIELDS = 96, HID_REPORTS = 8, USB_INTERFACES = 8 };

typedef enum hid_sort {
	HID_FILL,		/* bits without a meaning */
	HID_STATE,		/* a control's value */
	HID_CHANGE,		/* how much a control's value has changed */
	HID_ONE_OF		/* the number of the one control that is on */
} hid_sort_t;

/*
 * One field of a report, bit counting from the first behind the report's number.  A
 * usage is a page, times 65536, and a number on it.  A field that is one of several has the
 * usages from usage to last, and any other has last equal to usage.
 */
typedef struct hid_field {
	uint32_t	report;
	uint32_t	application;	/* the usage of the collection around all */
	uint32_t	inner;		/* and of the innermost one, with its type */
	uint32_t	inner_type;
	hid_sort_t	sort;
	uint32_t	bit;
	uint32_t	bits;
	int32_t		least;
	int32_t		most;
	uint32_t	usage;
	uint32_t	last;
} hid_field_t;

typedef struct hid_description {
	hid_field_t	fields[HID_FIELDS];
	uint32_t	count;
	uint32_t	report_bits[HID_REPORTS];	/* by number, 0 for none */
} hid_description_t;

/* Reads a report descriptor and answers what is wrong with it, or null. */
const char	*hid_read(const uint8_t *bytes, uint32_t count,
		    hid_description_t *description);

/* The value of the field in a report that begins with its number. */
int32_t		hid_value(const hid_field_t *field, const uint8_t *report);

/* An interface of a configuration, and what it has for a computer to poll. */
typedef struct usb_interface {
	uint8_t		class;
	uint8_t		subclass;
	uint8_t		protocol;
	uint8_t		endpoints;
	/* Of an HID interface alone. */
	uint16_t	hid_version;
	uint8_t		country;
	uint16_t	report_descriptor_bytes;
	uint8_t		address;
	uint8_t		transfer;
	uint16_t	packet_bytes;
	uint8_t		interval;
} usb_interface_t;

typedef struct usb_configuration {
	usb_interface_t	interfaces[USB_INTERFACES];
	uint32_t	count;
} usb_configuration_t;

/* Reads a configuration descriptor and answers what is wrong with it, or null. */
const char	*usb_read(const uint8_t *bytes, uint32_t count,
		    usb_configuration_t *configuration);

#endif /* !HID_READER_H */
