/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Engines over a board's I2C buses, one after the other: i2c_engine.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "container_samples.h"
#include "defs.h"
#include "i2c_engine.h"
#include "smlm_kind_I2c_device.h"
#include "smlm_kinds.h"
#include "unit.h"

/*
 * What the arena of an engine that was given up is overwritten with; and the bytes
 * behind what an entry states of a part's storage, which its driver may not write.
 */
enum { LEFT = 0xa5, GUARD = 0x5a, GUARD_BYTES = 16 };

enum { SLOW = SMLM_KINDS_LEAST_I2c_device_speed,
	FAST = SMLM_KINDS_GREATEST_I2c_device_speed };

void *smlm_i2c_parts[I2C_BUSES_MOST][I2C_PARTS];

const uint32_t smlm_i2c_slow[I2C_PARTS] = { SLOW, SLOW };
const smlm_i2c_clock_t smlm_i2c_clocks[SMLM_I2C_CLOCKS] = {
	{ { FAST, FAST }, FAST }, { { FAST, SLOW }, SLOW },
	{ { FAST, FAST }, FAST }, { { SLOW, FAST }, SLOW },
	{ { SLOW, SLOW }, SLOW }, { { FAST, FAST }, FAST } };

/* The entries under test, of which the engine has copies with guard bytes. */
static smlm_device_t entries[I2C_BUSES_MOST];
static uint32_t buses;

static smlm_engine_t *engine;
static smlm_arena_t arenas[2];
static uint32_t used;		/* the arena of the engine */

static void
must(bool holds, const char *what)
{
	if (holds)
		return;
	printf("i2c_engine: %s\n", what);
	exit(EXIT_FAILURE);
}

static void
configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	uint32_t bus = 0, part = 0;

	while (&entries[bus].ready[part] != ready) {
		part++;
		if (part == I2C_PARTS) {
			part = 0;
			bus++;
		}
		must(bus < buses, "a ready flag of no place");
	}
	smlm_i2c_parts[bus][part] = storage;
	memset((uint8_t *)storage + entries[bus].storage.fixed, GUARD, GUARD_BYTES);
	entries[bus].configure(state, ready, storage, parameters, strings, end);
}

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

/* An app of one process with a need for each part of each bus, asked for by name. */
static size_t
image_of(const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS],
    uint8_t image[SMLM_SAMPLE_MAX])
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static const char *const fields[] = { "a", "b", "c", "d" };
	const smlm_kind_t *const kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device];
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = buses * I2C_PARTS };
	smlm_sample_need_t needs[I2C_BUSES_MOST * I2C_PARTS] = { 0 };
	int64_t values[I2C_PARTS][SMLM_KINDS_PARAMETERS_I2c_device];
	smlm_asm_t code = { .size = 0 };

	for (uint32_t i = 0; i < class.needs; i++) {
		const uint32_t part = i % I2C_PARTS;

		values[part][SMLM_KINDS_PARAMETER_I2c_device_address] = addresses[part];
		values[part][SMLM_KINDS_PARAMETER_I2c_device_speed] = speeds[part];
		needs[i] = (smlm_sample_need_t){ .field = fields[i],
		    .asked = entries[i / I2C_PARTS].name,
		    .end = SMLM_KINDS_END_I2c_device_cancel,
		    .values = values[part],
		    .value_count = SMLM_KINDS_PARAMETERS_I2c_device };
		memcpy(needs[i].kind, kind->identification, sizeof(needs[i].kind));
	}
	smlm_op_ret(&code, 0, 0);
	return (smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, needs, image));
}

void
smlm_i2c_engine_give_up(void)
{
	if (engine != NULL)
		smlm_reset_devices(engine);
}

static void
check_guards(void)
{
	for (uint32_t i = 0; i < buses * I2C_PARTS; i++) {
		const uint32_t bus = i / I2C_PARTS;
		const uint8_t *const behind =
		    (const uint8_t *)smlm_i2c_parts[bus][i % I2C_PARTS] +
		    entries[bus].storage.fixed;

		for (uint32_t at = 0; at < GUARD_BYTES; at++)
			must(behind[at] == GUARD, "a byte written behind a room");
	}
}

/* Leaves the arena of the engine, whose buses are quiet, for the other. */
static void
change_arenas(void)
{
	if (engine == NULL)
		return;
	check_guards();
	memset(arenas[used].base, LEFT, arenas[used].bytes);
	used = 1 - used;
}

/* The arena at hand, which nothing may have written since it was left. */
static void
take_arena(size_t bytes)
{
	const uint8_t *found;

	if (arenas[used].base == NULL) {
		arenas[used] = (smlm_arena_t){ .base = smlm_unit_alloc(bytes),
		    .bytes = bytes, .memory_class = SMLM_MEMORY_NORMAL };
		memset(arenas[used].base, LEFT, bytes);
	}
	found = arenas[used].base;
	for (size_t i = 0; i < arenas[used].bytes; i++)
		must(found[i] == LEFT, "an arena written behind its engine");
}

/* Makes an engine that asks for the parts, and answers what its load did. */
static smlm_err
load(const smlm_device_t given[], uint32_t count,
    const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS])
{
	static const uint16_t pins[] = { 0, 1 };
	static const smlm_unit_t units[] = {
		{ .pins = &pins[0], .pin_count = 1 },
		{ .pins = &pins[1], .pin_count = 1 } };
	static const smlm_port_t times = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	static smlm_device_t devices[I2C_BUSES_MOST];
	static smlm_board_t board;
	static uint8_t image[SMLM_SAMPLE_MAX];
	const smlm_config_t config = { .apps = 1, .normal_bytes = 1u << 13,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &board };
	smlm_arena_t needed = { .memory_class = SMLM_MEMORY_NORMAL };
	size_t size;

	must(count <= I2C_BUSES_MOST, "more buses than a test has");
	/* The parts of the engine before are as its own entries say. */
	change_arenas();
	board = (smlm_board_t){ .devices = devices, .units = units,
	    .device_count = count, .unit_count = count, .pin_count = count };
	buses = count;
	for (uint32_t bus = 0; bus < buses; bus++) {
		entries[bus] = given[bus];
		devices[bus] = entries[bus];
		devices[bus].storage.fixed += GUARD_BYTES;
		devices[bus].configure = configure;
		devices[bus].unit = bus;
		memset(entries[bus].ready, 0, I2C_PARTS * sizeof(smlm_ready_t));
	}
	size = image_of(addresses, speeds, image);
	must(size > 0 && smlm_size_arenas(&needed, 1, &config) == SMLM_OK,
	    "an engine's size");
	take_arena(needed.bytes);
	must(smlm_init(&engine, &arenas[used], 1, &config, &times) == SMLM_OK,
	    "an engine that is not made");
	return (smlm_load(engine, &(smlm_image_t){ .bytes = image, .size = size },
	    &any, NULL));
}

void
smlm_i2c_engine_begin(const smlm_device_t given[], uint32_t count,
    const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS])
{
	must(load(given, count, addresses, speeds) == SMLM_OK &&
	    smlm_start(engine) == SMLM_OK, "an engine that does not start");
}

bool
smlm_i2c_engine_refuses(const smlm_device_t given[], uint32_t count,
    const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS])
{
	const bool refused = load(given, count, addresses, speeds) != SMLM_OK;

	/* It configured nothing, so there is nothing to give up or to look at. */
	memset(arenas[used].base, LEFT, arenas[used].bytes);
	engine = NULL;
	return (refused);
}
