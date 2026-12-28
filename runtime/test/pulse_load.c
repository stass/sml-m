/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A recorder of timed pulses in the table of a board, under the engine: a program that
 * names no line has no byte for it, one that names a line has the storage of that one
 * place, and the driver is handed the line with both of its pads, or with its own alone,
 * which is then the only one that it holds.
 */

#include <stdlib.h>

#include "container_samples.h"
#include "defs.h"
#include "place_load.h"
#include "pulse.h"
#include "smlm_fake.h"
#include "smlm_kind_Pin_input.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kinds.h"
#include "smlm_kinds_fake.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* --------------------------------------------------------------- a board */

/* The recorder's places. */
enum { LINES = 3 };

/*
 * A pad that is listened to is there as an output and as an input.  The recorder is the
 * last entry, so that a table can leave it out.
 */
enum { LED, GP14, GP14_IN, GP15, GP17, GP17_IN, GP18, PULSES, ENTRIES };

static smlm_bus_t unit_of_lines;
static smlm_ready_t ready[LINES];
static smlm_fake_t pads[PULSES];

/* The lines that the driver configured, in their order. */
static const smlm_pulse_line_t *attached[LINES];
static uint32_t attachments;

static void
attach(smlm_pulse_line_t *line)
{
	if (attachments < LINES)
		attached[attachments] = line;
	attachments++;
}

static uint32_t
lock(smlm_bus_t *unit SMLM_UNUSED)
{
	return (0);
}

static void
unlock(smlm_bus_t *unit SMLM_UNUSED, uint32_t before SMLM_UNUSED)
{
}

static void
start(smlm_bus_t *unit SMLM_UNUSED, const smlm_bus_client_t *client SMLM_UNUSED)
{
	/* No program here asks for an exchange. */
	abort();
}

static const smlm_bus_driver_t recorder = { .start = start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm,
	.lock = lock, .unlock = unlock };

static const uint8_t output_ends[] = { SMLM_KINDS_END_Pin_output_release,
	SMLM_KINDS_END_Pin_output_low };
static const uint8_t input_ends[] = { SMLM_KINDS_END_Pin_input_release };
static const smlm_range_t pulls[] = { {
	SMLM_KINDS_LEAST_Pin_input_pull, SMLM_KINDS_GREATEST_Pin_input_pull } };

#define	OUTPUT(id, printed)						\
	[id] = { .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output],	\
	    .calls = smlm_kinds_fake_Pin_output, .reset = smlm_fake_reset, \
	    .configure = smlm_fake_configure, .state = &pads[id],	\
	    .name = (printed), .ends = output_ends,			\
	    .end_count = COUNT(output_ends), .unit = (id), .places = 1 }
#define	INPUT(id, printed)						\
	[id] = { .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input],	\
	    .calls = smlm_kinds_fake_Pin_input, .reset = smlm_fake_reset, \
	    .configure = smlm_fake_configure, .state = &pads[id],	\
	    .name = (printed), .admits = pulls, .ends = input_ends,	\
	    .end_count = COUNT(input_ends), .unit = (id), .places = 1 }

static smlm_device_t entries[ENTRIES] = { OUTPUT(LED, "LED"),
	OUTPUT(GP14, "GP14"), INPUT(GP14_IN, "GP14"), OUTPUT(GP15, "GP15"),
	OUTPUT(GP17, "GP17"), INPUT(GP17_IN, "GP17"), OUTPUT(GP18, "GP18"),
	[PULSES] = SMLM_PULSE_ENTRY(PULSES, "PULSES", &unit_of_lines, attach,
	    LINES, ready) };

static const uint16_t pins[] = { 25, 14, 15, 17, 18 };
static const smlm_unit_t units[ENTRIES] = {
	[LED] = { .pins = &pins[0], .pin_count = 1 },
	[GP14] = { .pins = &pins[1], .pin_count = 1 },
	[GP14_IN] = { .pins = &pins[1], .pin_count = 1 },
	[GP15] = { .pins = &pins[2], .pin_count = 1 },
	[GP17] = { .pins = &pins[3], .pin_count = 1 },
	[GP17_IN] = { .pins = &pins[3], .pin_count = 1 },
	[GP18] = { .pins = &pins[4], .pin_count = 1 } };

/* The board, and the same without the recorder. */
static const smlm_board_t with_recorder = { .devices = entries, .units = units,
	.device_count = ENTRIES, .unit_count = ENTRIES, .pin_count = 30 };
static const smlm_board_t without_recorder = { .devices = entries,
	.units = units, .device_count = PULSES, .unit_count = PULSES,
	.pin_count = 30 };

