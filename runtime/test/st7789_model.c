/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The chip of st7789_model.h. */

#include "st7789_model.h"

enum { COLUMNS = ST7789_COLUMNS, ROWS = ST7789_ROWS };
enum { FROM_THE_BOTTOM = 0x80, FROM_THE_RIGHT = 0x40, DOWN_FIRST = 0x20,
	BLUE_FIRST = 0x08, OTHER_ORDERS = 0x17 };
enum { FORMAT_AT_POWER_ON = 0x66, SIXTEEN_BITS = 0x55 };
enum { RESET = 0x01, SLEEP = 0x10, WAKE = 0x11, INVERT = 0x21, DARK = 0x28,
	LIGHT = 0x29, SET_COLUMNS = 0x2a, SET_ROWS = 0x2b, WRITE = 0x2c,
	SET_ORDER = 0x36, SET_FORMAT = 0x3a, WRITE_ON = 0x3c };
enum { ANY_NUMBER = ST7789_NUMBERS + 1, NO_COMMAND };

/* What a reset by command puts back. */
static void
put_back(st7789_t *s)
{
	s->unknown = false;
	s->asleep = true;
	s->lit = false;
	s->inverted = false;
	s->columns = (st7789_span_t){ .last = COLUMNS - 1 };
	s->rows = (st7789_span_t){ .last = ROWS - 1 };
	s->full = true;
}

void
st7789_power_on(st7789_t *s)
{
	for (uint32_t i = 0; i < COLUMNS * ROWS; i++)
		s->memory[i / COLUMNS][i % COLUMNS] = (uint16_t)(i * 40503 + 11);
	put_back(s);
	s->command = 0;
	s->number_count = 0;
	s->wrong = false;
	s->format = FORMAT_AT_POWER_ON;
	s->order = 0;
	s->half = false;
}

/* How many numbers a command has, or NO_COMMAND for one of no table. */
static uint32_t
numbers_of(uint8_t command)
{
	switch (command) {
	case 0x00: case RESET: case SLEEP: case WAKE: case 0x12: case 0x13:
	case 0x20: case INVERT: case DARK: case LIGHT: case 0x34: case 0x38:
	case 0x39:
		return (0);
	case 0x26: case 0x35: case SET_ORDER: case SET_FORMAT:
		return (1);
	case 0x37:
		return (2);
	case SET_COLUMNS: case SET_ROWS: case 0x30:
		return (4);
	case 0x33:
		return (6);
	case WRITE: case WRITE_ON: case 0xb0: case 0xb2: case 0xb3: case 0xb7:
	case 0xbb: case 0xc0: case 0xc3: case 0xc4: case 0xc6: case 0xd0:
	case 0xe0: case 0xe1:
		return (ANY_NUMBER);
	default:
		return (NO_COMMAND);
	}
}

static void
obey(st7789_t *s, uint8_t command)
{
	s->command = command;
	s->number_count = 0;
	s->half = false;
	switch (command) {
	case RESET:
		put_back(s);
		break;
	case SLEEP: case WAKE:
		s->asleep = command == SLEEP;
		break;
	case 0x20: case INVERT:
		s->inverted = command == INVERT;
		break;
	case DARK: case LIGHT:
		s->lit = command == LIGHT;
		break;
	case WRITE:
		s->column = s->columns.first;
		s->row = s->rows.first;
		s->full = false;
		break;
	case 0x12: case 0x26: case 0x30: case 0x33: case 0x37: case 0x39:
		s->unknown = true;
		break;
	default:
		s->wrong |= numbers_of(command) == NO_COMMAND;
		s->unknown |= command >= 0xb0;
		break;
	}
}

/* The span that the four numbers state, of so many places where the order is as at power
 * on and of so many where it goes down first. */
static st7789_span_t
span_told(st7789_t *s, uint32_t places, uint32_t places_down)
{
	const uint8_t *n = s->numbers;
	const st7789_span_t span = { .first = (uint32_t)n[0] << 8 | n[1],
	    .last = (uint32_t)n[2] << 8 | n[3] };

	s->unknown |= span.first > span.last ||
	    span.last >= ((s->order & DOWN_FIRST) != 0 ? places_down : places);
	return (span);
}

/* The place in the memory of the next dot, or NULL where the memory has none. */
static uint16_t *
next_place(st7789_t *s)
{
	uint32_t x = (s->order & DOWN_FIRST) != 0 ? s->row : s->column;
	uint32_t y = (s->order & DOWN_FIRST) != 0 ? s->column : s->row;

	if (s->full || x >= COLUMNS || y >= ROWS)
		return (NULL);
	if ((s->order & FROM_THE_RIGHT) != 0)
		x = COLUMNS - 1 - x;
	if ((s->order & FROM_THE_BOTTOM) != 0)
		y = ROWS - 1 - y;
	return (&s->memory[y][x]);
}

static void
take_half_a_dot(st7789_t *s, uint8_t byte)
{
	uint16_t *place;

	s->half = !s->half;
	if (s->half) {
		s->upper_half = byte;
		return;
	}
	place = next_place(s);
	if (place == NULL || s->format != SIXTEEN_BITS) {
		s->unknown = true;
		return;
	}
	*place = (uint16_t)(s->upper_half << 8 | byte);
	if (s->column++ == s->columns.last) {
		s->column = s->columns.first;
		s->full = s->row++ == s->rows.last;
	}
}

static void
take_number(st7789_t *s, uint8_t number)
{
	const uint32_t numbers = numbers_of(s->command);

	if (s->command == WRITE || s->command == WRITE_ON) {
		take_half_a_dot(s, number);
		return;
	}
	if (numbers == ANY_NUMBER)
		return;
	if (numbers == NO_COMMAND || s->number_count == numbers) {
		s->wrong = true;
		return;
	}
	s->numbers[s->number_count++] = number;
	if (s->number_count < numbers)
		return;
	switch (s->command) {
	case SET_COLUMNS:
		s->columns = span_told(s, COLUMNS, ROWS);
		break;
	case SET_ROWS:
		s->rows = span_told(s, ROWS, COLUMNS);
		break;
	case SET_ORDER:
		s->order = number;
		break;
	case SET_FORMAT:
		s->format = number;
		break;
	default:
		break;
	}
}

void
st7789_byte(st7789_t *s, bool line, uint8_t byte)
{
	if (line)
		take_number(s, byte);
	else
		obey(s, byte);
}

bool
st7789_shows(const st7789_t *s)
{
	return (!s->wrong && !s->unknown && !s->asleep && s->lit &&
	    (s->order & OTHER_ORDERS) == 0);
}

uint32_t
st7789_seen(const st7789_t *s, uint32_t row, uint32_t column)
{
	uint32_t dot = s->memory[row][column];

	if (s->inverted)
		dot ^= UINT16_MAX;
	if ((s->order & BLUE_FIRST) != 0)
		dot = (dot & 0x07e0) | dot >> 11 | (dot & 0x1f) << 11;
	return (dot);
}
