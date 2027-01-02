/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of the port's I2C bus (i2c.h, i2c_pads.h), over its hardware
 * (i2c_block.h).
 *
 * The controller holds the clock low while its queue of commands is empty, so a
 * handler that comes late costs time and no byte.  A reply has as many places in the
 * controller as there are commands on their way, so none is lost.
 *
 * What a part does to the bus ends in a report whatever it is.  A part that holds
 * the clock low has the bus's bound; then the controller is asked for a stop, which
 * needs a clock that is free, and where none comes it is taken off the bus.  A part
 * that holds the data line low, as one does that was cut off while it sent a 0, is
 * clocked until it lets go, and the exchange that found it so begins then, within the
 * same turn.
 */

#include "bus.h"
#include "i2c_block.h"
#include "i2c_pads.h"
#include "pins.h"
#include "unit_turn.h"

/*
 * A transfer has 50 ms at the hardware, which leaves a part of the 32 bytes each way
 * 40 ms to hold the clock; one that is asked to stop, 1 ms, some ten bytes.  Both are of
 * the slow clock, and the fast one takes less.
 */
enum {
	TURN_US = 50000,
	STOP_US = 1000,
	ANSWER_US = SMLM_RP2_I2C_PARTS * (TURN_US + STOP_US)
};

/*
 * The clocks that free a data line, a byte and its acknowledgment, each a time low
 * and one high.
 */
enum { FREEING_CLOCKS = 2 * 9, HALF_CLOCK_US = 10 };

smlm_ready_t smlm_rp2_i2c_ready[SMLM_RP2_I2C_PARTS];
const smlm_range_t smlm_rp2_i2c_admits[] =
    SMLM_I2C_ADMITS(SMLM_KINDS_LEAST_I2c_device_address,
    SMLM_KINDS_GREATEST_I2c_device_address);

static smlm_bus_driver_t driver;

/* Where a transfer is from its start to its report. */
typedef enum phase : uint8_t {
	NONE,		/* no transfer */
	FREEING,	/* the data line is clocked first */
	READY,		/* the controller's handler is asked to begin it */
	RUNNING		/* the controller has it */
} phase_t;

/*
 * The bus, and the transfer at the hardware, which is of the first in the bus's queue:
 * what of its commands was handed on, those that send first, and what of its reply
 * arrived.
 */
static struct {
	smlm_bus_t	 bus;
	uint32_t	 handed;
	uint32_t	 arrived;
	uint32_t	 error;		/* 0 until it failed */
	uint32_t	 freeing;	/* half clocks that are left */
	uint32_t	 data;		/* the pair, by its data line */
	uint32_t	 clock;		/* of the bus in hertz, 0 without a part */
	phase_t		 phase;
	/* By the clock that stands while no handler can run (unit_turn.h): */
	uint64_t	 bus_at;	/* the bus's alarm */
	uint64_t	 step_at;	/* the next half clock, or a stop's bound */
} work = {
	.bus = {
		.driver = &driver,
		.turn_bound = TURN_US,
		.answer_bound = ANSWER_US
	},
	.bus_at = SMLM_NEVER,
	.step_at = SMLM_NEVER
};

/* What the alarm is due for first. */
static uint64_t
due(void)
{
	return (work.bus_at < work.step_at ? work.bus_at : work.step_at);
}

static void
arm_alarm(void)
{
	i2c_block_alarm(smlm_rp2_alarm_for(due()));
}

/* The one report: the hardware has let go of the lines and of the bytes. */
static void
report(void)
{
	i2c_block_end(work.data);
	work.step_at = SMLM_NEVER;
	work.phase = NONE;
	smlm_i2c_report(&work.bus, work.error, smlm_rp2_served_us());
#ifndef SMLM_RP2_SEED_QUIET_UNRUNG
	/* Left out by a seeded fault: a host that waits for the quiet sleeps on. */
	smlm_rp2_doorbell_ring();
#endif
}

