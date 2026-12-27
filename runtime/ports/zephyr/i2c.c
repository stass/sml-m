/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a board's I2C buses (i2c.h, i2c_buses.h), over controllers that move
 * a whole transfer by DMA (smlm_zephyr.h).
 *
 * What a part does to its bus ends in a report whatever it is.  A part that holds the
 * clock low has the bus's bound; then the controller is asked for a stop, which needs a
 * clock that is free, and where none comes it is taken off the bus.  A part that holds
 * the data line low, as one does that was cut off while it sent a 0, is clocked until
 * it lets go, and the exchange that found it so begins then, within the same turn.
 *
 * The controllers' interrupts and the kernel's timers call here at one priority, so
 * neither finds the other in the middle; the engine's thread keeps both out by the
 * lock.
 */

#include "bus.h"
#include "i2c_buses.h"
#include "smlm_zephyr.h"

/*
 * A transfer has 50 ms at the hardware, which leaves a part of the 32 bytes each way
 * 40 ms to hold the clock; one that is asked to stop, 1 ms, some ten bytes.
 */
enum { TURN_US = 50000, STOP_US = 1000 };

/* The clocks that free a data line, a byte and its acknowledgment, each of two halves. */
enum { FREEING_CLOCKS = 2 * 9 };

/*
 * A half in ticks, longer than the kernel's timer is late by itself, so that each half
 * lasts on the wire.  Where a handler is later still, some are too short for the part,
 * and an exchange that finds the line still low fails; the next one clocks it again.
 */
enum { HALF_CLOCK = 4 };

static uint8_t
	bytes[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS][SMLM_ZEPHYR_I2C_ROOM];
smlm_ready_t smlm_zephyr_i2c_ready[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];
smlm_bus_client_t
	smlm_zephyr_i2c_parts[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];

/* Where a transfer is from its start to its report. */
typedef enum phase : uint8_t {
	NONE,		/* no transfer */
	FREEING,	/* the data line is clocked first */
	READY,		/* the controller's handler is asked to begin it */
	RUNNING		/* the controller has it */
} phase_t;

/* A bus, and the transfer at its hardware. */
typedef struct work {
	smlm_bus_t	bus;
	const smlm_bus_client_t	*client;
	uint32_t	error;		/* 0 until it failed */
	uint32_t	freeing;	/* half clocks that are left */
	phase_t		phase;
	uint64_t	bus_at;		/* the bus's alarm */
	uint64_t	step_at;	/* the next half clock, or a stop's bound */
} work_t;

static work_t works[SMLM_ZEPHYR_I2C_BUSES];

static work_t *
work_of(smlm_bus_t *bus)
{
	work_t *work = works;

	while (&work->bus != bus)
		work++;
	return (work);
}

static uint32_t
number_of(const work_t *work)
{
	return ((uint32_t)(work - works));
}

/* At least as long, in ticks from a time that may be at a tick's end. */
static uint32_t
ticks_of(uint32_t us)
{
	return ((uint32_t)(((uint64_t)us * smlm_zephyr_tick_hz + 999999) /
	    1000000) + 1);
}

static uint64_t
due(const work_t *work)
{
	return (work->bus_at < work->step_at ? work->bus_at : work->step_at);
}

static void
arm_alarm(const work_t *work)
{
	smlm_zephyr_i2c_alarm(number_of(work), due(work));
}

/* The one report: the hardware has let go of the lines and of the bytes. */
static void
report(work_t *work)
{
	smlm_zephyr_i2c_end(number_of(work));
	work->step_at = SMLM_NEVER;
	work->phase = NONE;
	smlm_i2c_report(&work->bus, work->error, smlm_zephyr_now());
	smlm_zephyr_doorbell_ring();
}

/*
 * In the controller's handler, the transfer goes on the wire where both lines are free,
 * and fails where one is not.  One that was given up by now has its error already.
 * false for one that does not go, which is to be reported.
 */
static bool
begin(work_t *work)
{
	const smlm_bus_client_t *const c = work->client;
	const uint32_t number = number_of(work);

	if (!smlm_zephyr_i2c_data_high(number) || !smlm_zephyr_i2c_clock_high(number))
		work->error = SMLM_I2C_FAILED;
	if (work->error == 0 && c->count + c->wanted > 0) {
		work->phase = RUNNING;
		smlm_zephyr_i2c_begin(number, c->part, c->bytes, c->count, c->wanted);
		return (true);
	}
	return (false);
}

static void
i2c_start(smlm_bus_t *bus, const smlm_bus_client_t *client)
{
	work_t *const work = work_of(bus);
	const uint32_t number = number_of(work);

	work->client = client;
	work->error = 0;
	if (smlm_zephyr_i2c_clock_high(number) && !smlm_zephyr_i2c_data_high(number)) {
		work->phase = FREEING;
		work->freeing = FREEING_CLOCKS;
		work->step_at = smlm_zephyr_now() + HALF_CLOCK;
		return;
	}
	work->phase = READY;
	smlm_zephyr_i2c_pend(number);
}

/* A transfer that has not begun is reported by itself, and soon. */
static void
i2c_abort(smlm_bus_t *bus)
{
	work_t *const work = work_of(bus);

	work->error = SMLM_I2C_FAILED;
	if (work->phase != RUNNING)
		return;
	smlm_zephyr_i2c_stop(number_of(work));
#ifndef SMLM_ZEPHYR_SEED_STOP_UNBOUNDED
	/* Left out by a seeded fault: the end of a transfer that cannot stop. */
	work->step_at = smlm_zephyr_now() + ticks_of(STOP_US);
#endif
}

