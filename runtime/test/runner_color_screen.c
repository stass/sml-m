/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' color screen: see runner_color_screen.h. */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "runner_color_screen.h"
#include "runner_sensor.h"
#include "runner_streams.h"

/* The numbers of the kind's operations and of their error cases, in name order. */
enum { OPERATION_ANSWER, OPERATION_EXCHANGE };
enum { ANSWER_EMPTY = 1, ANSWER_UNAVAILABLE };
enum { EXCHANGE_BUSY = 1, EXCHANGE_TOO_LARGE };

/* The most bytes that go either way, as on the boards that have a bus. */
enum { ROOM = 256 };

/* The looks that a late outcome lets pass. */
enum { LATE_LOOKS = 5 };

enum { COLUMNS = 240, ROWS = 320 };
enum { FROM_THE_BOTTOM = 0x80, FROM_THE_RIGHT = 0x40, DOWN_FIRST = 0x20,
	BLUE_FIRST = 0x08, OTHER_ORDERS = 0x17 };
enum { FORMAT_AT_POWER_ON = 0x66, SIXTEEN_BITS = 0x55 };
enum { RESET = 0x01, SLEEP = 0x10, WAKE = 0x11, INVERT = 0x21, DARK = 0x28,
	LIGHT = 0x29, SET_COLUMNS = 0x2a, SET_ROWS = 0x2b, WRITE = 0x2c,
	SET_ORDER = 0x36, SET_FORMAT = 0x3a, WRITE_ON = 0x3c };
enum { MOST_NUMBERS = 6, ANY_NUMBER, NO_COMMAND };

typedef struct {
	uint32_t	first, last;
} span_t;

typedef struct {
	runner_device_state_t	device;
	uint8_t			room[ROOM];
	runner_fates_t		fates;
	uint32_t		wanted;		/* bytes back, by the exchange */
	bool			pending;	/* an outcome waits for its take */
	uint32_t		looks_left;	/* until the outcome is there */
	uint32_t		outcome;	/* 0 or a case of answer */
	bool			line;		/* high */

	uint16_t		memory[ROWS][COLUMNS];
	uint8_t			command;	/* the last one */
	uint8_t			numbers[MOST_NUMBERS];
	uint32_t		number_count;
	bool			wrong;		/* until a power cut, what the chip does */
	bool			unknown;	/* until a reset, what is seen */
	bool			asleep;
	bool			lit;
	bool			inverted;
	uint8_t			format;
	uint8_t			order;
	span_t			columns, rows;	/* in the chip's order */
	uint32_t		column, row;	/* of the next dot */
	bool			full;		/* the window has all its dots */
	uint8_t			upper_half;	/* of a dot whose lower half is to come */
	bool			half;
} color_screen_t;

static color_screen_t	screen;

/* What a reset by command puts back. */
static void
put_back(color_screen_t *s)
{
	s->unknown = false;
	s->asleep = true;
	s->lit = false;
	s->inverted = false;
	s->columns = (span_t){ .last = COLUMNS - 1 };
	s->rows = (span_t){ .last = ROWS - 1 };
	s->full = true;
}

static void
power_on(color_screen_t *s)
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

void *
runner_color_screen_of(const runner_device_state_t *held)
{
	screen = (color_screen_t){ .device = *held };
	power_on(&screen);
	return (&screen);
}

void
runner_color_screen_reset(void *state, uint32_t end)
{
	color_screen_t *s = state;

	(void)end;
	s->device.out = false;
	s->pending = false;
}

