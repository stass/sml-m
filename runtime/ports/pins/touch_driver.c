/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The driver of pads that feel a finger: touch.h. */

#include "touch.h"

/*
 * A look is free of a finger where it is not longer than the pad's own time by these steps, or
 * by half of it where that is more: two steps are what a look may be off at its two ends, and
 * one is beyond them.  A finger needs the apart steps more.  They are more than two looks at a
 * steady pad differ by, so that one which lies at a limit is not there and gone by turns.
 */
enum { LEAST_STEPS = 3, APART_STEPS = 2 };

/* The time that a pad which is not up has had in a turn that no handler cut short. */
enum { WHOLE_TURN = SMLM_TOUCH_TURN - 3 };

/*
 * The looks, 37 seconds of them, behind which an own time that they are longer than is longer
 * by a step: damp air needs less, and a finger's touch is to last.  One that is not longer
 * counts against so many of them, so that a rare one which the hum lifts does not hold the own
 * time down.
 */
enum { LONGER_LOOKS = 4096, AGAINST = 64 };

static_assert(SMLM_TOUCH_TURN <= UINT8_MAX, "a look is kept as a byte");

smlm_ready_t smlm_touch_ready[SMLM_TOUCH_TURNS];

const uint8_t smlm_touch_every_end[SMLM_KINDS_ENDS_Touch_pad] = {
	SMLM_KINDS_END_Touch_pad_release,
};

/* The pad of each turn that is asked for, or null; and whose turn it is. */
static smlm_touch_t	*asked_for[SMLM_TOUCH_TURNS];
static uint32_t		 turn_now;

static uint32_t
pin_of(const smlm_touch_t *touch)
{
	return (smlm_touch_pins[touch->turn]);
}

static bool
none_is_asked_for(void)
{
	for (uint32_t turn = 0; turn < SMLM_TOUCH_TURNS; turn++)
		if (asked_for[turn] != NULL)
			return (false);
	return (true);
}

/* Nothing is known of the pad.  The turns begin with the first pad. */
static void
begin(smlm_touch_t *touch)
{
	touch->stage = SMLM_TOUCH_RESTS;
	touch->own = SMLM_TOUCH_TURN;
	for (uint32_t i = 0; i < SMLM_TOUCH_LOOKS; i++)
		touch->looks[i] = SMLM_TOUCH_TURN;
	touch->longer = 0;
	touch->place_next = 0;
	touch->is_down = false;
	if (none_is_asked_for())
		smlm_touch_take_turns(true);
	asked_for[touch->turn] = touch;
}

/* The looks of this length and above say that no finger is gone. */
static uint32_t
free_below(const smlm_touch_t *touch)
{
	return (touch->own + (touch->own / 2 > LEAST_STEPS ? touch->own / 2 : LEAST_STEPS));
}

/* The looks of this length and above say that a finger is there. */
static uint32_t
felt_from(const smlm_touch_t *touch)
{
	return (free_below(touch) + APART_STEPS);
}

/* Learns the pad's own time from a look and the two before it, of which longest is one. */
static void
learn(smlm_touch_t *touch, uint32_t time, uint32_t longest)
{
	if (longest < touch->own) {
		touch->own = (uint8_t)longest;
		touch->longer = 0;
	} else if (time <= touch->own) {
		touch->longer -= touch->longer < AGAINST ? touch->longer : AGAINST;
	} else if (++touch->longer == LONGER_LOOKS) {
		touch->own++;
		touch->longer = 0;
	}
}

/*
 * A look is over, and took so many steps.  Answers whether the pad signaled.  With an own time
 * of about a turn, as of a pad that was never up, no look is long enough for a finger.
 *
 * A finger is there once the shortest of the last looks says so, and gone once the longest
 * does.  The pad's own time is then no shorter than that longest.  So a finger which stayed
 * until the own time had grown to it is the pad's, and does not come and go by turns.
 */