static void
i2c_alarm(smlm_bus_t *bus, uint64_t at)
{
	work_t *const work = work_of(bus);

	work->bus_at = at;
	arm_alarm(work);
}

static uint32_t
i2c_lock(smlm_bus_t *bus)
{
	(void)bus;
	return (smlm_zephyr_i2c_lock());
}

static void
i2c_unlock(smlm_bus_t *bus, uint32_t before)
{
	(void)bus;
	smlm_zephyr_i2c_unlock(before);
}

static const smlm_bus_driver_t driver = { .start = i2c_start,
	.abort = i2c_abort, .alarm = i2c_alarm, .lock = i2c_lock,
	.unlock = i2c_unlock };

/*
 * A transfer that failed is asked to stop, since the controller does not do so by
 * itself, and its stop is the end of it.
 */
void
smlm_zephyr_i2c_event(uint32_t bus, const smlm_zephyr_i2c_seen_t *seen)
{
	work_t *const work = &works[bus];

	if (work->phase != RUNNING) {
		/* A line that is being freed is the clock's handler's. */
		if (work->phase == READY && !begin(work))
			report(work);
		return;
	}
	if (work->error == 0 && (seen->refused || seen->broken)) {
		work->error = seen->refused ? SMLM_I2C_NO_ANSWER : SMLM_I2C_FAILED;
		if (!seen->stopped)
			smlm_zephyr_i2c_stop(bus);
	}
	if (!seen->stopped)
		return;
#ifndef SMLM_ZEPHYR_SEED_ANY_STOP
	/* Left out by a seeded fault: a stop before every byte is through. */
	if (work->error == 0 && !seen->whole)
		work->error = SMLM_I2C_FAILED;
#endif
	report(work);
}

/*
 * A half clock is due, or the transfer behind the last of them, or the stop that was
 * asked for did not come.  The transfer begins in the controller's handler, by when
 * one whose time passed meanwhile was given up.
 */
static void
step(work_t *work, uint64_t now)
{
	const uint32_t bus = number_of(work);

	if (work->freeing > 0) {
		work->freeing--;
		smlm_zephyr_i2c_clock(bus, work->freeing % 2 == 0);
#ifndef SMLM_ZEPHYR_SEED_CLOCKED_ON
		/* Left out by a seeded fault: the end at a line that is free. */
		if (work->freeing % 2 == 0 && smlm_zephyr_i2c_data_high(bus))
			work->freeing = 0;
#endif
		work->step_at = now + HALF_CLOCK;
		return;
	}
	if (work->phase == FREEING) {
		work->phase = READY;
		work->step_at = SMLM_NEVER;
		smlm_zephyr_i2c_pend(bus);
		return;
	}
	report(work);
}

void
smlm_zephyr_i2c_due(uint32_t bus)
{
	work_t *const work = &works[bus];
	const uint64_t now = smlm_zephyr_now();

	if (now >= work->step_at)
		step(work, now);
	if (now >= work->bus_at) {
		smlm_bus_expired(&work->bus, now);
		smlm_zephyr_doorbell_ring();
	}
	arm_alarm(work);
}

uint64_t
smlm_i2c_now(void)
{
	return (smlm_zephyr_now());
}

/*
 * Every part gives its bus the bus's own values, the same for all of them.  No transfer
 * runs then: an engine configures its devices once, at its start, and is made on a
 * quiet port.
 */
void
smlm_zephyr_i2c_configure(void *state, const int64_t parameters[],
    const uint8_t strings[], uint32_t end)
{
	smlm_bus_client_t *const client = state;
	const uint32_t at = (uint32_t)(client - smlm_zephyr_i2c_parts[0]);
	const uint32_t bus = at / SMLM_ZEPHYR_I2C_PARTS;
	const uint32_t place = at % SMLM_ZEPHYR_I2C_PARTS;
	work_t *const work = &works[bus];

	smlm_i2c_configure(state, parameters, strings, end);
	client->bus = &work->bus;
	client->bytes = bytes[bus][place];
	client->ready = &smlm_zephyr_i2c_ready[bus][place];
	client->size = SMLM_ZEPHYR_I2C_ROOM;
	work->bus = (smlm_bus_t){
		.driver = &driver,
		.clients = smlm_zephyr_i2c_parts[bus],
		.client_count = SMLM_ZEPHYR_I2C_PARTS,
		.turn_bound = ticks_of(TURN_US),
		.answer_bound = SMLM_ZEPHYR_I2C_PARTS *
		    (ticks_of(TURN_US) + ticks_of(STOP_US))
	};
	work->bus_at = SMLM_NEVER;
	work->step_at = SMLM_NEVER;
	smlm_zephyr_i2c_claim(bus, smlm_zephyr_i2c_pads[bus].data,
	    smlm_zephyr_i2c_pads[bus].clock);
}

/* A bus that no program has had has no driver yet. */
bool
smlm_zephyr_i2c_quiet(void)
{
	for (uint32_t i = 0; i < SMLM_ZEPHYR_I2C_BUSES; i++) {
		if (works[i].bus.driver != NULL &&
		    (!smlm_bus_quiet(&works[i].bus) || due(&works[i]) != SMLM_NEVER))
			return (false);
	}
	return (true);
}
