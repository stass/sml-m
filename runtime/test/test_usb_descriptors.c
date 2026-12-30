/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board tells a computer of its USB kinds, for every set of them, as a reader
 * of its own understands it (hid_reader.h), and what a report means to that reader.
 * The usages are written here as the HID Usage Tables, version 1.5, number them.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "descriptors.h"
#include "gestures.h"
#include "hid_reader.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* The pages, in front of a usage's number, and what a kind is to a computer. */
enum {
	DESKTOP = 0x01 << 16,
	KEYS = 0x07 << 16,
	BUTTONS = 0x09 << 16,
	CONSUMER = 0x0c << 16,

	POINTER = DESKTOP | 0x01,
	IS_KEYBOARD = DESKTOP | 0x06,
	IS_CONSUMER_CONTROL = CONSUMER | 0x01,
	IS_MOUSE = DESKTOP | 0x02,
	IS_GAMEPAD = DESKTOP | 0x05
};

/*
 * The fields of each kind's report in their order, as rows that stand for as many
 * fields as count, whose usages follow each other.  Nothing else may be declared:
 * no key for power, for sleep or that starts a program, and nothing that a computer
 * would send.
 */
typedef struct row {
	uint32_t	application;
	hid_sort_t	sort;
	uint32_t	count;
	uint32_t	bits;
	int32_t		least;
	int32_t		most;
	uint32_t	usage;
	uint32_t	last;		/* of one that is one of several */
} row_t;

static const row_t rows[] = {
	/* The left and the right Control, Shift, Alt and Command. */
	{ IS_KEYBOARD, HID_STATE, 8, 1, 0, 1, KEYS | 0xe0, 0 },
	{ IS_KEYBOARD, HID_ONE_OF, 1, 8, 0, 0x65, KEYS, KEYS | 0x65 },
	/* Volume up and down; mute, play and pause, the next track, the last one. */
	{ IS_CONSUMER_CONTROL, HID_STATE, 2, 1, 0, 1, CONSUMER | 0xe9, 0 },
	{ IS_CONSUMER_CONTROL, HID_CHANGE, 1, 1, 0, 1, CONSUMER | 0xe2, 0 },
	{ IS_CONSUMER_CONTROL, HID_CHANGE, 1, 1, 0, 1, CONSUMER | 0xcd, 0 },
	{ IS_CONSUMER_CONTROL, HID_CHANGE, 2, 1, 0, 1, CONSUMER | 0xb5, 0 },
	{ IS_CONSUMER_CONTROL, HID_FILL, 1, 2, 0, 0, 0, 0 },
	/* Two buttons; X, Y and the wheel. */
	{ IS_MOUSE, HID_STATE, 2, 1, 0, 1, BUTTONS | 1, 0 },
	{ IS_MOUSE, HID_FILL, 1, 6, 0, 0, 0, 0 },
	{ IS_MOUSE, HID_CHANGE, 2, 8, -127, 127, DESKTOP | 0x30, 0 },
	{ IS_MOUSE, HID_CHANGE, 1, 8, -127, 127, DESKTOP | 0x38, 0 },
	/* X, Y and Z, and the turn around Z. */
	{ IS_GAMEPAD, HID_STATE, 3, 8, -127, 127, DESKTOP | 0x30, 0 },
	{ IS_GAMEPAD, HID_STATE, 1, 8, -127, 127, DESKTOP | 0x35, 0 },
	{ IS_GAMEPAD, HID_STATE, 16, 1, 0, 1, BUTTONS | 1, 0 },
};

static const uint32_t applications[SMLM_USB_KINDS] = {
	[SMLM_USB_KEYBOARD] = IS_KEYBOARD,
	[SMLM_USB_MEDIA_KEYS] = IS_CONSUMER_CONTROL,
	[SMLM_USB_MOUSE] = IS_MOUSE,
	[SMLM_USB_GAMEPAD] = IS_GAMEPAD,
};