void
runner_color_screen_line(bool high)
{
	screen.wrong |= screen.pending && high != screen.line;
	screen.line = high;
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
obey(color_screen_t *s, uint8_t command)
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
static span_t
span_told(color_screen_t *s, uint32_t places, uint32_t places_down)
{
	const uint8_t *n = s->numbers;
	const span_t span = { .first = (uint32_t)n[0] << 8 | n[1],
	    .last = (uint32_t)n[2] << 8 | n[3] };

	s->unknown |= span.first > span.last ||
	    span.last >= ((s->order & DOWN_FIRST) != 0 ? places_down : places);
	return (span);
}

/* The place in the memory of the next dot, or NULL where the memory has none. */
static uint16_t *
next_place(color_screen_t *s)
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
take_half_a_dot(color_screen_t *s, uint8_t byte)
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
take_number(color_screen_t *s, uint8_t number)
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

/* A dot of the memory as it is seen. */
static uint32_t
seen(const color_screen_t *s, uint32_t row, uint32_t column)
{
	uint32_t dot = s->memory[row][column];

	if (s->inverted)
		dot ^= UINT16_MAX;
	if ((s->order & BLUE_FIRST) != 0)
		dot = (dot & 0x07e0) | dot >> 11 | (dot & 0x1f) << 11;
	return (dot);
}

/* Puts what is seen from a place on into the room, whose bytes asked for it. */
static void
answer_glass(color_screen_t *s)
{
	const uint32_t column = s->room[1];
	const uint32_t row = (uint32_t)s->room[2] << 8 | s->room[3];
	const bool shown = !s->wrong && !s->unknown && !s->asleep && s->lit &&
	    (s->order & OTHER_ORDERS) == 0;

	memset(s->room, 0, s->wanted);
	if (s->wanted > 0)
		s->room[0] = shown;
	for (uint32_t i = 0; shown && 2 * i + 2 < s->wanted; i++) {
		const uint32_t dot = column + i < COLUMNS && row < ROWS ?
		    seen(s, row, column + i) : 0;

		s->room[2 * i + 1] = (uint8_t)(dot >> 8);
		s->room[2 * i + 2] = (uint8_t)dot;
	}
}

static uint64_t
exchange_open(void *state, uint32_t count, uint32_t b, uint32_t c,
    smlm_lent_t *lent)
{
	color_screen_t *s = state;
	const uint32_t status = s->device.out || s->pending ? EXCHANGE_BUSY :
	    count > ROOM ? EXCHANGE_TOO_LARGE : 0;

	(void)b;
	(void)c;
	runner_print_act(&s->device, "opened", OPERATION_EXCHANGE);
	printf(" %" PRId32, (int32_t)count);
	if (status != 0) {
		printf(" = declined %" PRIu32 "\n", status);
		return (status);
	}
	s->wanted = count;
	s->device.out = true;
	memset(s->room, 0xee, sizeof(s->room));
	*lent = (smlm_lent_t){ .room = s->room, .length = ROOM };
	printf(" = room %d\n", ROOM);
	return (0);
}

/* The first bytes of the room reach the chip, whose reply is zeros. */
static void
take(color_screen_t *s, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++) {
		if (s->line)
			take_number(s, s->room[i]);
		else
			obey(s, s->room[i]);
	}
	memset(s->room, 0, s->wanted);
}

static void
exchange_close(void *state, uint32_t count)
{
	color_screen_t *s = state;
	const uint8_t first = !s->line && count > 0 ? s->room[0] : 0;
	uint32_t fate = FATE_WHOLE;

	s->device.out = false;
	runner_print_act(&s->device, "closed", OPERATION_EXCHANGE);
	runner_print_bytes("sent", s->room, count);
	s->pending = true;
	if (first == RUNNER_COLOR_FATES)
		runner_fates_told(&s->fates, s->room + 1, count - 1);
	else
		fate = runner_next_fate(&s->fates);
	s->looks_left = fate == FATE_LATE ? LATE_LOOKS : 0;
	s->outcome = fate == FATE_BUS_FAILED ? ANSWER_UNAVAILABLE : 0;
	if (first == RUNNER_COLOR_GLASS && count == 4)
		answer_glass(s);
	else if (first == RUNNER_COLOR_POWER_CUT)
		power_on(s);
	else if (first != RUNNER_COLOR_FATES)
		take(s, s->outcome == 0 || count == 0 ? count : count - 1);
	smlm_device_ready(s->device.ready);
}

static void
exchange_discard(void *state)
{
	color_screen_t *s = state;

	s->device.out = false;
	runner_print_act(&s->device, "closed", OPERATION_EXCHANGE);
	puts(" nothing");
}

static uint64_t
answer_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	color_screen_t *s = state;
	uint32_t status = s->outcome;

	(void)a;
	(void)b;
	(void)c;
	runner_print_act(&s->device, "opened", OPERATION_ANSWER);
	if (s->device.out || !s->pending) {
		status = ANSWER_EMPTY;
	} else if (s->looks_left > 0) {
		s->looks_left--;
		smlm_device_ready(s->device.ready);
		status = ANSWER_EMPTY;
	}
	if (status != 0) {
		if (status != ANSWER_EMPTY)
			s->pending = false;
		printf(" = declined %" PRIu32 "\n", status);
		return (status);
	}
	s->device.out = true;
	*lent = (smlm_lent_t){ .bytes = s->room, .length = s->wanted };
	runner_print_bytes("= lent", s->room, s->wanted);
	return (0);
}

static void
answer_close(void *state, uint32_t count)
{
	color_screen_t *s = state;

	(void)count;
	s->device.out = false;
	s->pending = false;
	runner_print_act(&s->device, "closed", OPERATION_ANSWER);
	puts(" whole");
}

const smlm_scope_t runner_color_screen_scopes[] = {
	[OPERATION_ANSWER] = { .open = answer_open, .close = answer_close },
	[OPERATION_EXCHANGE] = { .open = exchange_open,
	    .close = exchange_close, .discard = exchange_discard } };
