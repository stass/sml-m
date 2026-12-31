/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a board's I2C buses (i2c.h, i2c_buses.h), over controllers that move
 * a whole transfer by themselves (smlm_zephyr.h).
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
 * 40 ms to hold the clock; one that is asked to stop, 1 ms, some ten bytes.  Both are of
 * the slow clock, and the fast one takes less.
 */
enum { TURN_US = 50000, STOP_US = 1000 };

/* The clocks that free a data line, a byte and its acknowledgment, each of two halves. */
enum { FREEING_CLOCKS = 2 * 9 };

/*
 * A half in microseconds, longer than the kernel's timer is late by itself, so that each
 * half lasts on the wire.  Where a handler is later still, some are too short for the part,
 * and an exchange that finds the line still low fails; the next one clocks it again.
 */
enum { HALF_CLOCK_US = 100 };

smlm_ready_t smlm_zephyr_i2c_ready[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];

/* Where a transfer is from its start to its report. */
typedef enum phase : uint8_t {
	NONE,		/* no transfer */
	FREEING,	/* the data line is clocked first */
	READY,		/* the controller's handler is asked to begin it */
	RUNNING		/* the controller has it */
} phase_t;

/* A bus, and the transfer at its hardware, which is of the first in its queue. */
typedef struct work {
	smlm_bus_t	bus;
	uint32_t	clock;		/* of the bus in hertz, 0 without a part */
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
#ifndef SMLM_ZEPHYR_SEED_QUIET_UNRUNG
	/* Left out by a seeded fault: a host that waits for the quiet sleeps on. */
	smlm_zephyr_doorbell_ring();
#endif
}

/*
 * In the controller's handler, the transfer goes on the wire where both lines are free,
 * and fails where one is not.  One that was given up by now has its error already.
 * false for one that does not go, which is to be reported.
 */
static bool
begin(work_t *work)
{
	const smlm_bus_client_t *const c = work->bus.first;
	const uint32_t number = number_of(work);

	if (!smlm_zephyr_i2c_data_high(number) || !smlm_zephyr_i2c_clock_high(number))
		work->error = SMLM_I2C_FAILED;
	if (work->error == 0 && c->count + c->wanted > 0) {
		work->phase = RUNNING;
		smlm_zephyr_i2c_begin(number, work->clock >= SMLM_I2C_FAST, c->part,
		    c->bytes, c->count, c->wanted);
		return (true);
	}
	return (false);
}

static void
i2c_start(smlm_bus_t *bus, const smlm_bus_client_t *client)
{
	work_t *const work = work_of(bus);
	const uint32_t number = number_of(work);

	(void)client;
	work->error = 0;
	if (smlm_zephyr_i2c_clock_high(number) && !smlm_zephyr_i2c_data_high(number)) {
		work->phase = FREEING;
		work->freeing = FREEING_CLOCKS;
		work->step_at = smlm_zephyr_now() + ticks_of(HALF_CLOCK_US);
		return;
	}
	work->phase = READY;
	smlm_zephyr_i2c_pend(number);
}

static void
ask_for_stop(work_t *work)
{
	smlm_zephyr_i2c_stop(number_of(work));
#ifndef SMLM_ZEPHYR_SEED_STOP_UNBOUNDED
	/* Left out by a seeded fault: the end of a transfer that cannot stop. */
	work->step_at = smlm_zephyr_now() + ticks_of(STOP_US);
#endif
}

/* A transfer that has not begun is reported by itself, and soon. */
static void
i2c_abort(smlm_bus_t *bus)
{
	work_t *const work = work_of(bus);

	work->error = SMLM_I2C_FAILED;
	if (work->phase != RUNNING)
		return;
	ask_for_stop(work);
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
 * A transfer that failed is asked to stop, which not every controller does by itself, and
 * its stop is the end of it.  Where none comes, the bound of a stop is.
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
		if (!seen->stopped) {
			ask_for_stop(work);
			arm_alarm(work);
		}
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
		work->step_at = now + ticks_of(HALF_CLOCK_US);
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
	if (now >= work->bus_at)
		smlm_bus_expired(&work->bus, now);
	arm_alarm(work);
	smlm_zephyr_doorbell_ring();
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
smlm_zephyr_i2c_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_zephyr_i2c_bus_t *const bus = state;
	work_t *const work = &works[bus->number];

	(void)strings;
	(void)end;
	smlm_i2c_configure(storage, SMLM_ZEPHYR_I2C_ROOM, &work->bus, &work->clock,
	    ready, parameters);
	work->bus = (smlm_bus_t){
		.driver = &driver,
		.turn_bound = ticks_of(TURN_US),
		.answer_bound = SMLM_ZEPHYR_I2C_PARTS *
		    (ticks_of(TURN_US) + ticks_of(STOP_US))
	};
	work->bus_at = SMLM_NEVER;
	work->step_at = SMLM_NEVER;
	smlm_zephyr_i2c_claim(bus->number, bus->data, bus->clock);
}

/* An engine ends, and with it what its parts made of each bus's clock. */
void
smlm_zephyr_i2c_quiesce(void)
{
#ifndef SMLM_ZEPHYR_SEED_CLOCK_KEPT
	/* Left out by a seeded fault: the next engine's bus is no faster than this one's. */
	for (uint32_t i = 0; i < SMLM_ZEPHYR_I2C_BUSES; i++)
		works[i].clock = 0;
#endif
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
