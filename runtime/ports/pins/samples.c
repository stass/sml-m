/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of sound: samples.h.
 *
 * Whoever changes what there is to play, a close or a report, tops the hardware up with
 * runs in the same step.  So a run is out, played or not and unreported, exactly while
 * the output is not at rest, and no other word says so.
 */

#include "samples.h"

enum {
	CUT = SMLM_KINDS_OPERATION_Samples_output_cut,
	OVER = SMLM_KINDS_OPERATION_Samples_output_over,
	SEND = SMLM_KINDS_OPERATION_Samples_output_send,
};

static_assert(sizeof(smlm_samples_run_t) ==
    SMLM_SAMPLES_RUN * sizeof(uint32_t), "a run has no byte beside its frames");

/* The level of a sample, from -32124 to 32124. */
static int32_t
level_of(uint8_t sample)
{
	const uint32_t bits = ~(uint32_t)sample;
	const int32_t magnitude = (int32_t)
	    ((((bits & 0xf) << 3) + 0x84) << (bits >> 4 & 7)) - 0x84;

	return ((bits & 0x80) != 0 ? -magnitude : magnitude);
}

/* Signals, where the holder was refused since the last time. */
static void
tell(smlm_samples_output_t *o)
{
	if (!o->refused)
		return;
	o->refused = false;
	smlm_device_ready(o->ready);
}

/*
 * Goes on from the output's level until it is within a step of goal, or the run is full.
 * The first made levels of the run stand, and the answer is how many then do.
 */
static uint32_t
fade(smlm_samples_output_t *o, int16_t levels[SMLM_SAMPLES_RUN], uint32_t made,
    int32_t goal)
{
	while (made < SMLM_SAMPLES_RUN) {
		if (goal - o->level > SMLM_SAMPLES_FADE_STEP)
			o->level += SMLM_SAMPLES_FADE_STEP;
		else if (o->level - goal > SMLM_SAMPLES_FADE_STEP)
			o->level -= SMLM_SAMPLES_FADE_STEP;
		else
			break;
		levels[made++] = (int16_t)o->level;
	}
	return (made);
}

/*
 * Puts the next samples of the first block into a run, most of them or as many as it
 * has, and answers how many.  With its last one the block is free.
 */
static uint32_t
take_samples(smlm_samples_output_t *o, int16_t levels[], uint32_t most)
{
	const uint8_t *const samples = &o->room[o->first][o->used];
	const uint32_t left = o->lengths[o->first] - o->used;
	const uint32_t count = left < most ? left : most;

	for (uint32_t i = 0; i < count; i++)
		levels[i] = (int16_t)level_of(samples[i]);
	o->level = levels[count - 1];
	o->used += count;
	if (count == left) {
		o->used = 0;
		o->first = (o->first + 1) % SMLM_SAMPLES_BLOCKS;
		o->accepted--;
		tell(o);
	}
	return (count);
}

/* Goes to rest in what is left of a run, behind the first made levels. */
static void
rest(smlm_samples_output_t *o, int16_t levels[SMLM_SAMPLES_RUN], uint32_t made)
{
	o->in_a_sound = false;
	made = fade(o, levels, made, o->port->rest);
	if (made == SMLM_SAMPLES_RUN)
		return;
	o->level = o->port->rest;
	while (made < SMLM_SAMPLES_RUN)
		levels[made++] = (int16_t)o->level;
}

/*
 * Makes a run of what there is to play: the accepted samples, behind a fade to the first
 * one where the output is not in their sound, and behind the last one the way to rest.
 */
static void
make(smlm_samples_output_t *o, int16_t levels[SMLM_SAMPLES_RUN])
{
	uint32_t made = 0;

	while (made < SMLM_SAMPLES_RUN && o->accepted > 0) {
		if (o->in_a_sound) {
			made += take_samples(o, levels + made,
			    SMLM_SAMPLES_RUN - made);
		} else {
			made = fade(o, levels, made,
			    level_of(o->room[o->first][o->used]));
			o->in_a_sound = made < SMLM_SAMPLES_RUN;
		}
	}
	if (made < SMLM_SAMPLES_RUN)
		rest(o, levels, made);
}

/*
 * Makes the next run and starts it.  Hardware that stopped gets its runs of rest first,
 * and what was to come then begins from rest.
 */
