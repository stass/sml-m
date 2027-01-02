/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The debt of time (time_kept.h) under what a board can hear: a room, and floods of which
 * a part reaches no thread, with a receiver that is off while the debtor is spent.
 */

#include "smlm_bluetooth.h"
#include "time_kept.h"
#include "unit.h"

enum {
	SECOND = 1000000,	/* ticks, so one is a microsecond */
	TEN_SECONDS = 10 * SECOND,
	START = 2000,		/* what it takes to turn the receiver on, */
	STOP = 1000,		/* and off */
	/* The longest stretch in one piece that makes no debtor spent: the share is paid. */
	PIECE = SMLM_BLUETOOTH_KEPT_MOST_US * SMLM_BLUETOOTH_KEPT_SHARES /
	    (SMLM_BLUETOOTH_KEPT_SHARES - 1)
};

/* In each period a packet comes, which costs so much in an interrupt and in a thread. */
typedef struct flood {
	uint32_t	period, interrupt, thread;
	uint32_t	unseen;		/* and what the processor spends outside both */
} flood_t;

static smlm_time_kept_t kept;
static uint32_t now;
static bool is_on;		/* the receiver */

static struct {
	uint32_t	lost, stops;
	uint32_t	packets;	/* that came while the receiver was on */
	uint32_t	beyond;		/* the share, at the worst moment */
} so_far;

/* The clock is near its end, which each run of some seconds passes. */
static void
begin(void)
{
	now = UINT32_MAX - SECOND;
	is_on = true;
	so_far.lost = so_far.stops = so_far.packets = so_far.beyond = 0;
	smlm_time_kept_begin(&kept, SECOND, now);
}

static void
lose_in_interrupt(uint32_t ticks)
{
	smlm_time_kept_interrupt_begins(&kept, now);
	now += ticks;
	smlm_time_kept_interrupt_ends(&kept, now);
	so_far.lost += ticks;
}

static void
lose_in_thread(uint32_t ticks)
{
	smlm_time_kept_thread_runs(&kept, now, true);
	now += ticks;
	smlm_time_kept_thread_runs(&kept, now, false);
	so_far.lost += ticks;
}

static void
note_beyond(uint32_t passed)
{
	const uint32_t share = passed / SMLM_BLUETOOTH_KEPT_SHARES;

	if (so_far.lost > share && so_far.lost - share > so_far.beyond)
		so_far.beyond = so_far.lost - share;
}

static void
bear(flood_t flood)
{
	const uint32_t from = now;

	while (now - from < TEN_SECONDS) {
		const uint32_t came = now;
		const bool was_on = is_on;

		if (is_on) {
			lose_in_interrupt(flood.interrupt);
			lose_in_thread(flood.thread);
			now += flood.unseen;
			so_far.lost += flood.unseen;
			so_far.packets++;
		}
		is_on = smlm_time_kept_wait(&kept, now) == 0;
		if (was_on && !is_on) {
			lose_in_thread(STOP);
			so_far.stops++;
		} else if (!was_on && is_on) {
			lose_in_thread(START);
			smlm_time_kept_listens(&kept, now);
		}
		note_beyond(now - from);
		if (now - came < flood.period)
			now = came + flood.period;
	}
}

/* No more than the share is lost at any moment, and a start, a debt with its packet and a stop. */
static void
test_floods(smlm_unit_t *unit)
{
	/* Whole packets, of which a thread is told, and then damaged ones. */
	static const flood_t floods[] = { { 200, 40, 160, 0 }, { 400, 50, 250, 0 },
	    { 5000, 400, 2000, 0 }, { 200, 120, 0, 0 }, { 100, 100, 0, 0 } };

	for (size_t i = 0; i < sizeof(floods) / sizeof(floods[0]); i++) {
		begin();
		bear(floods[i]);
		SMLM_CHECK(unit, so_far.stops > 0);
		SMLM_CHECK(unit, so_far.beyond <= START + PIECE + STOP +
		    floods[i].interrupt + floods[i].thread);
	}
}

/*
 * In all the engine keeps three quarters of its time, though interrupts and changes of
 * thread cost it more than is counted: here 26 microseconds for each packet of 276.
 */
static void
test_quarter(smlm_unit_t *unit)
{
	begin();
	bear((flood_t){ 400, 100, 176, 26 });
	SMLM_CHECK(unit, so_far.stops > 0);
	SMLM_CHECK(unit, so_far.lost <= TEN_SECONDS / 4);
}

/* A busy room is below the share, and the receiver stays on. */
static void
test_room(smlm_unit_t *unit)
{
	begin();
	bear((flood_t){ 2000, 50, 250, 0 });
	SMLM_CHECK_EQ(unit, so_far.stops, 0);
}

/* A start that costs more than the debt may grow by is not the end of listening. */
static void
test_start_is_dear(smlm_unit_t *unit)
{
	begin();
	bear((flood_t){ 400, 50, 250, 0 });
	SMLM_CHECK(unit, so_far.packets >= so_far.stops * 2);
	/* The flood is over, and the receiver goes on once and stays on. */
	so_far.stops = so_far.packets = 0;
	bear((flood_t){ 2000, 50, 150, 0 });
	SMLM_CHECK(unit, so_far.stops == 0 && so_far.packets > 0);
}

/* A quiet hour is no credit. */
static void
test_no_credit(smlm_unit_t *unit)
{
	begin();
	for (uint32_t i = 0; i < 360; i++) {
		now += TEN_SECONDS;
		SMLM_CHECK_EQ(unit, smlm_time_kept_wait(&kept, now), 0);
	}
	lose_in_thread(PIECE + 1);
	SMLM_CHECK(unit, smlm_time_kept_wait(&kept, now) > 0);
}

/* The receiver is off until all is paid, and not until a little is. */
static void
test_paid_whole(smlm_unit_t *unit)
{
	begin();
	lose_in_thread(PIECE + 1);
	now += smlm_time_kept_wait(&kept, now) - 1;
	SMLM_CHECK_EQ(unit, smlm_time_kept_wait(&kept, now), 1);
	now++;
	SMLM_CHECK_EQ(unit, smlm_time_kept_wait(&kept, now), 0);
}

/* An interrupt within another, and both in a thread above, are one stretch of time. */
static void
test_within(smlm_unit_t *unit)
{
	begin();
	smlm_time_kept_thread_runs(&kept, now, true);
	smlm_time_kept_interrupt_begins(&kept, now += 100);
	smlm_time_kept_interrupt_begins(&kept, now += 100);
	smlm_time_kept_interrupt_ends(&kept, now += 100);
	smlm_time_kept_interrupt_ends(&kept, now += 100);
	smlm_time_kept_thread_runs(&kept, now += 100, false);
	SMLM_CHECK(unit, kept.owed == 500 * (SMLM_BLUETOOTH_KEPT_SHARES - 1));
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_floods),
	SMLM_UNIT_CASE(test_quarter),
	SMLM_UNIT_CASE(test_room),
	SMLM_UNIT_CASE(test_start_is_dear),
	SMLM_UNIT_CASE(test_no_credit),
	SMLM_UNIT_CASE(test_paid_whole),
	SMLM_UNIT_CASE(test_within),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
