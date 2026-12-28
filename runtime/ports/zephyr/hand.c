/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The hand on the button, and the motor: hand.h. */

#include "hand.h"
#include "serve.h"
#include "smlm_slot.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"
#include "smlmicro.h"

enum {
	/*
	 * How often the button is read, so that a hold is timed from near its begin, and
	 * the last feed is not much older than it; and a held one, whose release is then
	 * seen soon.
	 */
	LOOK_MS = 250,
	LOOK_AT_HELD_MS = 50,
	/* The motor's run, and the pause between two. */
	BUZZ_MS = 150,
};

/* ---- the motor ---------------------------------------------------------- */

/* The changes of the motor that are still to come, and when the next one is. */
static struct {
	uint32_t	changes;
	uint64_t	due;
} buzz;

static void
begin_buzz(uint32_t times, uint64_t now)
{
	buzz.changes = 2 * times;
	buzz.due = now;
}

/*
 * The motor stands still behind a buzz, also where the program had it run: its run
 * says nothing then.
 */
static uint64_t
pass_buzz(uint64_t now)
{
	if (buzz.changes == 0)
		return (SMLM_NEVER);
	if (now >= buzz.due) {
		buzz.changes--;
		smlm_zephyr_motor(buzz.changes % 2 != 0);
		buzz.due = now + smlm_ready_ticks(BUZZ_MS);
	}
	return (buzz.changes == 0 ? SMLM_NEVER : buzz.due);
}

/* ---- the button --------------------------------------------------------- */

/* A hold: since when, and whether it has lasted long enough. */
typedef struct {
	bool		held;
	bool		ripe;
	uint64_t	since;
} hold_t;

typedef enum { NOTHING, RIPENS, OPENS } hold_event_t;

static hold_event_t
step_hold(hold_t *hold, bool released, uint64_t now)
{
	const hold_t was = *hold;

	if (released) {
		*hold = (hold_t){ 0 };
		return (was.ripe ? OPENS : NOTHING);
	}
	if (!was.held)
		*hold = (hold_t){ .held = true, .since = now };
	if (was.ripe || now - hold->since <
	    smlm_ready_ticks(SMLM_SLOT_HOLD_MS))
		return (NOTHING);
	hold->ripe = true;
	return (RIPENS);
}

/* Any number but the one that says that there is none. */
static uint32_t
draw_number(void)
{
	const uint32_t drawn = smlm_zephyr_draw();

	return (drawn == SMLM_SLOT_NO_NUMBER ? SMLM_SLOT_NO_NUMBER + 1 : drawn);
}

uint64_t
smlm_ready_hand_pass(const smlm_restart_t *restart)
{
	static hold_t hold;
	const bool released = smlm_zephyr_feed_released();
	const uint64_t now = smlm_zephyr_now();
	uint64_t due;

	switch (step_hold(&hold, released, now)) {
	case NOTHING:
		break;
	case RIPENS:
		begin_buzz(1, now);
		break;
	case OPENS:
		/* The feed above gives the maker's loader the watchdog's period. */
		smlm_restart_with_mark(restart, SMLM_SLOT_MARK_KIND_LOAD,
		    draw_number());
		break;
	}
	due = pass_buzz(now);
	return (smlm_ready_earlier(due, now +
	    smlm_ready_ticks(hold.held ? LOOK_AT_HELD_MS : LOOK_MS)));
}

uint64_t
smlm_ready_listening_pass(bool listens)
{
	static bool told;
	const uint64_t now = smlm_zephyr_now();

	if (listens && !told) {
		told = true;
		begin_buzz(2, now);
	}
	return (pass_buzz(now));
}
