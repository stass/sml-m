/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of parts on an I2C bus: i2c.h.  The bus has every rule of an
 * exchange; this says which case of the kind each of its answers is.
 */

#include <stddef.h>

#include "i2c.h"

const uint8_t smlm_i2c_every_end[SMLM_KINDS_ENDS_I2c_device] = {
	SMLM_KINDS_END_I2c_device_cancel };

const uint8_t smlm_i2c_both_speeds[SMLM_KINDS_PARAMETERS_I2c_device] = {
	[SMLM_KINDS_PARAMETER_I2c_device_address] = 1,
	[SMLM_KINDS_PARAMETER_I2c_device_speed] = 2 };
const uint8_t smlm_i2c_slow_alone[SMLM_KINDS_PARAMETERS_I2c_device] = {
	[SMLM_KINDS_PARAMETER_I2c_device_address] = 1,
	[SMLM_KINDS_PARAMETER_I2c_device_speed] = 1 };
static_assert(SMLM_KINDS_PARAMETER_I2c_device_address <
    SMLM_KINDS_PARAMETER_I2c_device_speed, "the order of SMLM_I2C_ADMITS");

void
smlm_i2c_configure(void *storage, uint32_t bytes, smlm_bus_t *bus,
    uint32_t *clock, smlm_ready_t *ready, const int64_t parameters[])
{
	smlm_bus_client_t *const client = storage;
	const uint32_t speed =
	    (uint32_t)parameters[SMLM_KINDS_PARAMETER_I2c_device_speed];

	client->bus = bus;
	client->bytes = (uint8_t *)&client[1];
	client->size = bytes;
	client->ready = ready;
	client->part =
	    (uint32_t)parameters[SMLM_KINDS_PARAMETER_I2c_device_address];
#ifdef SMLM_I2C_SEED_ONE_ADDRESS
	/* Seeded fault: every part has the least address. */
	client->part = SMLM_KINDS_LEAST_I2c_device_address;
#endif
#ifndef SMLM_I2C_SEED_LAST_SPEED
	if (*clock == 0 || speed < *clock)
#endif
		/* Seeded fault: without the test, the part that is bound last decides. */
		*clock = speed;
}

/* A negative count is more, as a word, than any client has bytes for. */
static uint64_t
exchange_open(void *state, uint32_t wanted, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)second;
	(void)third;
	switch (smlm_bus_lend_room(state, wanted, lent)) {
	case SMLM_BUS_LENT:
		return (0);
#ifndef SMLM_I2C_SEED_TOO_LARGE_WAITS
	/* Left out by a seeded fault: what no waiting mends. */
	case SMLM_BUS_TOO_LONG:
		return (SMLM_KINDS_ERROR_I2c_device_exchange_TooLarge);
#endif
	default:
		return (SMLM_KINDS_ERROR_I2c_device_exchange_Busy);
	}
}

static void
exchange_close(void *state, uint32_t count)
{
	smlm_bus_accept(state, count, smlm_i2c_now());
}

static uint64_t
answer_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	uint32_t answer = smlm_bus_lend_reply(state, lent);

	(void)first;
	(void)second;
	(void)third;
#ifdef SMLM_I2C_SEED_ERRORS_EXCHANGED
	/* Seeded fault: a missing part and a broken bus are taken for each other. */
	if (answer == SMLM_I2C_NO_ANSWER || answer == SMLM_I2C_FAILED)
		answer = SMLM_I2C_NO_ANSWER + SMLM_I2C_FAILED - answer;
#endif
	switch (answer) {
	case SMLM_BUS_LENT:
		return (0);
	case SMLM_BUS_EMPTY:
	case SMLM_BUS_BUSY:	/* the reply is lent already */
		return (SMLM_KINDS_ERROR_I2c_device_answer_Empty);
	case SMLM_BUS_TIMEOUT:
		return (SMLM_KINDS_ERROR_I2c_device_answer_Timeout);
	case SMLM_I2C_NO_ANSWER:
		return (SMLM_KINDS_ERROR_I2c_device_answer_NoAnswer);
	default:
		return (SMLM_KINDS_ERROR_I2c_device_answer_Unavailable);
	}
}

/* The transfer is of the first in the queue until the bus has the report. */
void
smlm_i2c_report(smlm_bus_t *bus, uint32_t error, uint64_t now)
{
	const uint32_t arrived = bus->first->wanted;

	smlm_bus_report(bus, error, error == 0 ? arrived : 0, now);
}

smlm_kinds_calls_I2c_device_t smlm_i2c_calls = {
	[SMLM_KINDS_OPERATION_I2c_device_answer] = NULL,
	[SMLM_KINDS_OPERATION_I2c_device_exchange] = NULL };

smlm_kinds_scopes_I2c_device_t smlm_i2c_scopes = {
	[SMLM_KINDS_OPERATION_I2c_device_answer] = { .open = answer_open,
	    .close = smlm_bus_taken },
	[SMLM_KINDS_OPERATION_I2c_device_exchange] = { .open = exchange_open,
	    .close = exchange_close, .discard = smlm_bus_discard } };
