/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' display of characters: see runner_lcd.h. */

#include <stdbool.h>
#include <string.h>

#include "runner_lcd.h"

enum { WIRE_LETTER = 0x01, WIRE_READ = 0x02, WIRE_ENABLE = 0x04,
	WIRE_LIGHT = 0x08, WIRES_KIND = WIRE_LETTER | WIRE_READ, WIRES_DATA = 0xf0 };

/* The memory has two lines of 40 places, the second one from 0x40 on. */
enum { LINE_PLACES = 40, SECOND_LINE = 0x40, MEMORY = 0x80 };
enum { GLASS_LINES = 4 };
static const uint8_t glass_lines[GLASS_LINES] = { 0x00, 0x40, 0x14, 0x54 };

static struct {
	uint8_t		wires;
	bool		stuck;
	bool		cut;		/* an exchange ended with E high */
	bool		takes_halves;	/* four wires of data, and not eight */
	bool		has_half;
	uint8_t		upper;		/* the half that it has */
	bool		has_two_lines;
	bool		shows;
	bool		goes_right;	/* to the next place behind a letter */
	bool		moves_glass;	/* and the glass with it */
	bool		in_patterns;	/* letters go to the memory of patterns */
	uint32_t	place;
	uint32_t	moved;		/* the glass, to the right along the lines */
	uint8_t		memory[MEMORY];
} lcd;

void
runner_lcd_power_on(void)
{
	memset(&lcd, 0, sizeof(lcd));
	memset(lcd.memory, '?', sizeof(lcd.memory));
	lcd.wires = 0xff;
	lcd.goes_right = true;
}

/* The place so many behind another one, where each line goes round. */
static uint32_t
place_behind(uint32_t place, uint32_t by)
{
	return ((place & SECOND_LINE) +
	    ((place & (SECOND_LINE - 1)) + by) % LINE_PLACES);
}

/* The next place, where the end of a line leads to the other one. */
static uint32_t
next_place(uint32_t place, bool right)
{
	const uint32_t next = place_behind(place, right ? 1 : LINE_PLACES - 1);
	const bool round = right ? next < place : next > place;

	return (round ? next ^ SECOND_LINE : next);
}

static void
take_letter(uint8_t code)
{
	if (lcd.in_patterns)
		return;
	lcd.memory[lcd.place] = code;
	lcd.place = next_place(lcd.place, lcd.goes_right);
	if (lcd.moves_glass)
		lcd.moved = (lcd.moved + (lcd.goes_right ? 1 : LINE_PLACES - 1)) %
		    LINE_PLACES;
}

/* The highest bit says which command a byte is. */
static void
take_command(uint8_t byte)
{
	if ((byte & 0x80) != 0) {
		lcd.in_patterns = false;
		lcd.place = place_behind(byte & 0x7f, 0);
	} else if ((byte & 0x40) != 0) {
		lcd.in_patterns = true;
	} else if ((byte & 0x20) != 0) {
		lcd.takes_halves = (byte & 0x10) == 0;
		lcd.has_two_lines = (byte & 0x08) != 0;
	} else if ((byte & 0x10) != 0) {
		const bool right = (byte & 0x04) != 0;

		if ((byte & 0x08) != 0)
			lcd.moved = (lcd.moved + (right ? LINE_PLACES - 1 : 1)) %
			    LINE_PLACES;
		else
			lcd.place = next_place(lcd.place, right);
	} else if ((byte & 0x08) != 0) {
		/* With a cursor it is not what a print promises. */
		lcd.shows = (byte & 0x07) == 0x04;
	} else if ((byte & 0x04) != 0) {
		lcd.goes_right = (byte & 0x02) != 0;
		lcd.moves_glass = (byte & 0x01) != 0;
	} else if (byte != 0) {
		lcd.in_patterns = false;
		lcd.place = 0;
		lcd.moved = 0;
		if (byte == 0x01) {
			memset(lcd.memory, ' ', sizeof(lcd.memory));
			lcd.goes_right = true;
		}
	}
}

/*
 * What the wires say where E falls.  Where all eight are read, the lower four are joined to
 * nothing.  A real display pulls them high; here they are low, with which a start has more
 * to put right.
 */
static void
take_wires(uint8_t wires)
{
	uint8_t byte = wires & WIRES_DATA;

	if (lcd.takes_halves && !lcd.has_half) {
		lcd.has_half = true;
		lcd.upper = byte;
		return;
	}
	if (lcd.has_half)
		byte = (uint8_t)(lcd.upper | byte >> 4);
	lcd.has_half = false;
	if ((wires & WIRE_LETTER) != 0)
		take_letter(byte);
	else
		take_command(byte);
}

static void
set_wires(uint8_t wires)
{
	const uint8_t before = lcd.wires, changed = before ^ wires;

	lcd.wires = wires;
	/* A display that was told to speak takes nothing, as it is when it gets its power. */
	if ((changed & WIRE_ENABLE) == 0 || (before & WIRE_READ) != 0)
		return;
	if (lcd.cut) {
		lcd.cut = false;
		take_wires(before);
	} else if ((changed & WIRES_KIND) != 0 ||
	    ((before & WIRE_ENABLE) != 0 && (changed & WIRES_DATA) != 0))
		lcd.stuck = true;
	else if ((before & WIRE_ENABLE) != 0)
		take_wires(before);
}

void
runner_lcd_exchange_cut(const uint8_t *sent, uint32_t count)
{
	for (uint32_t i = 0; i + 1 < count; i++)
		set_wires(sent[i]);
	lcd.cut = (lcd.wires & WIRE_ENABLE) != 0;
}

void
runner_lcd_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
    uint32_t wanted)
{
	if (count == 2 && sent[0] == RUNNER_LCD_GLASS) {
		const uint32_t first = glass_lines[sent[1] % GLASS_LINES];
		const bool lit = lcd.shows && lcd.has_two_lines && !lcd.stuck &&
		    (lcd.wires & WIRE_LIGHT) != 0;

		for (uint32_t i = 0; i < wanted; i++)
			reply[i] = lit ?
			    lcd.memory[place_behind(first, lcd.moved + i)] : 0;
		return;
	}
	for (uint32_t i = 0; i < count; i++)
		set_wires(sent[i]);
	memset(reply, lcd.wires, wanted);
}
