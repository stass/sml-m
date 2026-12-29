/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The chip of the runners' screen: see runner_screen.h. */

#include <stdbool.h>
#include <string.h>

#include "runner_screen.h"

enum { COLUMNS = 128, PAGES = 8, ROWS = 8 * PAGES };
enum { MOST_VALUES = 6 };
enum { COMMANDS = 0x00, PICTURE = 0x40, STATUS_DARK = 0x40, STATUS_REST = 0x03 };
enum { TO_THE_RIGHT, DOWN, IN_ONE_PAGE };
enum { PINS = 0x12, PUMP = 0x14 };

typedef struct {
	uint8_t		memory[PAGES][COLUMNS];
	uint8_t		command[1 + MOST_VALUES];	/* that is not whole yet */
	uint32_t	command_bytes;
	bool		wrong;			/* a byte that no table has came */
	bool		open[UINT8_MAX + 1];	/* what a command sets, by a value that is in none */
	bool		lit;
	bool		pumped;			/* lit by the chip's own voltage */
	bool		scrolls;
	bool		inverse;
	bool		all_on;
	bool		columns_turned;
	bool		rows_turned;
	uint32_t	mode;
	uint32_t	column, first_column, last_column;
	uint32_t	page, first_page, last_page;
	uint32_t	last_row, offset, start_line;
	uint32_t	pins, pump, contrast;
} screen_t;

static screen_t	screens[RUNNER_SCREENS];

/* What the memory holds that nobody wrote, or that moved. */
static void
fill_with_noise(screen_t *s)
{
	for (uint32_t i = 0; i < sizeof(s->memory); i++)
		s->memory[i / COLUMNS][i % COLUMNS] = (uint8_t)(i * 37 + 11);
}

void
runner_screen_power_on(uint32_t which)
{
	screens[which] = (screen_t){ .mode = IN_ONE_PAGE, .last_column = COLUMNS - 1,
	    .last_page = PAGES - 1, .last_row = ROWS - 1, .pins = PINS,
	    .contrast = 0x7f };
	fill_with_noise(&screens[which]);
}

/* The values behind a command's first byte; more than there are for one that is none. */
static uint32_t
values_of(uint8_t first)
{
	if (first <= 0x1f || (first >= 0x40 && first <= 0x7f) ||
	    (first >= 0xb0 && first <= 0xb7))
		return (0);
	switch (first) {
	case 0x2e: case 0x2f:
	case 0xa0: case 0xa1: case 0xa4: case 0xa5: case 0xa6: case 0xa7:
	case 0xae: case 0xaf: case 0xc0: case 0xc8: case 0xe3:
		return (0);
	case 0x20: case 0x81: case 0x8d: case 0xa8: case 0xd3: case 0xd5:
	case 0xd9: case 0xda: case 0xdb:
		return (1);
	case 0x21: case 0x22: case 0xa3:
		return (2);
	case 0x29: case 0x2a:
		return (5);
	case 0x26: case 0x27:
		return (6);
	default:
		return (MOST_VALUES + 1);
	}
}

/* The bits of a command's values that the tables do not leave open. */
static uint8_t
bits_that_count(uint8_t first)
{
	switch (first) {
	case 0x20:
		return (0x03);
	case 0x21:
		return (0x7f);
	case 0x22:
		return (0x07);
	case 0xa8: case 0xd3:
		return (0x3f);
	default:
		return (0xff);
	}
}

/* Whether the tables let a command have its values. */
static bool
values_fit(const uint8_t *command)
{
	const uint8_t a = command[1], b = command[2];

	switch (command[0]) {
	case 0x20:
		return (a <= IN_ONE_PAGE);
	case 0x21:
		return (a <= b);
	case 0x22:
		return (a <= b);
	case 0x8d:
		return (a == 0x10 || a == PUMP);
	case 0xa8:
		return (a >= 15);
	case 0xd9:
		return ((a & 0x0f) != 0 && (a & 0xf0) != 0);
	case 0xda:
		return ((a & ~0x30) == 0x02);
	case 0xdb:
		return (a == 0x00 || a == 0x20 || a == 0x30);
	default:
		return (true);
	}
}

