/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of pads that feel a finger (ports/pins/touch_driver.c) over pads that the test
 * plays: each comes up after a time of its own, which a finger makes longer and a hum makes
 * longer or shorter, and the handler of the turns can be late.  Time is counted in the
 * driver's steps.  SMLM_TOUCH_SOURCE is the driver's source, or one with a fault planted in it.
 */

#include <string.h>

#include "unit.h"

#include SMLM_TOUCH_SOURCE

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	PADS = SMLM_TOUCH_TURNS, TURN = SMLM_TOUCH_TURN, ROUND = PADS * TURN,
	SECOND = SMLM_TOUCH_STEPS_A_SECOND, MINUTE = 60 * SECOND, HOUR = 60 * MINUTE,
	/* Until an answer, 30 ms; and a time that is enough to learn in. */
	SOON = 30 * SECOND / 1000, LEARNED = SECOND,
	/* What a pad and a finger on it take, and a pad that is never up. */
	OWN = 5, FINGER = 12, NEVER = 1000000,
	/* For which the hardware is busy behind a pad's edge. */
	EDGE = 3,
	FIRST_PIN = 30
};

const uint8_t smlm_touch_pins[SMLM_TOUCH_TURNS] = { FIRST_PIN, FIRST_PIN + 1, FIRST_PIN + 2,
	FIRST_PIN + 3 };

typedef enum { LEFT, PULLED, LET_GO } state_t;

static struct {
	state_t		state;
	uint32_t	own, finger;
	uint64_t	since;		/* in its state */
	uint32_t	pulls;
} pads[PADS];

/*
 * The clock, when the next turn is due and how late its handler may be, the pad that was let go
 * last, by how many steps its looks differ, whether the supply hums, whether the hardware is busy with an edge, and the breaches.
 */
static struct {
	uint64_t	now, due;
	uint32_t	one_in, late, looks, calls, locked, seed, timed, spread;
	bool		takes, hums, is_busy;
	const char	*fault;
} port;

static smlm_touch_t	places[PADS];

static void
hold(bool holds, const char *what)
{
	if (!holds && port.fault == NULL)
		port.fault = what;
}

/* A number below count, the same ones in each run. */
static uint32_t
draw(uint32_t count)
{
	port.seed = port.seed * 1664525 + 1013904223;
	return ((port.seed >> 8) % count);
}

static void
put(uint32_t pin, state_t state)
{
	hold(port.locked > 0, "a pad changed outside the lock");
	pads[pin - FIRST_PIN].state = state;
	pads[pin - FIRST_PIN].since = port.now;
}

void
smlm_touch_rest(uint32_t pin)
{
	put(pin, LEFT);
}

void
smlm_touch_pull(uint32_t pin)
{
	put(pin, PULLED);
	pads[pin - FIRST_PIN].pulls++;
}

void
smlm_touch_let_go(uint32_t pin)
{
	hold(pads[pin - FIRST_PIN].state == PULLED, "a pad let go that was not low");
	for (uint32_t i = 0; i < PADS; i++)
		hold(pads[i].state != LET_GO, "two pads timed at once");
	hold(!port.is_busy, "a pad let go beside another one's edge");
	port.timed = pin - FIRST_PIN;
	put(pin, LET_GO);
}

/*
 * A step more or less is what the hardware is off.  The hum makes a pad with a finger look as
 * if it had none, and one without as if it had one, in two looks of each three.
 */
bool
smlm_touch_is_up(uint32_t *time)
{
	const uint32_t pad = port.timed;
	const bool hums = port.looks++ % 3 != 2 && port.hums;
	const bool is_slow = (pads[pad].finger > 0) != hums;
	const uint32_t needs = pads[pad].own + (!is_slow ? 0 : hums ? FINGER : pads[pad].finger) +
	    (pads[pad].own > 0 ? draw(port.spread + 1) : 0);
	const uint64_t since = port.now - pads[pad].since;

	hold(pads[pad].state == LET_GO, "a time of a pad that is not timed");
	*time = since < needs ? (uint32_t)since : needs;
	port.is_busy = since >= needs && since < needs + EDGE;
	return (since >= needs);
}

bool
smlm_touch_is_ready(void)
{
	const bool is_busy = port.is_busy;

	port.is_busy = false;
	return (!is_busy);
}

void
smlm_touch_take_turns(bool takes)
{
	hold(port.locked > 0, "turns changed outside the lock");
	hold(!takes || !port.takes, "turns begun twice");
	port.takes = takes;
	port.due = port.now + TURN;
}

uint32_t
smlm_touch_lock(void)
{
	return (port.locked++);
}

void
smlm_touch_unlock(uint32_t before)
{
	port.locked = before;
}