/* ----------------------------------------------------------- an app's lines */

/* The pads' names stand one behind the other, the line's first; one left out is empty. */
#define	ASK_LINE(name, line, trigger)					\
	{ .field = (name), .asked = "PULSES",				\
	    .end = SMLM_KINDS_END_Pulse_line_finish,			\
	    .values = (const int64_t[]){				\
		[SMLM_KINDS_PARAMETER_Pulse_line_line] =		\
		    SMLM_SAMPLE_STRING(sizeof(line) - 1),		\
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] =		\
		    SMLM_SAMPLE_STRING(sizeof(trigger) - 1) },		\
	    .value_count = SMLM_KINDS_PARAMETERS_Pulse_line,		\
	    .strings = (const uint8_t *)(line trigger),			\
	    .strings_bytes = sizeof(line trigger) - 1 }
static_assert(SMLM_KINDS_PARAMETER_Pulse_line_line <
    SMLM_KINDS_PARAMETER_Pulse_line_trigger);

static const smlm_sample_need_t needs[] = {
	{ .field = "led", .asked = "LED",
	    .end = SMLM_KINDS_END_Pin_output_low },
	ASK_LINE("sonar", "GP14", "GP15"), ASK_LINE("climate", "GP17", ""),
	{ .field = "lamp", .asked = "GP18",
	    .end = SMLM_KINDS_END_Pin_output_low } };
static const uint32_t kinds[COUNT(needs)] = { SMLM_KINDS_KIND_Pin_output,
	SMLM_KINDS_KIND_Pulse_line, SMLM_KINDS_KIND_Pulse_line,
	SMLM_KINDS_KIND_Pin_output };
static const smlm_place_lines_t lines = { .needs = needs, .kinds = kinds };

/* The recorder is new, with none of its lines attached. */
static void
renew(void)
{
#ifdef TEST_PULSE_SEED_PLACES_TOGETHER
	/* Seeded fault: a line takes the storage of every place. */
	entries[PULSES].storage.fixed = LINES * sizeof(smlm_pulse_line_t);
#endif
	attachments = 0;
	unit_of_lines = (smlm_bus_t)SMLM_BUS_UNTIMED(&recorder);
}

/* --------------------------------------------------------------- the tests */

/*
 * The engine's tables and an app that names no line take the same of an arena whether
 * the board has the recorder or not.
 */
static void
test_no_line_no_byte(smlm_unit_t *unit)
{
	renew();
	smlm_place_unnamed_is_free(unit, &with_recorder, &without_recorder,
	    &lines);
}

/* A line takes the storage of one place: the unit's slot, a word and the room. */
static void
test_line_takes_its_place(smlm_unit_t *unit)
{
	const size_t state = sizeof(smlm_bus_client_t) + sizeof(uint32_t) + 168;
	const size_t align = alignof(smlm_pulse_line_t);

	renew();
	SMLM_CHECK_EQ(unit, sizeof(smlm_pulse_line_t),
	    (state + align - 1) / align * align);
	/* The lamp behind the lines takes none. */
	smlm_place_each_takes_one(unit, &with_recorder, &lines, COUNT(needs) - 1,
	    SMLM_KINDS_PARAMETERS_Pulse_line, sizeof(smlm_pulse_line_t));
}

/*
 * Each line is configured with the entries of its own pads as outputs, the one that states
 * no trigger with its own in the place of both; every other pad is there for the lamp.
 */
static void
test_line_as_the_file_states(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	line, played;
	} stated[] = { { GP14, GP15 }, { GP17, GP17 } };
	smlm_place_host_t h;

	renew();
	smlm_place_open(unit, &h, &with_recorder);
	smlm_place_load(unit, &h, &lines, COUNT(needs));
	SMLM_CHECK_EQ(unit, attachments, 0);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, attachments, COUNT(stated));
	for (uint32_t i = 0; i < COUNT(stated); i++) {
		const smlm_pulse_line_t *line = attached[i];

		SMLM_CHECK_EQ(unit, line->client.part, stated[i].line);
		SMLM_CHECK_EQ(unit, line->played, stated[i].played);
		SMLM_CHECK_EQ(unit, line->client.size, 168);
		SMLM_CHECK(unit, line->client.ready == &ready[i]);
	}
	(void)smlm_run(h.e, 10000, SMLM_NEVER);
	SMLM_CHECK(unit, smlm_bus_quiet(&unit_of_lines));
	free(h.normal);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_no_line_no_byte),
	SMLM_UNIT_CASE(test_line_takes_its_place),
	SMLM_UNIT_CASE(test_line_as_the_file_states),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
