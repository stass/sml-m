/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' Bluetooth: see runner_bluetooth.h. */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bluetooth_port.h"
#include "check.h"
#include "runner_bluetooth.h"
#include "smlm_kinds.h"

enum {
	COUNT = SMLM_KINDS_OPERATION_Bluetooth_characteristic_count,
	READ = SMLM_KINDS_OPERATION_Bluetooth_characteristic_read,
	WRITE = SMLM_KINDS_OPERATION_Bluetooth_characteristic_write,
	ADVERTISE = SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise
};

/* What a place keeps, in its storage. */
typedef struct {
	smlm_characteristic_t	kept;
	runner_device_state_t	device;
} runner_characteristic_t;

runner_device_state_t
    runner_characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
runner_advertisement_t runner_advertisement;

static smlm_ready_t written[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];

/* The program and the phone share a thread, and there is no radio. */
void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

/* What the phone does behind an answer: so many writes, of one length each. */
enum { MOST = UINT8_MAX };
static const struct {
	uint8_t	writes;
	uint8_t	bytes;		/* or MOST, for as many as the line states */
} steps[] = { { 1, MOST }, { 1, 0 }, { 1, 1 }, { 2, MOST } };

/*
 * What the phone is told to write instead: bytes in hexadecimal digits, a comma between two
 * writes; NULL where it is told nothing, and behind the last write.
 */
static const char *told, *left;
static runner_characteristic_t *nearest;	/* the image's first */

bool
runner_phone(const char *writes)
{
	told = writes;
	if (strcmp(writes, "-") == 0)
		return (true);
	left = writes;
	for (const char *at = writes;; at++) {
		const size_t digits = strspn(at, "0123456789abcdef");

		at += digits;
		if (digits % 2 != 0 || digits > 2 * SMLM_BLUETOOTH_VALUE_BYTES ||
		    (*at != ',' && *at != '\0'))
			return (false);
		if (*at == '\0')
			return (true);
	}
}

bool
runner_phone_writes(void)
{
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES];
	uint32_t count = 0;

	if (left == NULL || nearest == NULL)
		return (false);
	for (; *left != '\0' && *left != ','; left += 2) {
		const char digits[] = { left[0], left[1], '\0' };

		bytes[count++] = (uint8_t)strtoul(digits, NULL, 16);
	}
	left = *left == ',' ? left + 1 : NULL;
	(void)smlm_characteristic_phone_write(&nearest->kept,
	    &(smlm_characteristic_write_t){ .bytes = bytes, .count = count,
	    .asks = true });
	return (true);
}

static void
phone_acts(runner_characteristic_t *c)
{
	uint8_t bytes[SMLM_BLUETOOTH_VALUE_BYTES];
	const uint32_t step = c->device.serial;

	if (told != NULL || !c->kept.phone_writes ||
	    step == sizeof(steps) / sizeof(steps[0]))
		return;
	c->device.serial++;
	for (uint32_t i = 0; i < steps[step].writes; i++) {
		/* The first byte tells the write, and the others their places. */
		for (uint32_t at = 0; at < sizeof(bytes); at++)
			bytes[at] = (uint8_t)(0x20 * (step + i + 1) + at);
		(void)smlm_characteristic_phone_write(&c->kept,
		    &(smlm_characteristic_write_t){ .bytes = bytes,
		    .count = steps[step].bytes == MOST ? c->kept.most :
		    steps[step].bytes, .asks = true });
	}
}

/* ---- a characteristic ---- */

static uint64_t
count(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	runner_characteristic_t *c = state;
	const uint64_t answer = smlm_characteristic_calls[COUNT](&c->kept,
	    first, second, third);

	runner_print_act(&c->device, "called", COUNT);
	printf(" = %" PRIu64 "\n", answer);
	phone_acts(c);
	return (answer);
}

static uint64_t
read_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	runner_characteristic_t *c = state;
	const uint64_t answer = smlm_characteristic_scopes[READ].open(&c->kept,
	    first, second, third, lent);

	runner_print_opening(&c->device, READ, answer, lent);
	return (answer);
}

static void
read_close(void *state, uint32_t used)
{
	runner_characteristic_t *c = state;

	smlm_characteristic_scopes[READ].close(&c->kept, used);
	runner_print_act(&c->device, "closed", READ);
	puts(" whole");
	phone_acts(c);
}

static uint64_t
write_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	runner_characteristic_t *c = state;
	const uint64_t answer = smlm_characteristic_scopes[WRITE].open(&c->kept,
	    first, second, third, lent);

	runner_print_opening(&c->device, WRITE, answer, lent);
	return (answer);
}