/* Lets so many steps pass, with a handler at each turn, which is late now and then. */
static void
pass(uint64_t steps)
{
	const uint64_t end = port.now + steps;

	while (port.takes && port.due <= end) {
		const uint64_t due = port.due;
		const bool is_late = port.one_in > 0 && draw(port.one_in) == 0;

		if (due > port.now)
			port.now = due;
		port.now += is_late ? draw(port.late) : 0;
		port.locked++;
		(void)smlm_touch_next();
		port.locked--;
		port.calls++;
		port.due = due + TURN;
	}
	if (end > port.now)
		port.now = end;
}

static bool
down(uint32_t pad)
{
	return (smlm_touch_calls[SMLM_KINDS_OPERATION_Touch_pad_down](&places[pad], 0, 0,
	    0) != 0);
}

/* What an engine does with a flag, which it clears before the program asks. */
static bool
signaled(uint32_t pad)
{
	const bool was = smlm_touch_ready[pad].signaled != 0;

	smlm_touch_ready[pad].signaled = 0;
	return (was);
}

static void
start(void)
{
	port = (typeof(port)){ .seed = 1, .spread = 1 };
	memset(pads, 0, sizeof(pads));
	for (uint32_t pad = 0; pad < PADS; pad++) {
		pads[pad].own = OWN;
		pads[pad].state = PULLED;
		smlm_touch_configure(SMLM_NUMBER_STATE(pad), &smlm_touch_ready[pad],
		    &places[pad], NULL, NULL, SMLM_KINDS_END_Touch_pad_release);
		smlm_touch_ready[pad].signaled = 0;
	}
}

static void
end(uint32_t pad)
{
	smlm_touch_reset(&places[pad], SMLM_KINDS_END_Touch_pad_release);
}

/* Every pad asked for, and its own time learned. */
static void
start_all(void)
{
	start();
	for (uint32_t pad = 0; pad < PADS; pad++)
		(void)down(pad);
	pass(LEARNED);
}

/* Nothing is done to a pad that nobody asks for. */
static void
test_rests_until_asked(smlm_unit_t *unit)
{
	start();
	pass(SECOND);
	for (uint32_t pad = 0; pad < PADS; pad++)
		SMLM_CHECK(unit, pads[pad].state == LEFT);
	SMLM_CHECK_EQ(unit, port.calls, 0);
	SMLM_CHECK(unit, !down(1));
	pass(SECOND);
	SMLM_CHECK(unit, pads[1].pulls > 0);
	SMLM_CHECK_EQ(unit, pads[0].pulls + pads[2].pulls + pads[3].pulls, 0);
	SMLM_CHECK(unit, port.fault == NULL);
}

/* A finger is there and gone within 30 ms, whenever it comes, and each is told once. */
static void
test_touch(smlm_unit_t *unit)
{
	for (uint32_t pad = 0; pad < PADS; pad++)
		for (uint32_t phase = 0; phase < ROUND; phase += 7) {
			start_all();
			pass(phase);
			pads[pad].finger = FINGER;
			pass(SOON);
			for (uint32_t other = 0; other < PADS; other++) {
				SMLM_CHECK_EQ(unit, signaled(other), other == pad);
				SMLM_CHECK_EQ(unit, down(other), other == pad);
			}
			pass(SECOND);
			SMLM_CHECK(unit, !signaled(pad) && down(pad));
			pads[pad].finger = 0;
			pass(SOON);
			SMLM_CHECK(unit, signaled(pad) && !down(pad));
			SMLM_CHECK(unit, port.fault == NULL);
		}
}

/* A person who joins the pad to ground keeps it from coming up at all. */
static void
test_held_to_ground(smlm_unit_t *unit)
{
	start_all();
	pads[0].finger = NEVER;
	pass(SOON);
	SMLM_CHECK(unit, down(0));
	pads[0].finger = 0;
	pass(SOON);
	SMLM_CHECK(unit, !down(0));
}

/* How often a pad signals in so long a time, in which no finger comes. */
static uint32_t
signals_in(uint64_t time)
{
	uint32_t signals = 0;

	for (uint64_t at = 0; at < time; at += SOON) {
		pass(SOON);
		for (uint32_t pad = 0; pad < PADS; pad++)
			signals += signaled(pad);
	}
	return (signals);
}

/*
 * An hour in which every other handler is late by up to a millisecond, as beside the radio,
 * and an hour in which one in ten is late by up to a turn, so that a pad may have no time to
 * come up in its own.  Neither touches a pad, and a finger is still told.
 */
