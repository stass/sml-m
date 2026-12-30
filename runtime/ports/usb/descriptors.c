/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The descriptors, by the Device Class Definition for Human Interface Devices, version
 * 1.11, and the HID Usage Tables, version 1.5.
 *
 * Each kind's part of the report descriptor is an application collection that
 * declares all that it rests on: what an item sets stays set for the parts behind it,
 * and any set of the parts has to mean the same.
 */

#include <stdint.h>
#include <string.h>

#include "descriptors.h"

/* The items, each a tag, a type and a size of one byte of data or, for the end of a
   collection, none. */
enum {
	USAGE_PAGE = 0x05,
	USAGE = 0x09,
	USAGE_MINIMUM = 0x19,
	USAGE_MAXIMUM = 0x29,
	LOGICAL_MINIMUM = 0x15,
	LOGICAL_MAXIMUM = 0x25,
	REPORT_SIZE = 0x75,
	REPORT_NUMBER = 0x85,
	REPORT_COUNT = 0x95,
	INPUT = 0x81,
	COLLECTION = 0xa1,
	END_COLLECTION = 0xc0
};

/* The data of an input: how its fields are to be read. */
enum {
	NUMBER_OF_A_KEY = 0x00,
	STATE = 0x02,
	FILL = 0x03,
	CHANGE = 0x06
};

enum { PHYSICAL = 0x00, APPLICATION = 0x01 };

enum {
	PAGE_DESKTOP = 0x01,
	PAGE_KEYBOARD = 0x07,
	PAGE_BUTTON = 0x09,
	PAGE_CONSUMER = 0x0c
};

/* Usages of the desktop page, and then of the consumer page. */
enum {
	POINTER = 0x01,
	MOUSE = 0x02,
	GAMEPAD = 0x05,
	KEYBOARD = 0x06,
	AXIS_X = 0x30,
	AXIS_Y = 0x31,
	AXIS_Z = 0x32,
	AXIS_RZ = 0x35,
	WHEEL = 0x38
};

enum {
	CONSUMER_CONTROL = 0x01,
	NEXT_TRACK = 0xb5,
	PREVIOUS_TRACK = 0xb6,
	PLAY_PAUSE = 0xcd,
	MUTE = 0xe2,
	VOLUME_UP = 0xe9,
	VOLUME_DOWN = 0xea
};

#define	SIGNED_BYTE(value)	((uint8_t)(int8_t)(value))
#define	NUMBER_OF(kind)		REPORT_NUMBER, SMLM_USB_REPORT_NUMBER(kind)

#ifdef SMLM_USB_SEED_KEY_FOR_POWER
/* The seed: the range of the keys takes in the one for power. */
#define	LAST_KEY	(SMLM_USB_KEY_LAST + 1)
#else
#define	LAST_KEY	SMLM_USB_KEY_LAST
#endif

static const uint8_t keyboard[] = {
	USAGE_PAGE, PAGE_DESKTOP, USAGE, KEYBOARD, COLLECTION, APPLICATION,
	NUMBER_OF(SMLM_USB_KEYBOARD),
	USAGE_PAGE, PAGE_KEYBOARD, LOGICAL_MINIMUM, 0,
	/* The keys that are held around the key. */
	USAGE_MINIMUM, SMLM_USB_HELD_FIRST, USAGE_MAXIMUM, SMLM_USB_HELD_LAST,
	LOGICAL_MAXIMUM, 1, REPORT_SIZE, 1, REPORT_COUNT, 8, INPUT, STATE,
	/* The number of the key. */
	USAGE_MINIMUM, 0, USAGE_MAXIMUM, LAST_KEY,
	LOGICAL_MAXIMUM, LAST_KEY, REPORT_SIZE, 8, REPORT_COUNT, 1,
	INPUT, NUMBER_OF_A_KEY,
	END_COLLECTION
};

/*
 * The media keys.  The usage tables have the volume's keys act for as long as they are
 * down, so a report has their state; the others act once as they go down, which
 * the tables have a change say.
 */
static const uint8_t media_keys[] = {
	USAGE_PAGE, PAGE_CONSUMER, USAGE, CONSUMER_CONTROL,
	COLLECTION, APPLICATION,
	NUMBER_OF(SMLM_USB_MEDIA_KEYS),
	LOGICAL_MINIMUM, 0, LOGICAL_MAXIMUM, 1, REPORT_SIZE, 1,
	USAGE, VOLUME_UP, USAGE, VOLUME_DOWN, REPORT_COUNT, 2, INPUT, STATE,
	USAGE, MUTE, USAGE, PLAY_PAUSE, USAGE, NEXT_TRACK,
	USAGE, PREVIOUS_TRACK, REPORT_COUNT, 4, INPUT, CHANGE,
	REPORT_COUNT, 8 - SMLM_USB_MEDIA_KEY_COUNT, INPUT, FILL,
	END_COLLECTION
};