static void
play(smlm_samples_output_t *o)
{
	smlm_samples_run_t *const run = &o->runs[o->next_run];

	if (o->port->stopped(o)) {
		o->level = o->port->rest;
		o->in_a_sound = false;
		o->silent = o->port->silent_runs;
	}
	if (o->silent > 0) {
		o->silent--;
		o->owes_rest = false;
		rest(o, run->levels, 0);
	} else {
		o->owes_rest = o->accepted > 0 || o->level != o->port->rest;
		make(o, run->levels);
	}
	o->next_run = (o->next_run + 1) % SMLM_SAMPLES_RUNS;
	o->playing++;
	o->port->start(o, run);
}

/*
 * Gives the hardware every run that it has room for, until it has one of rest behind
 * all that there was to play.
 */
static void
top_up(smlm_samples_output_t *o)
{
	while (o->playing < SMLM_SAMPLES_RUNS &&
	    (o->accepted > 0 || o->owes_rest))
		play(o);
}

/*
 * The stop is the last that is done with the place: the port forgets it there, and it may
 * be another engine's once the lock is open.
 */
void
smlm_samples_ended(smlm_samples_output_t *o)
{
	const smlm_samples_port_t *const port = o->port;
	const uint32_t before = port->lock();

	o->playing--;
	top_up(o);
	if (o->playing == 0) {
		o->ended = false;
		tell(o);
		port->stop(o);
	}
	port->unlock(before);
}

/* Drops the accepted blocks, behind which a lent one keeps its place. */
static void
drop(smlm_samples_output_t *o)
{
	o->first = (o->first + o->accepted) % SMLM_SAMPLES_BLOCKS;
	o->accepted = 0;
	o->used = 0;
	o->in_a_sound = false;
}

/* The answer of an operation that is refused if busy says so: Busy is status. */
static uint64_t
answer(smlm_samples_output_t *o, bool busy, uint32_t status)
{
	if (!busy)
		return (0);
	o->refused = true;
	return (status);
}

static uint64_t
lend_block(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();
	const bool busy = o->lent || o->ended ||
	    o->accepted == SMLM_SAMPLES_BLOCKS;
	const uint64_t status = answer(o, busy,
	    SMLM_KINDS_ERROR_Samples_output_send_Busy);

	(void)first;
	(void)second;
	(void)third;
	if (!busy) {
		o->lent = true;
		*lent = (smlm_lent_t){ .length = SMLM_SAMPLES_BLOCK,
		    .room = o->room[(o->first + o->accepted) %
			SMLM_SAMPLES_BLOCKS] };
	}
	o->port->unlock(before);
	return (status);
}

static void
accept_block(void *state, uint32_t count)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();

	o->lent = false;
	if (count > 0) {
		o->lengths[(o->first + o->accepted) % SMLM_SAMPLES_BLOCKS] =
		    (uint16_t)count;
		o->accepted++;
		top_up(o);
	}
	o->port->unlock(before);
}

static void
discard_block(void *state)
{
	accept_block(state, 0);
}

static uint64_t
output_cut(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();
	const uint64_t status = answer(o, o->ended,
	    SMLM_KINDS_ERROR_Samples_output_cut_Busy);

	(void)first;
	(void)second;
	(void)third;
	if (status == 0)
		drop(o);
	o->port->unlock(before);
	return (status);
}

static uint64_t
output_over(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();
	const uint64_t status = answer(o, o->playing > 0,
	    SMLM_KINDS_ERROR_Samples_output_over_Busy);

	(void)first;
	(void)second;
	(void)third;
	o->port->unlock(before);
	return (status);
}

void
smlm_samples_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_samples_output_t *const o = storage;

	(void)parameters;
	(void)strings;
	(void)end;
	o->port = state;
	o->ready = ready;
	o->port->open(o);
}

void
smlm_samples_reset(void *state, uint32_t end)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();

	o->lent = false;
	if (end == SMLM_KINDS_END_Samples_output_cut)
		drop(o);
	o->ended = o->playing > 0;
	o->port->unlock(before);
}

smlm_device_call_t *const
    smlm_samples_calls[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[CUT] = output_cut, [OVER] = output_over };
const smlm_scope_t
    smlm_samples_scopes[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[SEND] = { .open = lend_block, .close = accept_block,
	    .discard = discard_block } };
const uint8_t smlm_samples_ends[SMLM_KINDS_ENDS_Samples_output] = {
	SMLM_KINDS_END_Samples_output_cut, SMLM_KINDS_END_Samples_output_finish };