static void
test_late_handlers(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	one_in, late;
	} beside[] = { { 2, SECOND / 1000 }, { 10, TURN } };

	for (uint32_t i = 0; i < COUNT(beside); i++) {
		start_all();
		port.one_in = beside[i].one_in;
		port.late = beside[i].late;
		SMLM_CHECK_EQ(unit, signals_in(HOUR), 0);
		pads[2].finger = FINGER;
		pass(SOON + port.late);
		SMLM_CHECK(unit, signaled(2) && down(2));
		SMLM_CHECK_EQ(unit, signals_in(MINUTE), 0);
		SMLM_CHECK(unit, port.fault == NULL);
	}
}

/* A hum that spoils two looks of three makes no touch and ends none. */
static void
test_hum(smlm_unit_t *unit)
{
	start_all();
	port.hums = true;
	SMLM_CHECK_EQ(unit, signals_in(HOUR), 0);
	port.hums = false;
	pads[1].finger = FINGER;
	pass(SOON);
	SMLM_CHECK(unit, signaled(1) && down(1));
	port.hums = true;
	SMLM_CHECK_EQ(unit, signals_in(MINUTE), 0);
	SMLM_CHECK(unit, down(1));
}

/*
 * A processor that stood still for a tenth of a second has every turn of it at once behind
 * that.  They are no looks, so each pad is as it was.
 */
static void
test_stall(smlm_unit_t *unit)
{
	start_all();
	pads[1].finger = NEVER;
	pass(SOON);
	SMLM_CHECK(unit, signaled(1) && down(1));
	for (uint32_t i = 0; i < 100; i++) {
		port.now += SECOND / 10;
		SMLM_CHECK_EQ(unit, signals_in(SECOND), 0);
	}
	SMLM_CHECK(unit, !down(0) && down(1) && !down(2));
	pads[2].finger = FINGER;
	pass(SOON);
	SMLM_CHECK(unit, signaled(2) && port.fault == NULL);
}

/*
 * A finger of any time above the least, up to one behind the turn, touches its own pad and no
 * other, and is told once as it comes and once as it goes.
 */
static void
test_any_finger(smlm_unit_t *unit)
{
	for (uint32_t finger = 5; finger < TURN + 10; finger++) {
		start_all();
		pads[1].finger = finger;
		pass(2 * SOON);
		SMLM_CHECK(unit, signaled(1) && down(1));
		SMLM_CHECK_EQ(unit, signals_in(10 * SECOND), 0);
		pads[2].finger = FINGER;
		pass(2 * SOON);
		SMLM_CHECK(unit, signaled(2) && down(2));
		SMLM_CHECK_EQ(unit, signals_in(10 * SECOND), 0);
		SMLM_CHECK(unit, down(1) && down(2) && !down(0) && !down(3));
		SMLM_CHECK(unit, port.fault == NULL);
	}
}

/*
 * A finger whose looks differ by more steps than the hardware makes is told once as it comes,
 * and once as it has become the pad's.
 */
static void
test_unsteady(smlm_unit_t *unit)
{
	for (uint32_t finger = 5; finger < 20; finger++) {
		start_all();
		port.spread = 4;
		pads[0].finger = finger;
		SMLM_CHECK_EQ(unit, signals_in(HOUR / 2), 2);
		SMLM_CHECK(unit, !down(0));
	}
}

/* A pad that never comes up again is the pad's in the end, and told once. */
static void
test_held_for_hours(smlm_unit_t *unit)
{
	start_all();
	pads[0].finger = NEVER;
	pass(SOON);
	SMLM_CHECK(unit, signaled(0) && down(0));
	SMLM_CHECK_EQ(unit, signals_in(HOUR), 1);
	SMLM_CHECK(unit, !down(0));
}

/* What was clipped on is learned, also where the hum lifts a look at it each half a minute. */
static void
test_clipped_on(smlm_unit_t *unit)
{
	start_all();
	pads[0].own = 20;
	for (uint32_t i = 0; i < 60; i++) {
		pass(MINUTE / 2);
		pads[0].own = 0;
		pass(ROUND);
		pads[0].own = 20;
	}
	SMLM_CHECK(unit, signaled(0) && !down(0));
	pads[0].finger = FINGER + 5;
	pass(SOON);
	SMLM_CHECK(unit, down(0));
}

/* A pad that gets slower by a step in two minutes is not touched, and is felt behind it. */
static void
test_drift(smlm_unit_t *unit)
{
	start_all();
	for (uint32_t i = 0; i < 10; i++) {
		pads[3].own++;
		pass(2 * MINUTE);
		SMLM_CHECK(unit, !signaled(3) && !down(3));
	}
	pads[3].finger = FINGER;
	pass(SOON);
	SMLM_CHECK(unit, signaled(3) && down(3));
	/* A finger that stays is there for minutes, and then the pad's, which is told once. */
	SMLM_CHECK_EQ(unit, signals_in(MINUTE), 0);
	SMLM_CHECK(unit, down(3));
	SMLM_CHECK_EQ(unit, signals_in(HOUR), 1);
	SMLM_CHECK(unit, !down(3));
}