static void
obey(screen_t *s, const uint8_t *command)
{
	const uint8_t first = command[0], a = command[1], b = command[2];

	if (first >= 0x40 && first <= 0x7f)
		s->start_line = first & 0x3f;
	if (s->mode == IN_ONE_PAGE && first <= 0x0f)
		s->column = (s->column & 0xf0) | first;
	else if (s->mode == IN_ONE_PAGE && first <= 0x1f)
		s->column = (s->column & 0x0f) | (first & 0x07u) << 4;
	else if (s->mode == IN_ONE_PAGE && first >= 0xb0 && first <= 0xb7)
		s->page = first & 0x07;
	switch (first) {
	case 0x20:
		s->mode = a;
		break;
	case 0x21:
		s->column = s->first_column = a;
		s->last_column = b;
		break;
	case 0x22:
		s->page = s->first_page = a;
		s->last_page = b;
		break;
	case 0x2e:
		if (s->scrolls)
			fill_with_noise(s);
		s->scrolls = false;
		break;
	case 0x2f:
		s->scrolls = true;
		break;
	case 0x81:
		s->contrast = a;
		break;
	case 0x8d:
		s->pump = a;
		break;
	case 0xa0: case 0xa1:
		s->columns_turned = first == 0xa1;
		break;
	case 0xa4: case 0xa5:
		s->all_on = first == 0xa5;
		break;
	case 0xa6: case 0xa7:
		s->inverse = first == 0xa7;
		break;
	case 0xa8:
		s->last_row = a;
		break;
	case 0xae: case 0xaf:
		s->lit = first == 0xaf;
		s->pumped = s->lit && s->pump == PUMP;
		break;
	case 0xc0: case 0xc8:
		s->rows_turned = first == 0xc8;
		break;
	case 0xd3:
		s->offset = a;
		break;
	case 0xda:
		s->pins = a;
		break;
	default:
		break;
	}
}

static void
take_command_byte(screen_t *s, uint8_t byte)
{
	uint32_t values;

	s->command[s->command_bytes] = s->command_bytes == 0 ? byte :
	    byte & bits_that_count(s->command[0]);
	s->command_bytes++;
	values = values_of(s->command[0]);
	if (values > MOST_VALUES) {
		s->wrong = true;
		s->command_bytes = 0;
	} else if (s->command_bytes == 1 + values) {
		const bool fit = values_fit(s->command);

		if (fit)
			obey(s, s->command);
		s->open[s->command[0]] = !fit;
		s->command_bytes = 0;
	}
}

/* Moves to the next column of the window; true behind the last. */
static bool
next_column(screen_t *s)
{
	const bool last = s->column == s->last_column;

	s->column = last ? s->first_column : (s->column + 1) % COLUMNS;
	return (last);
}

static bool
next_page(screen_t *s)
{
	const bool last = s->page == s->last_page;

	s->page = last ? s->first_page : (s->page + 1) % PAGES;
	return (last);
}

static void
take_picture_byte(screen_t *s, uint8_t byte)
{
	s->memory[s->page][s->column] = byte;
	switch (s->mode) {
	case TO_THE_RIGHT:
		if (next_column(s))
			(void)next_page(s);
		break;
	case DOWN:
		if (next_page(s))
			(void)next_column(s);
		break;
	default:
		s->column = (s->column + 1) % COLUMNS;
		break;
	}
}

/* Whether nothing says how the chip shows its memory. */
static bool
is_unknown(const screen_t *s)
{
	bool unknown = s->wrong;

	for (size_t i = 0; i < sizeof(s->open) / sizeof(s->open[0]); i++)
		unknown |= s->open[i];
	return (unknown);
}

/* Whether a person sees light at a dot, from the left and the top. */
static bool
is_light(const screen_t *s, uint32_t x, uint32_t y)
{
	const uint32_t column = s->columns_turned ? x : COLUMNS - 1 - x;
	const uint32_t line = s->rows_turned ? y : ROWS - 1 - y;
	const uint32_t row = (line + s->start_line + s->offset) % ROWS;

	if (!s->pumped || s->scrolls || s->pins != PINS ||
	    s->contrast == 0 || y > s->last_row)
		return (false);
	return (s->all_on ||
	    ((s->memory[row / 8][column] >> row % 8 & 1) != 0) != s->inverse);
}

static uint8_t
glass(const screen_t *s, uint32_t page, uint32_t column)
{
	uint8_t byte = 0;

	if (is_unknown(s))
		return (0);
	for (uint32_t bit = 0; bit < 8; bit++)
		if (is_light(s, column, 8 * page + bit))
			byte |= (uint8_t)(1u << bit);
	return (byte);
}

void
runner_screen_exchange(uint32_t which, const uint8_t *sent, uint32_t count,
    uint8_t *reply, uint32_t wanted)
{
	screen_t *s = &screens[which];
	const uint8_t first = count == 0 ? COMMANDS : sent[0];

	if (first == RUNNER_GLASS && count == 3) {
		const uint32_t page = sent[1] % PAGES, column = sent[2];

		for (uint32_t i = 0; i < wanted; i++)
			reply[i] = glass(s, page, (column + i) % COLUMNS);
		return;
	}
	if (first == RUNNER_POWER_CUT) {
		runner_screen_power_on(which);
	} else if (first == COMMANDS) {
		for (uint32_t i = 1; i < count; i++)
			take_command_byte(s, sent[i]);
	} else if (first == PICTURE) {
		for (uint32_t i = 1; i < count; i++)
			take_picture_byte(s, sent[i]);
	} else {
		s->wrong = true;
	}
	memset(reply, STATUS_REST | (s->lit ? 0 : STATUS_DARK), wanted);
}
