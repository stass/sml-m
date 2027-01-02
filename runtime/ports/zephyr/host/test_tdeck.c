/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The T-Deck's start over recorded pads, and its table.  The pads are written here again
 * from the maker's table of pins, so that a wrong number in the board's file is seen.
 */

#include <string.h>

#include "board.h"
#include "i2c.h"
#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "start.h"
#include "unit.h"

enum { SUPPLY = 10, SCREEN = 12, CARD = 39, RADIO = 9, LIGHT = 42, PADS = 49 };
/* The amplifier's: the clock of the bits, that of the words, and the data. */
static const uint16_t amplifier[] = { 7, 5, 6 };
/* The microphones' converter's: its own clock, that of the bits, that of the words, the data. */
static const uint16_t converter[] = { 48, 47, 21, 14 };
/* Of the supply alone, before the first part is driven. */
enum { SETTLED_MS = 100, TICKS_IN_MS = 10 };

/*
 * The trackball as the maker wired it, and the least of the pulls that a part bears, of which
 * up is the greatest.
 */
static const struct {
	const char	*name;
	uint32_t	 pad;
	uint32_t	 least_pull;
} ball[] = {
	{ "TRACKBALL_UP", 3, SMLM_KINDS_WORD_Pin_input_pull_none },
	{ "TRACKBALL_DOWN", 15, SMLM_KINDS_WORD_Pin_input_pull_none },
	{ "TRACKBALL_LEFT", 1, SMLM_KINDS_WORD_Pin_input_pull_none },
	{ "TRACKBALL_RIGHT", 2, SMLM_KINDS_WORD_Pin_input_pull_none },
	{ "TRACKBALL_PRESS", 0, SMLM_KINDS_WORD_Pin_input_pull_up },
};

typedef enum pad { UNTOUCHED, LOW, HIGH, PULLED_UP } pad_t;

static struct {
	pad_t		pads[PADS];
	uint64_t	now;
	uint64_t	supplied;	/* since when, or 0 */
	int		early;		/* pads high before the supply had settled */
	int		strange;	/* uses that no start has */
	bool		dark;		/* the light was off as the supply came on */
	int		turned_off;	/* the converter, with its supply settled */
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

void
smlm_tdeck_converter_off(void)
{
	board.turned_off += is_settled() ? 1 : 0;
}

/* An engine that runs nothing has the port call none of these. */
void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
void		smlm_zephyr_doorbell_ring(void)		{ }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
void		smlm_zephyr_pin_release(uint32_t pin)	{ (void)pin; }
bool		smlm_zephyr_pin_high(uint32_t pin)	{ (void)pin; return (true); }
void		smlm_zephyr_pin_forget(uint32_t pin)	{ (void)pin; }

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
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
	SMLM_CHECK_EQ(unit, board.turned_off, 1);
	for (uint32_t pin = 0; pin < PADS; pin++) {
		const pad_t want = pin == SUPPLY || pin == SCREEN || pin == CARD ||
		    pin == RADIO ? HIGH : pin == LIGHT ? LOW : UNTOUCHED;

		SMLM_CHECK_EQ(unit, board.pads[pin], want);
	}
}

/* An engine takes the table, and no entry has a pad of the firmware's. */
static void
test_table(smlm_unit_t *unit)
{
	static const uint16_t own[] = { SUPPLY, CARD, 19, 20 };
	alignas(16) static uint8_t arena_bytes[128 * 1024];
	const smlm_arena_t arena = { .base = arena_bytes,
	    .bytes = sizeof(arena_bytes), .memory_class = SMLM_MEMORY_NORMAL };
	const smlm_unit_t *firmware = NULL, *of;
	smlm_config_t config;
	smlm_engine_t *engine;

	SMLM_CHECK(unit, smlm_ready_config(sizeof(arena_bytes), smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, &config));
	SMLM_CHECK(unit, smlm_zephyr_init(&engine, &arena, 1, &config,
	    SMLM_ZEPHYR_CHANCE_STATED) == SMLM_OK);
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

/*
 * Each part of the trackball has one entry, and its pad no other: an input that tells of a
 * change, with the pulls that the part bears.
 */
static void
test_trackball(smlm_unit_t *unit)
{
	const int64_t up[] = { SMLM_KINDS_WORD_Pin_input_pull_up };

	for (size_t i = 0; i < sizeof(ball) / sizeof(ball[0]); i++) {
		const smlm_device_t *entry = NULL;
		const smlm_range_t *pull;

		for (uint32_t j = 0; j < smlm_board.device_count; j++) {
			const smlm_unit_t *of =
			    &smlm_board.units[smlm_board.devices[j].unit];

			for (uint32_t k = 0; k < of->pin_count; k++) {
				if (of->pins[k] != ball[i].pad)
					continue;
				SMLM_CHECK(unit, entry == NULL);
				entry = &smlm_board.devices[j];
			}
		}
		SMLM_CHECK(unit, entry != NULL);
		SMLM_CHECK(unit, strcmp(entry->name, ball[i].name) == 0);
		SMLM_CHECK(unit, entry->kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input]);
		SMLM_CHECK_EQ(unit, smlm_board.units[entry->unit].pin_count, 1);
		SMLM_CHECK(unit, entry->ready != NULL);
		pull = &entry->admits[SMLM_KINDS_PARAMETER_Pin_input_pull];
		SMLM_CHECK_EQ(unit, pull->least, ball[i].least_pull);
		SMLM_CHECK_EQ(unit, pull->greatest, SMLM_KINDS_WORD_Pin_input_pull_up);
		entry->configure(entry->state, entry->ready, NULL, up, NULL,
		    entry->ends[0]);
		SMLM_CHECK_EQ(unit, board.pads[ball[i].pad], PULLED_UP);
	}
}