/* A finger that is there from the start is told once it has gone and come again. */
static void
test_finger_at_the_start(smlm_unit_t *unit)
{
	start();
	pads[0].finger = FINGER;
	SMLM_CHECK(unit, !down(0));
	pass(SECOND);
	SMLM_CHECK(unit, !down(0) && !signaled(0));
	pads[0].finger = 0;
	pass(SECOND);
	SMLM_CHECK(unit, !down(0) && !signaled(0));
	pads[0].finger = FINGER;
	pass(SOON);
	SMLM_CHECK(unit, down(0) && signaled(0));
}

/* A pad that never comes up is unknown and not touched, and one that is held high neither. */
static void
test_held(smlm_unit_t *unit)
{
	start();
	pads[0].finger = NEVER;
	pads[1].own = 0;
	(void)down(0);
	(void)down(1);
	pass(HOUR);
	SMLM_CHECK(unit, !down(0) && !signaled(0));
	SMLM_CHECK(unit, !down(1) && !signaled(1));
	SMLM_CHECK(unit, port.fault == NULL);
}

/* What one holder knew is nothing to the next, and the other pads go on. */
static void
test_end(smlm_unit_t *unit)
{
	for (uint32_t phase = 0; phase < ROUND; phase += 5) {
		start_all();
		pads[0].finger = FINGER;
		pass(SECOND + phase);
		SMLM_CHECK(unit, down(0));
		end(0);
		SMLM_CHECK(unit, pads[0].state == LEFT);
		SMLM_CHECK(unit, port.takes);
		(void)signaled(0);
		pads[0].pulls = 0;
		pass(SECOND);
		SMLM_CHECK_EQ(unit, pads[0].pulls, 0);
		SMLM_CHECK(unit, !down(0));
		pass(SECOND);
		SMLM_CHECK(unit, !down(0) && !signaled(0));
		for (uint32_t pad = 0; pad < PADS; pad++)
			end(pad);
		SMLM_CHECK(unit, !port.takes);
		for (uint32_t pad = 0; pad < PADS; pad++)
			SMLM_CHECK(unit, pads[pad].state == LEFT);
		SMLM_CHECK(unit, port.fault == NULL);
	}
}

/* The places of an engine that is gone are not written, and the next one's pads are felt. */
static void
test_engine_gone(smlm_unit_t *unit)
{
	smlm_touch_t before[PADS];

	start_all();
	pass(TURN);
	memcpy(before, places, sizeof(before));
	smlm_touch_configure(SMLM_NUMBER_STATE(0), &smlm_touch_ready[0], &places[0], NULL, NULL,
	    SMLM_KINDS_END_Touch_pad_release);
	for (uint32_t pad = 0; pad < PADS; pad++)
		SMLM_CHECK(unit, pads[pad].state == LEFT);
	(void)down(0);
	pass(SECOND);
	pads[0].finger = FINGER;
	pass(SOON);
	SMLM_CHECK(unit, down(0));
	SMLM_CHECK(unit, port.fault == NULL);
	SMLM_CHECK_EQ(unit, memcmp(&before[1], &places[1], (PADS - 1) * sizeof(places[0])), 0);
}

/* The handlers that touched pads cost, one pad or four, and the looks at each. */
static void
test_cost(smlm_unit_t *unit)
{
	start_all();
	port.calls = 0;
	for (uint32_t pad = 0; pad < PADS; pad++)
		pads[pad].pulls = 0;
	pass(SECOND);
	SMLM_CHECK(unit, port.calls <= 443);
	for (uint32_t pad = 0; pad < PADS; pad++)
		SMLM_CHECK(unit, pads[pad].pulls >= 110 && pads[pad].pulls <= 111);
	SMLM_CHECK(unit, sizeof(smlm_touch_t) <= 24);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_rests_until_asked),
		SMLM_UNIT_CASE(test_touch),
		SMLM_UNIT_CASE(test_held_to_ground),
		SMLM_UNIT_CASE(test_late_handlers),
		SMLM_UNIT_CASE(test_hum),
		SMLM_UNIT_CASE(test_stall),
		SMLM_UNIT_CASE(test_any_finger),
		SMLM_UNIT_CASE(test_unsteady),
		SMLM_UNIT_CASE(test_held_for_hours),
		SMLM_UNIT_CASE(test_clipped_on),
		SMLM_UNIT_CASE(test_drift),
		SMLM_UNIT_CASE(test_finger_at_the_start),
		SMLM_UNIT_CASE(test_held),
		SMLM_UNIT_CASE(test_end),
		SMLM_UNIT_CASE(test_engine_gone),
		SMLM_UNIT_CASE(test_cost),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
