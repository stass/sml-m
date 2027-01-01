/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * An output of sound in the table of a board, under the engine: a program that names
 * none has no byte for it, one that does has the storage of its place, and the driver is
 * configured with that place once and plays nothing by itself.
 */

#include <stdlib.h>

#include "container_samples.h"
#include "defs.h"
#include "place_load.h"
#include "samples.h"
#include "smlm_kind_Pin_output.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* The speaker is the last entry, so that a table can leave it out. */
enum { LED, SPEAKER, ENTRIES };

static smlm_ready_t ready;
static const smlm_samples_output_t *opened;
static uint32_t opens, others;

static void
port_open(smlm_samples_output_t *output)
{
	opened = output;
	opens++;
}

static bool
port_stopped(smlm_samples_output_t *output SMLM_UNUSED)
{
	return (true);
}

static void
port_start(smlm_samples_output_t *output SMLM_UNUSED,
    smlm_samples_run_t *run SMLM_UNUSED)
{
	others++;
}

static void
port_stop(smlm_samples_output_t *output SMLM_UNUSED)
{
	others++;
}

static uint32_t
port_lock(void)
{
	return (0);
}

static void
port_unlock(uint32_t before SMLM_UNUSED)
{
}

static const smlm_samples_port_t port = { .silent_runs = 1, .open = port_open,
	.stopped = port_stopped, .start = port_start, .stop = port_stop, .lock = port_lock,
	.unlock = port_unlock };

static uint64_t
pin_set(void *state SMLM_UNUSED, uint32_t first SMLM_UNUSED,
    uint32_t second SMLM_UNUSED, uint32_t third SMLM_UNUSED)
{
	return (0);
}

static void
pin_configure(void *state SMLM_UNUSED, smlm_ready_t *flag SMLM_UNUSED,
    void *storage SMLM_UNUSED, const int64_t parameters[] SMLM_UNUSED,
    const uint8_t strings[] SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
}

static void
pin_reset(void *state SMLM_UNUSED, uint32_t end SMLM_UNUSED)
{
}

static smlm_device_call_t *const pin_calls[] = { pin_set };
static const uint8_t pin_ends[] = { SMLM_KINDS_END_Pin_output_low };

static const smlm_device_t entries[ENTRIES] = {
	[LED] = { .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output],
	    .calls = pin_calls, .reset = pin_reset, .configure = pin_configure,
	    .name = "LED", .ends = pin_ends, .end_count = COUNT(pin_ends),
	    .unit = LED, .places = 1 },
	[SPEAKER] = SMLM_SAMPLES_ENTRY(SPEAKER, "SPEAKER", &port, &ready) };

static const uint16_t pins[] = { 25, 5, 6, 7 };
static const smlm_unit_t units[ENTRIES] = {
	[LED] = { .pins = &pins[0], .pin_count = 1 },
	[SPEAKER] = { .pins = &pins[1], .pin_count = 3 } };

static const smlm_board_t with_speaker = { .devices = entries, .units = units,
	.device_count = ENTRIES, .unit_count = ENTRIES, .pin_count = 30 };
static const smlm_board_t without_speaker = { .devices = entries,
	.units = units, .device_count = SPEAKER, .unit_count = SPEAKER,
	.pin_count = 30 };

static const smlm_sample_need_t needs[] = {
	{ .field = "led", .asked = "LED", .end = SMLM_KINDS_END_Pin_output_low },
	{ .field = "speaker", .asked = "SPEAKER",
	    .end = SMLM_KINDS_END_Samples_output_finish } };
static const uint32_t kinds[COUNT(needs)] = { SMLM_KINDS_KIND_Pin_output,
	SMLM_KINDS_KIND_Samples_output };
static const smlm_place_lines_t lines = { .needs = needs, .kinds = kinds };

/* A program that names no speaker takes the same whether the board has one or not. */
static void
test_no_speaker_no_byte(smlm_unit_t *unit)
{
	smlm_place_unnamed_is_free(unit, &with_speaker, &without_speaker,
	    &lines);
}

/* One that does takes its room, two runs and less than 180 bytes beside them. */
static void
test_speaker_takes_its_place(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, sizeof(smlm_samples_output_t) < 4096 + 1024 + 180);
	smlm_place_each_takes_one(unit, &with_speaker, &lines, COUNT(needs), 0,
	    sizeof(smlm_samples_output_t));
}

/*
 * The place is the driver's from the start of the apps, and a program that ends with no
 * sound has asked the hardware for nothing.
 */
static void
test_silent_program(smlm_unit_t *unit)
{
	smlm_place_host_t h;

	smlm_place_open(unit, &h, &with_speaker);
	smlm_place_load(unit, &h, &lines, COUNT(needs));
	SMLM_CHECK_EQ(unit, opens, 0);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, opens, 1);
	SMLM_CHECK(unit, (const uint8_t *)opened >= h.normal &&
	    (const uint8_t *)(opened + 1) <= h.normal + h.taken);
	SMLM_CHECK(unit, opened->ready == &ready && opened->port == &port);
	(void)smlm_run(h.e, 10000, SMLM_NEVER);
	SMLM_CHECK_EQ(unit, opens, 1);
	SMLM_CHECK_EQ(unit, others, 0);
	free(h.normal);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_no_speaker_no_byte),
		SMLM_UNIT_CASE(test_speaker_takes_its_place),
		SMLM_UNIT_CASE(test_silent_program),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