/*
 * Hands on the commands that there is room for, and asks for an interrupt where the
 * rest waits for room.  With as many replies on their way as fit, one of those
 * interrupts.
 */
static void
hand_on(void)
{
	const smlm_bus_client_t *const c = work.bus.first;
	const uint32_t data = work.data;
	const uint32_t all = c->count + c->wanted;
#ifndef SMLM_RP2_SEED_REPLIES_OVERRUN
	const uint32_t most = c->count + work.arrived + I2C_BLOCK_DEPTH;
#else
	/* Seeded fault: more replies asked for than the controller holds. */
	const uint32_t most = all;
#endif

	while (work.handed < all && work.handed < most && i2c_block_room(data)) {
		const uint32_t at = work.handed++;

		if (at < c->count)
			i2c_block_send(data, c->bytes[at], at + 1 == all);
		else
			i2c_block_ask(data, at > 0 && at == c->count, at + 1 == all);
	}
	i2c_block_listen(data, true, work.handed < all && work.handed < most);
}

/*
 * In the controller's handler, the transfer goes on the wire where both lines are free,
 * and fails where one is not.  One that was given up by now has its error already.
 * false for one that does not go, which is to be reported.
 */
static bool
begin(void)
{
	const smlm_bus_client_t *const c = work.bus.first;
	const uint32_t data = work.data;

	if (!i2c_block_high(data, I2C_BOTH))
		work.error = SMLM_I2C_FAILED;
	if (work.error == 0 && c->count + c->wanted > 0) {
		work.phase = RUNNING;
		i2c_block_begin(data, c->part, work.clock);
		hand_on();
		return (true);
	}
	return (false);
}

static void
i2c_start(smlm_bus_t *b, const smlm_bus_client_t *client)
{
	const uint32_t data = work.data;

	(void)b;
	(void)client;
	work.handed = 0;
	work.arrived = 0;
	work.error = 0;
	i2c_block_attend(data);
	if (i2c_block_high(data, I2C_CLOCK) && !i2c_block_high(data, I2C_DATA)) {
		work.phase = FREEING;
		work.freeing = FREEING_CLOCKS;
		work.step_at = 0;
		return;
	}
	work.phase = READY;
	i2c_block_pend(data);
}

/* A transfer that has not begun is reported by itself, and soon. */
static void
i2c_abort(smlm_bus_t *b)
{
	(void)b;
	if (work.phase != RUNNING) {
		work.error = SMLM_I2C_FAILED;
		return;
	}
	i2c_block_abort(work.data);
	/* Nothing more is handed on, and whatever stop comes next is the end. */
#ifndef SMLM_RP2_SEED_FILLED_ON
	work.error = SMLM_I2C_FAILED;
	i2c_block_listen(work.data, false, false);
#endif
#ifndef SMLM_RP2_SEED_STOP_UNBOUNDED
	/* Left out by a seeded fault: the end of a transfer that cannot stop. */
	work.step_at = smlm_rp2_served_us() + STOP_US;
#endif
}

static void
i2c_alarm(smlm_bus_t *b, uint64_t at)
{
	(void)b;
	work.bus_at = at;
	arm_alarm();
}

static smlm_bus_driver_t driver = { .start = i2c_start,
	.abort = i2c_abort, .alarm = i2c_alarm, .lock = smlm_rp2_unit_lock,
	.unlock = smlm_rp2_unit_unlock };

/*
 * The controller's interrupt.  A stop ends the transfer that was given up, or whose
 * every byte is through; any other is another controller's, before ours began.
 */