/*
 * The screen's two outputs have one end each, by which no command line changes under an
 * exchange that is still on the wire, and no light stays on behind a program.
 */
static void
test_screen(smlm_unit_t *unit)
{
	static const struct {
		const char	*name;
		uint32_t	 pad, end;
	} outputs[] = { { "SCREEN_DC", 11, SMLM_KINDS_END_Pin_output_hold },
		{ "BACKLIGHT", LIGHT, SMLM_KINDS_END_Pin_output_low } };

	for (size_t i = 0; i < sizeof(outputs) / sizeof(outputs[0]); i++) {
		const smlm_device_t *entry = NULL;

		for (uint32_t j = 0; j < smlm_board.device_count; j++)
			if (strcmp(smlm_board.devices[j].name, outputs[i].name) == 0)
				entry = &smlm_board.devices[j];
		SMLM_CHECK(unit, entry != NULL);
		SMLM_CHECK_EQ(unit, smlm_board.units[entry->unit].pins[0], outputs[i].pad);
		SMLM_CHECK_EQ(unit, entry->end_count, 1);
		SMLM_CHECK_EQ(unit, entry->ends[0], outputs[i].end);
	}
}

/*
 * One entry is the bus inside the board, for the keyboard alone and at the slow clock,
 * with a room that is below the frame that would open an update of the keyboard's firmware
 * even behind all that its controller's memory holds.
 */
static void
test_internal(smlm_unit_t *unit)
{
	enum { DATA = 18, CLOCK = 8, KEYBOARD = 0x55, MEMORY = 32,
	    UPDATE_BYTES = 41 };
	const smlm_device_t *bus = NULL;

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (strcmp(smlm_board.devices[i].name, "INTERNAL") == 0)
			bus = &smlm_board.devices[i];
	SMLM_CHECK(unit, bus != NULL);
	SMLM_CHECK_EQ(unit, smlm_board.units[bus->unit].pins[0], DATA);
	SMLM_CHECK_EQ(unit, smlm_board.units[bus->unit].pins[1], CLOCK);
	SMLM_CHECK_EQ(unit, bus->admits[0].least, KEYBOARD);
	SMLM_CHECK_EQ(unit, bus->admits[0].greatest, KEYBOARD);
	SMLM_CHECK_EQ(unit, bus->range_counts[1], 1);
	SMLM_CHECK_EQ(unit, bus->admits[1].greatest, SMLM_I2C_SLOW);
	SMLM_CHECK(unit, bus->storage.fixed + MEMORY < sizeof(smlm_bus_client_t) + UPDATE_BYTES);
}

/* The pads are one entry's, in their order, and nothing else's. */
static void
check_pads(smlm_unit_t *unit, const uint16_t pads[], uint32_t count, const char *name,
    uint32_t kind)
{
	uint32_t found = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const entry = &smlm_board.devices[i];
		const smlm_unit_t *const of = &smlm_board.units[entry->unit];
		uint32_t same = 0;

		for (uint32_t j = 0; j < of->pin_count; j++)
			for (uint32_t k = 0; k < count; k++)
				same += of->pins[j] == pads[k];
		if (same == 0)
			continue;
		found++;
		SMLM_CHECK(unit, strcmp(entry->name, name) == 0);
		SMLM_CHECK(unit, entry->kind == &smlm_kinds_table[kind]);
		SMLM_CHECK_EQ(unit, of->pin_count, count);
		SMLM_CHECK(unit, memcmp(of->pins, pads, count * sizeof(pads[0])) == 0);
	}
	SMLM_CHECK_EQ(unit, found, 1);
}

static void
test_speaker(smlm_unit_t *unit)
{
	check_pads(unit, amplifier, sizeof(amplifier) / sizeof(amplifier[0]), "SPEAKER",
	    SMLM_KINDS_KIND_Samples_output);
}

static void
test_microphone(smlm_unit_t *unit)
{
	check_pads(unit, converter, sizeof(converter) / sizeof(converter[0]), "MICROPHONE",
	    SMLM_KINDS_KIND_Samples_input);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_start),
	SMLM_UNIT_CASE(test_table),
	SMLM_UNIT_CASE(test_trackball),
	SMLM_UNIT_CASE(test_screen),
	SMLM_UNIT_CASE(test_internal),
	SMLM_UNIT_CASE(test_speaker),
	SMLM_UNIT_CASE(test_microphone),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