static const uint8_t mouse[] = {
	USAGE_PAGE, PAGE_DESKTOP, USAGE, MOUSE, COLLECTION, APPLICATION,
	NUMBER_OF(SMLM_USB_MOUSE),
	USAGE, POINTER, COLLECTION, PHYSICAL,
	/* The buttons. */
	USAGE_PAGE, PAGE_BUTTON,
	USAGE_MINIMUM, 1, USAGE_MAXIMUM, SMLM_USB_BUTTON_COUNT,
#ifdef SMLM_USB_SEED_PART_RESTS_ON_ANOTHER
	/* The seed: the least value is what a part in front of this has set. */
	LOGICAL_MAXIMUM, 1,
#else
	LOGICAL_MINIMUM, 0,
#endif
	LOGICAL_MAXIMUM, 1, REPORT_SIZE, 1,
	REPORT_COUNT, SMLM_USB_BUTTON_COUNT, INPUT, STATE,
	REPORT_COUNT, 8 - SMLM_USB_BUTTON_COUNT, INPUT, FILL,
	/* The movement. */
	USAGE_PAGE, PAGE_DESKTOP,
	USAGE, AXIS_X, USAGE, AXIS_Y, USAGE, WHEEL,
	LOGICAL_MINIMUM, SIGNED_BYTE(-SMLM_USB_FAR),
	LOGICAL_MAXIMUM, SMLM_USB_FAR,
	REPORT_SIZE, 8, REPORT_COUNT, 3, INPUT, CHANGE,
	END_COLLECTION, END_COLLECTION
};

static const uint8_t gamepad[] = {
	USAGE_PAGE, PAGE_DESKTOP, USAGE, GAMEPAD, COLLECTION, APPLICATION,
	NUMBER_OF(SMLM_USB_GAMEPAD),
	/* The left stick, and the right one. */
	USAGE, AXIS_X, USAGE, AXIS_Y, USAGE, AXIS_Z, USAGE, AXIS_RZ,
	LOGICAL_MINIMUM, SIGNED_BYTE(-SMLM_USB_FAR),
	LOGICAL_MAXIMUM, SMLM_USB_FAR,
	REPORT_SIZE, 8, REPORT_COUNT, SMLM_USB_GAMEPAD_AXES, INPUT, STATE,
	/* The buttons. */
	USAGE_PAGE, PAGE_BUTTON,
	USAGE_MINIMUM, 1, USAGE_MAXIMUM, SMLM_USB_GAMEPAD_BUTTONS,
	LOGICAL_MINIMUM, 0, LOGICAL_MAXIMUM, 1, REPORT_SIZE, 1,
	REPORT_COUNT, SMLM_USB_GAMEPAD_BUTTONS, INPUT, STATE,
	END_COLLECTION
};

static_assert(sizeof(keyboard) + sizeof(media_keys) + sizeof(mouse) +
    sizeof(gamepad) == SMLM_USB_REPORT_DESCRIPTOR_MOST);

static const struct {
	const uint8_t	*bytes;
	uint32_t	 count;
} parts[SMLM_USB_KINDS] = {
	[SMLM_USB_KEYBOARD] = { keyboard, sizeof(keyboard) },
	[SMLM_USB_MEDIA_KEYS] = { media_keys, sizeof(media_keys) },
	[SMLM_USB_MOUSE] = { mouse, sizeof(mouse) },
	[SMLM_USB_GAMEPAD] = { gamepad, sizeof(gamepad) },
};

uint32_t
smlm_usb_report_descriptor(uint32_t kinds,
    uint8_t descriptor[static SMLM_USB_REPORT_DESCRIPTOR_MOST])
{
	uint32_t count = 0;

	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
		if ((kinds & SMLM_USB_SET(kind)) == 0)
			continue;
		memcpy(descriptor + count, parts[kind].bytes, parts[kind].count);
		count += parts[kind].count;
	}
	return (count);
}

/* Descriptor types, the class of an interface and the type of an endpoint. */
enum {
	TYPE_INTERFACE = 0x04,
	TYPE_ENDPOINT = 0x05,
	TYPE_HID = 0x21,
	TYPE_REPORT = 0x22,
	CLASS_HID = 0x03,
	INTERRUPT = 0x03
};

/* The fields of a configuration descriptor that an interface more changes. */
enum { TOTAL_LENGTH = 2, INTERFACES = 4 };

static_assert(+SMLM_USB_REPORT_MOST <= +SMLM_USB_PACKET_BYTES);

uint32_t
smlm_usb_configuration(const uint8_t *board, uint32_t count,
    uint32_t report_bytes, uint8_t endpoint, uint8_t *configuration)
{
	const uint32_t total = count + SMLM_USB_INTERFACE_BYTES;
	const uint8_t interface[] = {
		9, TYPE_INTERFACE, board[INTERFACES], 0, 1,
		/* No part in a computer's start, and so no protocol. */
		CLASS_HID, 0, 0, 0,
		/* Version 1.11, for no country, with one descriptor more. */
		SMLM_USB_HID_DESCRIPTOR_BYTES, TYPE_HID, 0x11, 0x01, 0, 1,
		TYPE_REPORT, (uint8_t)report_bytes, (uint8_t)(report_bytes >> 8),
		7, TYPE_ENDPOINT, endpoint, INTERRUPT,
		SMLM_USB_PACKET_BYTES, 0, SMLM_USB_INTERVAL_MS
	};
	static_assert(sizeof(interface) == SMLM_USB_INTERFACE_BYTES);

	memcpy(configuration, board, count);
	if (report_bytes == 0)
		return (count);
	memcpy(configuration + count, interface, sizeof(interface));
	configuration[TOTAL_LENGTH] = (uint8_t)total;
	configuration[TOTAL_LENGTH + 1] = (uint8_t)(total >> 8);
#ifndef SMLM_USB_SEED_INTERFACE_NOT_COUNTED
	/* Left out by a seeded fault: the number of interfaces. */
	configuration[INTERFACES]++;
#endif
	return (total);
}