static bool
looked(smlm_touch_t *touch, uint32_t time)
{
	uint32_t shortest = time, longest = time;
	bool is_down;

	touch->looks[touch->place_next] = (uint8_t)time;
	touch->place_next = (touch->place_next + 1) % SMLM_TOUCH_LOOKS;
	for (uint32_t i = 0; i < SMLM_TOUCH_LOOKS; i++) {
		if (touch->looks[i] < shortest)
			shortest = touch->looks[i];
		if (touch->looks[i] > longest)
			longest = touch->looks[i];
	}
	learn(touch, time, longest);
	is_down = touch->is_down ? longest >= free_below(touch) : shortest >= felt_from(touch);
	if (is_down == touch->is_down)
		return (false);
	touch->is_down = is_down;
	if (!is_down && longest > touch->own) {
		touch->own = (uint8_t)longest;
		touch->longer = 0;
	}
	smlm_device_ready(touch->ready);
	return (true);
}

/*
 * The turn of a pad that was let go is over.  Answers whether the pad signaled.
 *
 * One that is not up yet has only had less time than it needs.  That says something where it is
 * a finger's time already or the turn was whole, and nothing of one that late handlers cut
 * short.
 */
static bool
turn_ends(smlm_touch_t *touch)
{
	uint32_t time;
	const bool is_up = smlm_touch_is_up(&time);

	touch->stage = SMLM_TOUCH_RESTS;
	smlm_touch_rest(pin_of(touch));
	if (!is_up && time < felt_from(touch) && time < WHOLE_TURN)
		return (false);
	return (looked(touch, time < SMLM_TOUCH_TURN ? time : SMLM_TOUCH_TURN));
}

/*
 * A pad has its time where it was low for the whole turn before.  Behind its turn it is not
 * read any more: the level of one that is not up yet may be neither.  The next one is low for
 * a turn more where the hardware is not ready for it, and for one only: it is not asked again,
 * as it might never be ready.
 */
bool
smlm_touch_next(void)
{
	smlm_touch_t *const ends = asked_for[turn_now];
	smlm_touch_t *begins, *follows;
	bool signaled = false;

	if (ends != NULL && ends->stage == SMLM_TOUCH_RISES) {
		signaled = turn_ends(ends);
		if (!smlm_touch_is_ready())
			return (signaled);
	}
	turn_now = (turn_now + 1) % SMLM_TOUCH_TURNS;
	begins = asked_for[turn_now];
	if (begins != NULL && begins->stage == SMLM_TOUCH_LOW) {
		begins->stage = SMLM_TOUCH_RISES;
		smlm_touch_let_go(pin_of(begins));
	}
	follows = asked_for[(turn_now + 1) % SMLM_TOUCH_TURNS];
	if (follows != NULL) {
		follows->stage = SMLM_TOUCH_LOW;
		smlm_touch_pull(pin_of(follows));
	}
	return (signaled);
}

static uint64_t
touch_down(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	smlm_touch_t *const touch = state;
	const uint32_t before = smlm_touch_lock();
	bool is_down;

	(void)first;
	(void)second;
	(void)third;
	if (asked_for[touch->turn] == NULL)
		begin(touch);
	is_down = touch->is_down;
	smlm_touch_unlock(before);
	return (is_down);
}

/*
 * An engine configures its pads before a program asks for one, so whatever has a turn then
 * is a place of an engine that is gone, and its pad is left alone.
 */
void
smlm_touch_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_touch_t *const touch = storage;
	const uint32_t before = smlm_touch_lock();

	(void)parameters;
	(void)strings;
	(void)end;
	smlm_touch_take_turns(false);
	for (uint32_t turn = 0; turn < SMLM_TOUCH_TURNS; turn++) {
		if (asked_for[turn] != NULL)
			smlm_touch_rest(smlm_touch_pins[turn]);
		asked_for[turn] = NULL;
	}
	touch->turn = (uint8_t)smlm_number_of(state);
	touch->ready = ready;
	smlm_touch_rest(pin_of(touch));
	smlm_touch_unlock(before);
}

void
smlm_touch_reset(void *state, uint32_t end)
{
	smlm_touch_t *const touch = state;
	const uint32_t before = smlm_touch_lock();

	(void)end;
	asked_for[touch->turn] = NULL;
	smlm_touch_rest(pin_of(touch));
	if (none_is_asked_for())
		smlm_touch_take_turns(false);
	smlm_touch_unlock(before);
}

smlm_kinds_calls_Touch_pad_t smlm_touch_calls = {
	[SMLM_KINDS_OPERATION_Touch_pad_down] = touch_down,
};