/* Reads what a set of kinds declares into description, or says what is wrong. */
static const char *
read_set(uint32_t set, hid_description_t *description)
{
	uint8_t *bytes = smlm_unit_alloc(SMLM_USB_REPORT_DESCRIPTOR_MOST);
	const uint32_t count = smlm_usb_report_descriptor(set, bytes);
	const char *wrong = hid_read(bytes, count, description);

	free(bytes);
	return (wrong);
}

/* Whether a field is the one that a row has at place among its fields. */
static bool
is_field(const hid_field_t *field, uint32_t kind, const row_t *row,
    uint32_t place, uint32_t bit)
{
	const uint32_t usage = row->usage + place;
	/* A mouse has its controls in a physical collection, its pointer. */
	const bool physical = row->application == IS_MOUSE;

	if (field->inner != (physical ? POINTER : row->application) ||
	    field->inner_type != (physical ? 0 : 1))
		return (false);
	return (field->report == kind + 1 &&
	    field->application == row->application &&
	    field->sort == row->sort && field->bit == bit &&
	    field->bits == row->bits && field->least == row->least &&
	    field->most == row->most && field->usage == usage &&
	    field->last == (row->last == 0 ? usage : row->last));
}

/* Each set declares the fields of its kinds, in their order, and no other. */
static void
test_every_set(smlm_unit_t *unit)
{
	for (uint32_t set = 0; set <= SMLM_USB_EVERY_KIND; set++) {
		hid_description_t read;
		const char *wrong = read_set(set, &read);
		uint32_t field = 0;

		if (wrong != NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, wrong);
			return;
		}
		for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++) {
			uint32_t bit = 0;

			for (uint32_t i = 0; i < COUNT(rows); i++) {
				if ((set & SMLM_USB_SET(kind)) == 0 ||
				    rows[i].application != applications[kind])
					continue;
				for (uint32_t j = 0; j < rows[i].count; j++) {
					SMLM_CHECK(unit, field < read.count);
					SMLM_CHECK(unit, is_field(
					    &read.fields[field], kind, &rows[i],
					    j, bit));
					bit += rows[i].bits;
					field++;
				}
			}
			SMLM_CHECK_EQ(unit, read.report_bits[kind + 1], bit);
		}
		SMLM_CHECK_EQ(unit, read.count, field);
	}
}

/* ----------------------------------------------------------- the reports */

/* A board with every kind, whose computer has the first report of each. */
static smlm_usb_gestures_t
ready_board(void)
{
	smlm_usb_gestures_t usb = { 0 };
	uint8_t report[SMLM_USB_REPORT_MOST];

	for (uint32_t kind = 0; kind < SMLM_USB_KINDS; kind++)
		smlm_usb_attach(&usb, kind);
	smlm_usb_set_up(&usb);
	while (smlm_usb_hand(&usb, report) != 0)
		smlm_usb_fetched(&usb);
	return (usb);
}

/* Has the computer fetch the unit's next report, and answers whether it has all the
   bytes that are declared for it and no more. */
static bool
next_report(smlm_usb_gestures_t *usb, const hid_description_t *read,
    uint8_t report[static SMLM_USB_REPORT_MOST])
{
	const uint32_t bytes = smlm_usb_hand(usb, report);
	const bool whole = bytes != 0 && report[0] < HID_REPORTS &&
	    read->report_bits[report[0]] == 8 * (bytes - 1);

	smlm_usb_fetched(usb);
	return (whole);
}

/* The value of a usage in a report, or 1 for the key that is its one of several. */
static int32_t
value_of(const hid_description_t *read, const uint8_t *report, uint32_t usage)
{
	for (uint32_t i = 0; i < read->count; i++) {
		const hid_field_t *field = &read->fields[i];

		if (field->report != report[0] || field->sort == HID_FILL ||
		    usage < field->usage || usage > field->last)
			continue;
		if (field->sort == HID_ONE_OF)
			return (hid_value(field, report) - field->least ==
			    (int32_t)(usage - field->usage));
		return (hid_value(field, report));
	}
	return (INT32_MIN);
}

