/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' STORE: see runner_store.h. */

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runner_store.h"
#include "runner_streams.h"
#include "store_check.h"
#include "store_devices.h"

enum {
	GET = SMLM_KINDS_OPERATION_Store_number_get,
	SET = SMLM_KINDS_OPERATION_Store_number_set,
	READ = SMLM_KINDS_OPERATION_Store_bytes_read,
	WRITE = SMLM_KINDS_OPERATION_Store_bytes_write,
};

/* One engine runs at a time. */
static smlm_store_devices_t kept;
static smlm_store_devices_t *kept_at = &kept;
static runner_device_state_t holders[SMLM_STORE_VALUES];
static uint8_t range[SMLM_STORE_UNITS][SMLM_STORE_SLOTS][SMLM_STORE_SLOT_BYTES];
static const char *file;

bool
runner_store_open(const char *path)
{
	FILE *in = fopen(path, "rb");
	bool whole;

	file = path;
	memset(range, 0xFF, sizeof(range));
	if (in == NULL)
		return (true);
	whole = fread(range, 1, sizeof(range), in) == sizeof(range) &&
	    fgetc(in) == EOF;
	fclose(in);
	return (whole);
}

void
runner_store_begin(uint32_t hz)
{
	if (file == NULL)
		memset(range, 0xFF, sizeof(range));
	smlm_store_devices_open(&kept, hz, SMLM_STORE_RP2040_PACE_MS);
}

bool
runner_store_hold(uint32_t place, const runner_device_state_t *held)
{
	if (place >= SMLM_STORE_VALUES)
		return (false);
	holders[place] = *held;
	return (true);
}

static void
carry_out(const smlm_range_op_t *op)
{
	switch (op->work) {
	case SMLM_RANGE_NOTHING:
		break;
	case SMLM_RANGE_READ:
		memcpy(op->to, range[op->unit][op->slot], SMLM_STORE_SLOT_BYTES);
		break;
	case SMLM_RANGE_ERASE:
		memset(range[op->unit], 0xFF, sizeof(range[op->unit]));
		break;
	case SMLM_RANGE_WRITE:
		for (uint32_t i = 0; i < SMLM_STORE_SLOT_BYTES; i++)
			range[op->unit][op->slot][i] &= op->from[i];
		break;
	}
}

void
runner_store_turn(uint64_t now)
{
	smlm_range_op_t op;

	while ((op = smlm_store_devices_next(&kept, now)).work !=
	    SMLM_RANGE_NOTHING) {
		carry_out(&op);
		/* As a port does, the write is compared with what it was handed. */
		smlm_store_ended(&kept.store, op.work != SMLM_RANGE_WRITE ||
		    memcmp(range[op.unit][op.slot], op.from,
		    SMLM_STORE_SLOT_BYTES) == 0);
	}
}

bool
runner_store_close(void)
{
	uint64_t wake;
	FILE *out;
	bool written;

	while ((wake = smlm_store_wake(&kept.store)) != SMLM_NEVER)
		runner_store_turn(wake);
	if (file == NULL)
		return (true);
	out = fopen(file, "wb");
	if (out == NULL)
		return (false);
	written = fwrite(range, 1, sizeof(range), out) == sizeof(range);
	return (fclose(out) == 0 && written);
}

/* ---- the entries ---- */

/* What either kind has in the arena begins with its place. */
static const runner_device_state_t *
holder_of(const void *state)
{
	const smlm_store_place_t *place = state;

	return (&holders[place->index]);
}

static_assert(offsetof(smlm_store_number_t, place) == 0 &&
    offsetof(smlm_store_bytes_t, place) == 0);

static uint64_t
get(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	const uint64_t answer = smlm_store_number_calls[GET](state, first,
	    second, third);

	runner_print_act(holder_of(state), "called", GET);
	printf(" = %" PRId32 "\n", (int32_t)answer);
	return (answer);
}

static uint64_t
set(void *state, uint32_t to, uint32_t second, uint32_t third)
{
	runner_print_act(holder_of(state), "called", SET);
	printf(" %" PRId32 " =\n", (int32_t)to);
	return (smlm_store_number_calls[SET](state, to, second, third));
}

static uint64_t
read_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	const uint64_t answer = smlm_store_bytes_scopes[READ].open(state, first,
	    second, third, lent);

	runner_print_opening(holder_of(state), READ, answer, lent);
	return (answer);
}

static void
read_close(void *state, uint32_t used)
{
	smlm_store_bytes_scopes[READ].close(state, used);
	runner_print_act(holder_of(state), "closed", READ);
	puts(" whole");
}

static uint64_t
write_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	const uint64_t answer = smlm_store_bytes_scopes[WRITE].open(state, first,
	    second, third, lent);

	runner_print_opening(holder_of(state), WRITE, answer, lent);
	return (answer);
}

static void
write_close(void *state, uint32_t used)
{
	const smlm_store_bytes_t *device = state;

	smlm_store_bytes_scopes[WRITE].close(state, used);
	runner_print_act(holder_of(state), "closed", WRITE);
	runner_print_bytes("sent", device->bytes, used);
}

static void
write_discard(void *state)
{
	smlm_store_bytes_scopes[WRITE].discard(state);
	runner_print_act(holder_of(state), "closed", WRITE);
	puts(" nothing");
}

static smlm_kinds_calls_Store_number_t number_calls = { [GET] = get,
	[SET] = set };
static smlm_kinds_scopes_Store_bytes_t bytes_scopes = {
	[READ] = { .open = read_open, .close = read_close },
	[WRITE] = { .open = write_open, .close = write_close,
	    .discard = write_discard } };

const smlm_device_t runner_store[RUNNER_STORE_ENTRIES] = {
	{
		.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_bytes],
		.calls = smlm_store_bytes_calls, .scopes = bytes_scopes,
		.reset = smlm_store_bytes_reset,
		.configure = smlm_store_bytes_configure, .state = &kept_at,
		.name = "STORE", .admits = smlm_store_bytes_admits,
		.ends = smlm_store_bytes_ends,
		.end_count = SMLM_KINDS_ENDS_Store_bytes,
		.places = SMLM_STORE_VALUES + 1,
		.storage = { .fixed = sizeof(smlm_store_bytes_t), .each = 2,
		    .counted = SMLM_KINDS_PARAMETER_Store_bytes_bytes }
	},
	{
		.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_number],
		.calls = number_calls, .reset = smlm_store_number_reset,
		.configure = smlm_store_number_configure, .state = &kept_at,
		.name = "STORE", .admits = smlm_store_number_admits,
		.ends = smlm_store_number_ends,
		.end_count = SMLM_KINDS_ENDS_Store_number,
		.places = SMLM_STORE_NUMBERS + 1,
		.storage = { .fixed = sizeof(smlm_store_number_t) }
	}
};

static void
at_release_entry(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	const smlm_unit_bindings_t *bindings = of;

	bindings->at(bindings->of, index, out);
	runner_show_entry(runner_store, RUNNER_STORE_ENTRIES, out);
}

uint32_t
runner_store_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	return (smlm_store_check(&(smlm_unit_bindings_t){ .at = at_release_entry,
	    .of = bindings, .count = bindings->count }, index));
}