void
smlm_rp2_i2c_irq(void)
{
	const smlm_bus_client_t *const c = work.bus.first;
	const uint32_t data = work.data;
	bool stopped, through;

	if (work.phase != RUNNING) {
		/* A line that is being freed is the clock's handler's. */
		if (work.phase == READY && !begin())
			report();
		return;
	}
	/* Asked first: what came before a stop is there to be seen behind it. */
#ifndef SMLM_RP2_SEED_STOP_ASKED_LAST
	stopped = i2c_block_stopped(data);
#endif
	while (work.arrived < c->wanted && i2c_block_arrived(data) > 0)
		c->bytes[work.arrived++] = i2c_block_take(data);
	if (work.error == 0 && i2c_block_gave_up(data)) {
		work.error = i2c_block_unacknowledged(data) ?
		    SMLM_I2C_NO_ANSWER : SMLM_I2C_FAILED;
		i2c_block_listen(data, false, false);
	}
	through = work.arrived == c->wanted &&
	    work.handed == c->count + c->wanted && i2c_block_empty(data);
#ifdef SMLM_RP2_SEED_ANY_STOP
	/* Seeded fault: a stop of another controller is taken for ours. */
	through = true;
#endif
#ifdef SMLM_RP2_SEED_STOP_ASKED_LAST
	stopped = i2c_block_stopped(data);
#endif
	if (stopped && (work.error != 0 || through))
		report();
	else if (work.error == 0)
		hand_on();
}

/*
 * A half clock is due, or the transfer behind the last of them, or the stop that was
 * asked for did not come.  The transfer begins in the controller's handler, by when
 * one whose time passed meanwhile was given up.
 */
static void
step(void)
{
	const uint32_t data = work.data;

	if (work.freeing > 0) {
		work.freeing--;
		i2c_block_clock(data, work.freeing % 2 != 0);
#ifndef SMLM_RP2_SEED_CLOCKED_ON
		/* Left out by a seeded fault: the end at a line that is free. */
		if (work.freeing % 2 == 0 && i2c_block_high(data, I2C_DATA))
			work.freeing = 0;
#endif
		/* The clock rises, slowly by the pads' own pull-ups, before a start. */
		work.step_at = smlm_rp2_served_us() + HALF_CLOCK_US;
		return;
	}
	if (work.phase == FREEING) {
		work.phase = READY;
		work.step_at = SMLM_NEVER;
		i2c_block_pend(data);
		return;
	}
	report();
}

/* The bus's time.  Its alarm shares its priority with the controller's interrupt. */
void
smlm_rp2_bus_due(void)
{
	const uint64_t now = smlm_rp2_served_us();

	if (now >= work.step_at)
		step();
	if (now >= work.bus_at)
		smlm_bus_expired(&work.bus, now);
	arm_alarm();
	smlm_rp2_doorbell_ring();
}

/* The engine ends, and with it what its parts made of the clock. */
void
smlm_rp2_bus_ends(void)
{
#ifndef SMLM_RP2_SEED_CLOCK_KEPT
	/* Left out by a seeded fault: the next engine's bus is no faster than this one's. */
	work.clock = 0;
#endif
}

uint64_t
smlm_i2c_now(void)
{
	return (smlm_rp2_served_us());
}

/*
 * The pair's controller reaches no other pad.  It sends on every pad that selects it
 * and hears them all at once, and one engine has one pair: so another pad that still
 * selects it was held by an engine that is gone.
 */
static void
free_pads(uint32_t data)
{
#ifndef SMLM_RP2_SEED_I2C_PADS_KEPT
	/* Left out by a seeded fault: the old pair has what is sent, and hides a reply. */
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		if (pad / 2 != data / 2 &&
		    SMLM_RP2_I2C_OF(pad) == SMLM_RP2_I2C_OF(data) &&
		    i2c_block_given(pad))
			smlm_pin_release(pad);
#else
	(void)data;
#endif
}

/*
 * Every part gives the bus its pads, the same for all that one engine has.  No
 * transfer runs then, since an engine configures its devices once, at its start, and
 * is made on a quiet machine.
 */
void
smlm_rp2_i2c_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_rp2_i2c_pair_t *const pair = state;

	(void)strings;
	(void)end;
	smlm_i2c_configure(storage, SMLM_RP2_I2C_ROOM, &work.bus, &work.clock,
	    ready, parameters);
	free_pads(pair->data);
	i2c_block_claim(pair->data);
	work.data = pair->data;
}
