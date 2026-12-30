/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board that is a USB keyboard, media keys, a mouse or a gamepad sends to
 * the computer: a report for each kind, whose bytes gestures.c fills in and
 * descriptors.c describes.  A report is its kind's number and then:
 *
 *	keyboard	the keys that are held around the key, a bit each; the key
 *	media keys	a bit for each key
 *	mouse		a bit for each button; right, down and up as signed bytes
 *	gamepad		the four axes as signed bytes; the 16 buttons, low byte first
 *
 * A body of zeros has nothing down, the sticks in the middle and no movement.
 */

#ifndef SMLM_USB_REPORTS_H
#define	SMLM_USB_REPORTS_H

#include <stdint.h>

typedef enum smlm_usb_kind {
	SMLM_USB_KEYBOARD,
	SMLM_USB_MEDIA_KEYS,
	SMLM_USB_MOUSE,
	SMLM_USB_GAMEPAD,
	SMLM_USB_KINDS
} smlm_usb_kind_t;

/* A set of kinds has a bit for each. */
#define	SMLM_USB_SET(kind)	(1u << (kind))
#define	SMLM_USB_EVERY_KIND	((1u << SMLM_USB_KINDS) - 1)

/* The number in front of a kind's report; HID keeps 0 for a report without one. */
#define	SMLM_USB_REPORT_NUMBER(kind)	((uint32_t)(kind) + 1)

/* The bytes behind the number, and the longest report with it. */
enum {
	SMLM_USB_KEYBOARD_BYTES = 2,
	SMLM_USB_MEDIA_KEYS_BYTES = 1,
	SMLM_USB_MOUSE_BYTES = 4,
	SMLM_USB_GAMEPAD_BYTES = 6,
	SMLM_USB_BODY_MOST = SMLM_USB_GAMEPAD_BYTES,
	SMLM_USB_REPORT_MOST = 1 + SMLM_USB_BODY_MOST
};

/*
 * The keys, by the usage tables' numbers.  The range that is declared starts at 0,
 * where the numbers before the first key say that none is down or that a keyboard
 * cannot tell.  It ends before the key for power, and the keys that are held around
 * another are not in it.
 */
enum {
	SMLM_USB_KEY_FIRST = 0x04,
	SMLM_USB_KEY_LAST = 0x65,
	SMLM_USB_HELD_FIRST = 0xe0,
	SMLM_USB_HELD_LAST = 0xe7,
	SMLM_USB_HELD_ALL = 0xff
};

/* The media keys, by their bits. */
enum {
	SMLM_USB_LOUDER,
	SMLM_USB_QUIETER,
	SMLM_USB_MUTE,
	SMLM_USB_PLAY_PAUSE,
	SMLM_USB_NEXT_TRACK,
	SMLM_USB_PREVIOUS_TRACK,
	SMLM_USB_MEDIA_KEY_COUNT
};

/* The mouse's buttons, by their bits. */
enum {
	SMLM_USB_BUTTON_LEFT,
	SMLM_USB_BUTTON_RIGHT,
	SMLM_USB_BUTTON_COUNT
};

enum {
	SMLM_USB_GAMEPAD_AXES = 4,
	SMLM_USB_GAMEPAD_BUTTONS = 16
};

/* The most that a movement or an axis is, in either direction. */
#define	SMLM_USB_FAR	127

#endif /* !SMLM_USB_REPORTS_H */
