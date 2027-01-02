/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' STORE: see runner_store.h. */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runner_store.h"
#include "runner_streams.h"
#include "store_devices.h"

enum {
	GET = SMLM_KINDS_OPERATION_Store_number_get,
	SET = SMLM_KINDS_OPERATION_Store_number_set,
};

/* One engine runs at a time. */
static smlm_store_devices_t kept;
static smlm_store_devices_t *kept_at = &kept;
static runner_device_state_t holders[SMLM_STORE_PLACES];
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

void
runner_store_hold(uint32_t place, const runner_device_state_t *held)
{
	if (place >= SMLM_STORE_PLACES)
		abort();
	holders[place] = *held;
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

/* ---- the entry ---- */

static const runner_device_state_t *
holder_of(const void *state)
{
	const smlm_store_number_t *number = state;

	return (&holders[number->index]);
}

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

static smlm_kinds_calls_Store_number_t calls = { [GET] = get, [SET] = set };

const smlm_device_t runner_store = {
	.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_number],
	.calls = calls, .reset = smlm_store_number_reset,
	.configure = smlm_store_number_configure, .state = &kept_at,
	.name = "STORE", .admits = smlm_store_number_admits,
	.ends = smlm_store_number_ends,
	.end_count = SMLM_KINDS_ENDS_Store_number,
	.places = SMLM_STORE_PLACES,
	.storage = { .fixed = sizeof(smlm_store_number_t) },
};