/* How many controls of a report are on or away from their middle. */
static uint32_t
controls_on(const hid_description_t *read, const uint8_t *report)
{
	uint32_t on = 0;

	for (uint32_t i = 0; i < read->count; i++)
		if (read->fields[i].report == report[0] &&
		    hid_value(&read->fields[i], report) != 0)
			on++;
	return (on);
}

static void
test_keyboard(smlm_unit_t *unit)
{
	hid_description_t read;
	smlm_usb_gestures_t usb = ready_board();
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK(unit, read_set(SMLM_USB_EVERY_KIND, &read) == NULL);
	for (uint32_t key = 0x04; key <= 0x65; key++) {
		for (uint32_t held = 0; held < 8; held++) {
			SMLM_CHECK_EQ(unit, smlm_usb_tap_key(&usb, 1u << held,
			    key), SMLM_USB_TAKEN);
			SMLM_CHECK(unit, next_report(&usb, &read, report));
			SMLM_CHECK_EQ(unit, value_of(&read, report,
			    KEYS | (0xe0 + held)), 1);
			SMLM_CHECK_EQ(unit, value_of(&read, report,
			    KEYS | key), 1);
			SMLM_CHECK_EQ(unit, controls_on(&read, report), 2);
			SMLM_CHECK(unit, next_report(&usb, &read, report));
			SMLM_CHECK_EQ(unit, controls_on(&read, report), 0);
		}
	}
}

static void
test_media_keys_and_clicks(smlm_unit_t *unit)
{
	static const uint32_t usages[] = {
		[SMLM_USB_LOUDER] = CONSUMER | 0xe9,
		[SMLM_USB_QUIETER] = CONSUMER | 0xea,
		[SMLM_USB_MUTE] = CONSUMER | 0xe2,
		[SMLM_USB_PLAY_PAUSE] = CONSUMER | 0xcd,
		[SMLM_USB_NEXT_TRACK] = CONSUMER | 0xb5,
		[SMLM_USB_PREVIOUS_TRACK] = CONSUMER | 0xb6,
		BUTTONS | 1, BUTTONS | 2,
	};
	static_assert(COUNT(usages) ==
	    +SMLM_USB_MEDIA_KEY_COUNT + SMLM_USB_BUTTON_COUNT);
	hid_description_t read;
	smlm_usb_gestures_t usb = ready_board();
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK(unit, read_set(SMLM_USB_EVERY_KIND, &read) == NULL);
	for (uint32_t i = 0; i < COUNT(usages); i++) {
		SMLM_CHECK_EQ(unit, i < SMLM_USB_MEDIA_KEY_COUNT ?
		    smlm_usb_tap_media_key(&usb, i) :
		    smlm_usb_click(&usb, i - SMLM_USB_MEDIA_KEY_COUNT),
		    SMLM_USB_TAKEN);
		SMLM_CHECK(unit, next_report(&usb, &read, report));
		SMLM_CHECK_EQ(unit, value_of(&read, report, usages[i]), 1);
		SMLM_CHECK_EQ(unit, controls_on(&read, report), 1);
		SMLM_CHECK(unit, next_report(&usb, &read, report));
		SMLM_CHECK_EQ(unit, controls_on(&read, report), 0);
	}
}

/* Down is what grows on a computer's screen, and up what its wheel turns away. */
static void
test_movement(smlm_unit_t *unit)
{
	hid_description_t read;
	smlm_usb_gestures_t usb = ready_board();
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK(unit, read_set(SMLM_USB_EVERY_KIND, &read) == NULL);
	SMLM_CHECK_EQ(unit, smlm_usb_move(&usb, 3, -127, 127), SMLM_USB_TAKEN);
	SMLM_CHECK(unit, next_report(&usb, &read, report));
	SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x30), 3);
	SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x31), -127);
	SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x38), 127);
	SMLM_CHECK_EQ(unit, controls_on(&read, report), 3);
}

