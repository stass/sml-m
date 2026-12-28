/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The T-Deck's start over recorded pads, and its table.  The pads are written here again
 * from the maker's table of pins, so that a wrong number in the board's file is seen.
 */

#include "pins.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "start.h"
#include "unit.h"

enum { SUPPLY = 10, SCREEN = 12, CARD = 39, RADIO = 9, LIGHT = 42, PADS = 49 };
/* Of the supply alone, before the first part is driven. */
enum { SETTLED_MS = 100, TICKS_IN_MS = 10 };

typedef enum pad { UNTOUCHED, LOW, HIGH, PULLED_UP } pad_t;

static struct {
	pad_t		pads[PADS];
	uint64_t	now;
	uint64_t	supplied;	/* since when, or 0 */
	int		early;		/* pads high before the supply had settled */
	int		strange;	/* uses that no start has */
	bool		dark;		/* the light was off as the supply came on */
} board;

const uint32_t	smlm_zephyr_tick_hz = 1000 * TICKS_IN_MS;

uint64_t
smlm_zephyr_now(void)
{
	return (board.now);
}

/* The doorbell may end an idle at any time, here after one tick each. */
void
smlm_zephyr_idle_until(uint64_t wake)
{
	if (board.now < wake)
		board.now++;
}

static bool
is_settled(void)
{
	return (board.supplied != 0 &&
	    board.now - board.supplied >= SETTLED_MS * TICKS_IN_MS);
}

static void
set(uint32_t pin, pad_t to)
{
	if (pin >= PADS || board.pads[pin] != UNTOUCHED) {
		board.strange++;
		return;
	}
	if (pin == SUPPLY && to == HIGH) {
		board.supplied = board.now;
		board.dark = board.pads[LIGHT] == LOW;
	} else if (to != LOW && !is_settled()) {
		board.early++;
	}
	board.pads[pin] = to;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	set(pin, high ? HIGH : LOW);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	if (!up || down)
		board.strange++;
	set(pin, PULLED_UP);
}

/* An engine that runs nothing has the port call none of these. */
void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
void		smlm_zephyr_doorbell_ring(void)		{ }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
void		smlm_pin_release(uint32_t pin)		{ (void)pin; }

void
smlm_pin_drive(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

static void
test_start(smlm_unit_t *unit)
{
	board.now = 1;
	smlm_zephyr_start_parts();
	SMLM_CHECK_EQ(unit, board.early, 0);
	SMLM_CHECK_EQ(unit, board.strange, 0);
	SMLM_CHECK(unit, board.dark);
	for (uint32_t pin = 0; pin < PADS; pin++) {
		const pad_t want = pin == SUPPLY || pin == SCREEN || pin == CARD ?
		    HIGH : pin == LIGHT ? LOW : pin == RADIO ? PULLED_UP : UNTOUCHED;

		SMLM_CHECK_EQ(unit, board.pads[pin], want);
	}
}

/* An engine takes the table, and no entry has a pad of the firmware's. */
static void
test_table(smlm_unit_t *unit)
{
	static const uint16_t own[] = { SUPPLY, SCREEN, CARD, LIGHT, 19, 20 };
	alignas(16) static uint8_t arena_bytes[128 * 1024];
	const smlm_arena_t arena = { .base = arena_bytes,
	    .bytes = sizeof(arena_bytes), .memory_class = SMLM_MEMORY_NORMAL };
	const smlm_unit_t *firmware = NULL, *of;
	smlm_config_t config;
	smlm_engine_t *engine;

	SMLM_CHECK(unit, smlm_ready_config(sizeof(arena_bytes), smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, &config));
	SMLM_CHECK(unit, smlm_zephyr_init(&engine, &arena, 1, &config) == SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_board.pin_count, PADS);
	for (uint32_t i = 0; i < smlm_board.unit_count; i++)
		if (smlm_board.units[i].firmware != 0)
			firmware = &smlm_board.units[i];
	SMLM_CHECK(unit, firmware != NULL);
	SMLM_CHECK_EQ(unit, firmware->pin_count, sizeof(own) / sizeof(own[0]));
	for (size_t i = 0; i < firmware->pin_count; i++)
		SMLM_CHECK_EQ(unit, firmware->pins[i], own[i]);
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		of = &smlm_board.units[smlm_board.devices[i].unit];
		for (uint32_t j = 0; j < of->pin_count; j++)
			for (size_t k = 0; k < sizeof(own) / sizeof(own[0]); k++)
				SMLM_CHECK(unit, of->pins[j] != own[k]);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_start),
	SMLM_UNIT_CASE(test_table),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
