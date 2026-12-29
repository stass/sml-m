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
#include "st7789_model.h"

/* The numbers of the kind's operations and of their error cases, in name order. */
enum { OPERATION_ANSWER, OPERATION_EXCHANGE };
enum { ANSWER_EMPTY = 1, ANSWER_UNAVAILABLE };
enum { EXCHANGE_BUSY = 1, EXCHANGE_TOO_LARGE };

/* The most bytes that go either way, as on the boards that have a bus. */
enum { ROOM = 256 };

/* The looks that a late outcome lets pass. */
enum { LATE_LOOKS = 5 };

typedef struct {
	runner_device_state_t	device;
	uint8_t			room[ROOM];
	runner_fates_t		fates;
	uint32_t		wanted;		/* bytes back, by the exchange */
	bool			pending;	/* an outcome waits for its take */
	uint32_t		looks_left;	/* until the outcome is there */
	uint32_t		outcome;	/* 0 or a case of answer */
	bool			line;		/* high */

	st7789_t		chip;
} color_screen_t;

static color_screen_t	screen;

void *
runner_color_screen_of(const runner_device_state_t *held)
{
	screen = (color_screen_t){ .device = *held };
	st7789_power_on(&screen.chip);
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
	screen.chip.wrong |= screen.pending && high != screen.line;
	screen.line = high;
}

/* Puts what is seen from a place on into the room, whose bytes asked for it. */
static void
answer_glass(color_screen_t *s)
{
	const uint32_t column = s->room[1];
	const uint32_t row = (uint32_t)s->room[2] << 8 | s->room[3];
	const bool shown = st7789_shows(&s->chip);

	memset(s->room, 0, s->wanted);
	if (s->wanted > 0)
		s->room[0] = shown;
	for (uint32_t i = 0; shown && 2 * i + 2 < s->wanted; i++) {
		const uint32_t dot = column + i < ST7789_COLUMNS && row < ST7789_ROWS ?
		    st7789_seen(&s->chip, row, column + i) : 0;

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
	for (uint32_t i = 0; i < count; i++)
		st7789_byte(&s->chip, s->line, s->room[i]);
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
		st7789_power_on(&s->chip);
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