static void
test_gamepad(smlm_unit_t *unit)
{
	hid_description_t read;
	smlm_usb_gestures_t usb = ready_board();
	uint8_t report[SMLM_USB_REPORT_MOST];

	SMLM_CHECK(unit, read_set(SMLM_USB_EVERY_KIND, &read) == NULL);
	for (uint32_t button = 0; button < 16; button++) {
		const smlm_usb_gamepad_t state = {
			.left_right = -127, .left_down = 1, .right_right = 127,
			.right_down = -128, .buttons = (uint16_t)(1u << button)
		};

		SMLM_CHECK_EQ(unit, smlm_usb_set_gamepad(&usb, &state),
		    SMLM_USB_TAKEN);
		SMLM_CHECK(unit, next_report(&usb, &read, report));
		SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x30),
		    -127);
		SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x31), 1);
		SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x32),
		    127);
		SMLM_CHECK_EQ(unit, value_of(&read, report, DESKTOP | 0x35),
		    -127);
		SMLM_CHECK_EQ(unit, value_of(&read, report,
		    BUTTONS | (button + 1)), 1);
		SMLM_CHECK_EQ(unit, controls_on(&read, report), 5);
	}
}

/* ------------------------------------------------------ the configuration */

/*
 * The configuration of a board with a console and an interface for its reset, as those
 * of the RP2 family have it: a serial port's two interfaces, joined by an
 * association, and one without an endpoint.
 */
static const uint8_t board[] = {
	9, 0x02, 84, 0, 3, 1, 0, 0x80, 125,
	8, 0x0b, 0, 2, 0x02, 0x02, 0, 0,
	9, 0x04, 0, 0, 1, 0x02, 0x02, 0, 0,
	5, 0x24, 0x00, 0x20, 0x01, 5, 0x24, 0x01, 0, 1,
	4, 0x24, 0x02, 0x06, 5, 0x24, 0x06, 0, 1,
	7, 0x05, 0x81, 3, 8, 0, 16,
	9, 0x04, 1, 0, 2, 0x0a, 0, 0, 0,
	7, 0x05, 0x02, 2, 64, 0, 0,
	7, 0x05, 0x82, 2, 64, 0, 0,
	9, 0x04, 2, 0, 0, 0xff, 0x00, 0x01, 0,
};

enum { KEYBOARD_ENDPOINT = 0x83 };