static void
write_close(void *state, uint32_t used)
{
	runner_characteristic_t *c = state;

	smlm_characteristic_scopes[WRITE].close(&c->kept, used);
	runner_print_act(&c->device, "closed", WRITE);
	runner_print_bytes("sent", c->kept.value.bytes, c->kept.value.length);
}

static void
write_discard(void *state)
{
	runner_characteristic_t *c = state;

	smlm_characteristic_scopes[WRITE].discard(&c->kept);
	runner_print_act(&c->device, "closed", WRITE);
	puts(" nothing");
}

static void
characteristic_reset(void *state, uint32_t end)
{
	runner_characteristic_t *c = state;

	(void)end;
	smlm_characteristic_reset(&c->kept, 1);
}

static void
characteristic_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	runner_characteristic_t *c = storage;

	(void)state;
	(void)end;
	if (ready == written)
		nearest = c;
	c->device = runner_characteristics[ready - written];
	smlm_characteristic_configure(&c->kept, ready, parameters, strings);
}

/* ---- the advertisement ---- */

static uint64_t
advertise_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	runner_advertisement_t *a = state;
	const uint64_t answer = smlm_advertisement_scopes[ADVERTISE].open(
	    &a->kept, first, second, third, lent);

	runner_print_opening(&a->device, ADVERTISE, answer, lent);
	return (answer);
}

static void
advertise_close(void *state, uint32_t used)
{
	runner_advertisement_t *a = state;

	smlm_advertisement_scopes[ADVERTISE].close(&a->kept, used);
	runner_print_act(&a->device, "closed", ADVERTISE);
	runner_print_bytes("sent", a->kept.wanted.bytes, a->kept.wanted.count);
}

static void
advertise_discard(void *state)
{
	runner_advertisement_t *a = state;

	smlm_advertisement_scopes[ADVERTISE].discard(&a->kept);
	runner_print_act(&a->device, "closed", ADVERTISE);
	puts(" nothing");
}

static void
advertisement_reset(void *state, uint32_t end)
{
	runner_advertisement_t *a = state;

	(void)end;
	smlm_advertisement_reset(&a->kept, 1);
}

static void
advertisement_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	runner_advertisement_t *a = state;

	(void)ready;
	(void)storage;
	(void)strings;
	(void)end;
	smlm_advertisement_begin(&a->kept, (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes]);
}

/* ---- the entries ---- */

static smlm_kinds_calls_Bluetooth_characteristic_t characteristic_calls = {
	[COUNT] = count };
static smlm_kinds_scopes_Bluetooth_characteristic_t characteristic_scopes = {
	[READ] = { .open = read_open, .close = read_close },
	[WRITE] = { .open = write_open, .close = write_close,
	    .discard = write_discard } };
static smlm_kinds_calls_Bluetooth_advertisement_t advertisement_calls = {
	[ADVERTISE] = NULL };
static smlm_kinds_scopes_Bluetooth_advertisement_t advertisement_scopes = {
	[ADVERTISE] = { .open = advertise_open, .close = advertise_close,
	    .discard = advertise_discard } };

const smlm_device_t runner_bluetooth[RUNNER_BLUETOOTH_ENTRIES] = {
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic],
	    .calls = characteristic_calls, .scopes = characteristic_scopes,
	    .reset = characteristic_reset,
	    .configure = characteristic_configure,
	    .state = runner_characteristics,
	    .ready = written, .name = "BLUETOOTH",
	    .admits = smlm_characteristic_admits,
	    .ends = smlm_characteristic_ends, .end_count = 1,
	    .places = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES,
	    .storage = { .fixed = sizeof(runner_characteristic_t) } },
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_advertisement],
	    .calls = advertisement_calls, .scopes = advertisement_scopes,
	    .reset = advertisement_reset,
	    .configure = advertisement_configure,
	    .state = &runner_advertisement, .name = "BLUETOOTH",
	    .admits = smlm_advertisement_admits,
	    .ends = smlm_advertisement_ends, .end_count = 1,
	    .places = SMLM_BLUETOOTH_ADVERTISEMENT_PLACES }
};

static void
at_release_entry(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	const smlm_unit_bindings_t *bindings = of;

	bindings->at(bindings->of, index, out);
	runner_show_entry(runner_bluetooth, RUNNER_BLUETOOTH_ENTRIES, out);
}

uint32_t
runner_bluetooth_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	const smlm_unit_bindings_t shown = { .at = at_release_entry,
	    .of = bindings, .count = bindings->count };

	return (smlm_bluetooth_check(&shown, index));
}