static void
test_configurations(smlm_unit_t *unit)
{
	uint8_t bytes[sizeof(board) + SMLM_USB_INTERFACE_BYTES];
	usb_configuration_t read;

	SMLM_CHECK_EQ(unit, smlm_usb_configuration(board, sizeof(board), 0,
	    KEYBOARD_ENDPOINT, bytes), sizeof(board));
	SMLM_CHECK(unit, memcmp(bytes, board, sizeof(board)) == 0);
	SMLM_CHECK(unit, usb_read(bytes, sizeof(board), &read) == NULL);
	SMLM_CHECK_EQ(unit, read.count, 3);

	for (uint32_t set = 1; set <= SMLM_USB_EVERY_KIND; set++) {
		uint8_t reports[SMLM_USB_REPORT_DESCRIPTOR_MOST];
		const uint32_t report_bytes =
		    smlm_usb_report_descriptor(set, reports);
		const uint32_t count = smlm_usb_configuration(board,
		    sizeof(board), report_bytes, KEYBOARD_ENDPOINT, bytes);
		const char *wrong = usb_read(bytes, count, &read);
		const usb_interface_t *hid = &read.interfaces[3];

		if (wrong != NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, wrong);
			return;
		}
		/* The board's own interfaces stay where they are. */
		SMLM_CHECK_EQ(unit, count, sizeof(bytes));
		SMLM_CHECK_EQ(unit, bytes[4], 4);
		SMLM_CHECK(unit, memcmp(bytes + 5, board + 5,
		    sizeof(board) - 5) == 0);
		SMLM_CHECK_EQ(unit, read.count, 4);
		SMLM_CHECK_EQ(unit, hid->class, 3);
		SMLM_CHECK_EQ(unit, hid->subclass, 0);
		SMLM_CHECK_EQ(unit, hid->protocol, 0);
		SMLM_CHECK_EQ(unit, hid->endpoints, 1);
		SMLM_CHECK_EQ(unit, hid->hid_version, 0x0111);
		SMLM_CHECK_EQ(unit, hid->country, 0);
		SMLM_CHECK_EQ(unit, hid->report_descriptor_bytes, report_bytes);
		SMLM_CHECK_EQ(unit, hid->address, KEYBOARD_ENDPOINT);
		SMLM_CHECK_EQ(unit, hid->transfer, 3);
		SMLM_CHECK_EQ(unit, hid->packet_bytes, 8);
		SMLM_CHECK_EQ(unit, hid->interval, 8);
		/* The HID descriptor lies where the header says, for one who asks. */
		SMLM_CHECK_EQ(unit, bytes[sizeof(board) +
		    SMLM_USB_HID_DESCRIPTOR_AT], SMLM_USB_HID_DESCRIPTOR_BYTES);
		SMLM_CHECK_EQ(unit, bytes[sizeof(board) +
		    SMLM_USB_HID_DESCRIPTOR_AT + 1], 0x21);
	}
}

/* ------------------------------------------------------------- the reader */

/* What the reader has to refuse for the tests above to say anything. */
static void
test_reader_refuses(smlm_unit_t *unit)
{
	static const struct {
		const char	*why;
		uint32_t	 count;
		uint8_t		 bytes[21];
	} bad[] = {
		/* As behind a part that had set them. */
		{ "a field without a page or without its limits", 17,
		    { 5, 1, 9, 6, 0xa1, 1, 0x85, 1,
		    0x75, 8, 0x95, 1, 9, 0x30, 0x81, 2, 0xc0 } },
		{ "a report that ends within a byte", 21,
		    { 5, 1, 9, 6, 0xa1, 1, 0x85, 1, 0x15, 0, 0x25, 1,
		    0x75, 7, 0x95, 1, 9, 0x30, 0x81, 2, 0xc0 } },
		{ "a collection without its end", 20,
		    { 5, 1, 9, 6, 0xa1, 1, 0x85, 1, 0x15, 0, 0x25, 1,
		    0x75, 8, 0x95, 1, 9, 0x30, 0x81, 2 } },
		/* As for a keyboard's lights. */
		{ "a report from the computer", 21,
		    { 5, 1, 9, 6, 0xa1, 1, 0x85, 1, 0x15, 0, 0x25, 1,
		    0x75, 8, 0x95, 1, 9, 0x30, 0x91, 2, 0xc0 } },
		{ "another number of usages than of controls", 21,
		    { 5, 1, 9, 6, 0xa1, 1, 0x85, 1, 0x15, 0, 0x25, 1,
		    0x75, 8, 0x95, 2, 9, 0x30, 0x81, 2, 0xc0 } },
	};
	hid_description_t read;

	for (uint32_t i = 0; i < COUNT(bad); i++) {
		const char *wrong = hid_read(bad[i].bytes, bad[i].count, &read);

		SMLM_CHECK(unit, wrong != NULL && strcmp(wrong, bad[i].why) == 0);
	}
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_every_set),
		SMLM_UNIT_CASE(test_keyboard),
		SMLM_UNIT_CASE(test_media_keys_and_clicks),
		SMLM_UNIT_CASE(test_movement),
		SMLM_UNIT_CASE(test_gamepad),
		SMLM_UNIT_CASE(test_configurations),
		SMLM_UNIT_CASE(test_reader_refuses),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
