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
	SEND_RECORDED = SMLM_KINDS_OPERATION_Samples_output_sendRecorded,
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

/* The sample of a level by the law: its level is less than a step away. */
static uint8_t
sample_of(int32_t level)
{
	const uint32_t size = (uint32_t)(level < 0 ? -level : level);
	const uint32_t most = 0x7fff - 0x84;
	const uint32_t magnitude = (size < most ? size : most) + 0x84;
	const uint32_t power = 24 - (uint32_t)__builtin_clz(magnitude);

	return ((uint8_t)~((level < 0 ? 0x80u : 0) | power << 4 |
	    (magnitude >> (power + 3) & 0xf)));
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

/* Forgets the speech that was played: what follows begins at 0. */
static void
end_speech(smlm_samples_output_t *o)
{
	__builtin_memset(o->spoken, 0, sizeof(o->spoken));
}

/* The output is no longer in a sound, and speech that goes on begins anew. */
static void
leave_sound(smlm_samples_output_t *o)
{
	o->in_a_sound = false;
	end_speech(o);
}

static int16_t
held(int32_t level)
{
	if (level > INT16_MAX)
		return (INT16_MAX);
	if (level < INT16_MIN)
		return (INT16_MIN);
	return ((int16_t)level);
}

/*
 * The level of speech at a sample of the output.  An even one takes the level of the block's
 * next sample in and is in the middle of the last eight, and an odd one is the level behind it.
 */
static int32_t
speech_level(int16_t spoken[SMLM_HALF_BAND_LEVELS], const uint8_t speech[], uint32_t at)
{
	enum { LAST = SMLM_HALF_BAND_LEVELS - 1 };

	if (at % 2 != 0)
		return (spoken[SMLM_HALF_BAND_LEVELS / 2]);
	__builtin_memmove(spoken, spoken + 1, LAST * sizeof(spoken[0]));
	spoken[LAST] = (int16_t)level_of(speech[at / 2]);
	return (held(smlm_half_band_middle(spoken, 1) / SMLM_HALF_BAND_PARTS));
}

/* A level of speech as loud as the loudspeaker bears it. */
static int32_t
softened(const smlm_samples_output_t *o, int32_t level)
{
	return (level - level * o->port->softer / 256);
}

/* The level that a sound begins with, where the output is not in it. */
static int32_t
next_level(const smlm_samples_output_t *o)
{
	const uint8_t *const samples = o->room[o->first].samples;
	int16_t spoken[SMLM_HALF_BAND_LEVELS] = { 0 };

	return (o->is_speech[o->first] ?
	    softened(o, speech_level(spoken, samples, o->used)) :
	    level_of(samples[o->used]));
}

/* Writes count levels of the first block from its sample used on. */
static void
write_levels(smlm_samples_output_t *o, int16_t levels[], uint32_t count)
{
	const uint8_t *const samples = o->room[o->first].samples;
	const bool is_speech = o->is_speech[o->first];

	if (!is_speech)
		end_speech(o);
	for (uint32_t i = 0; i < count; i++)
		levels[i] = (int16_t)(is_speech ?
		    softened(o, speech_level(o->spoken, samples, o->used + i)) :
		    level_of(samples[o->used + i]));
}

/*
 * Puts the next samples of the first block into a run, most of them or as many as it
 * has, and answers how many.  With its last one the block is free.
 */
static uint32_t
take_samples(smlm_samples_output_t *o, int16_t levels[], uint32_t most)
{
	const uint32_t left = o->lengths[o->first] - o->used;
	const uint32_t count = left < most ? left : most;

	write_levels(o, levels, count);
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

/* Counts the gap, if what there is to play follows one. */
static void
end_gap(smlm_samples_output_t *o)
{
	if (o->ran_dry && o->gaps < INT32_MAX)
		o->gaps++;
	o->ran_dry = false;
}

/* Goes to rest in what is left of a run, behind the first made levels. */
static void
rest(smlm_samples_output_t *o, int16_t levels[SMLM_SAMPLES_RUN], uint32_t made)
{
	leave_sound(o);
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
			made = fade(o, levels, made, next_level(o));
			o->in_a_sound = made < SMLM_SAMPLES_RUN;
		}
	}
	if (made == SMLM_SAMPLES_RUN)
		return;
	o->ran_dry = o->ran_dry || o->in_a_sound;
	rest(o, levels, made);
}

/* The hardware stopped, and what it has to play begins from rest. */
static void
begin_anew(smlm_samples_output_t *o)
{
	o->ran_dry = o->ran_dry || o->in_a_sound;
	if (o->accepted > 0)
		end_gap(o);
	leave_sound(o);
	o->level = o->port->rest;
	o->silent = o->port->silent_runs;
}

/*
 * Makes the next run and starts it.  Hardware that stopped gets its runs of rest first,
 * and what was to come then begins from rest.
 */
static void
play(smlm_samples_output_t *o)
{
	smlm_samples_run_t *const run = &o->runs[o->next_run];

	if (o->port->stopped(o))
		begin_anew(o);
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

/* A count of gaps begins: with a cut, and with each holder. */
static void
count_anew(smlm_samples_output_t *o)
{
	o->gaps = 0;
	o->ran_dry = false;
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
		if (o->ended)
			count_anew(o);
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
	o->speaks = false;
	count_anew(o);
	leave_sound(o);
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

/* The place of the next block, which is lent or free. */
static uint32_t
next_block(const smlm_samples_output_t *o)
{
	return ((o->first + o->accepted) % SMLM_SAMPLES_BLOCKS);
}

/* Lends length bytes of the next block, or answers that it is busy: status. */
static uint64_t
lend(smlm_samples_output_t *o, uint32_t length, uint32_t status, smlm_lent_t *lent)
{
	const uint32_t before = o->port->lock();
	const bool busy = o->lent || o->ended ||
	    o->accepted == SMLM_SAMPLES_BLOCKS;
	const uint64_t answered = answer(o, busy, status);

	if (!busy) {
		o->lent = true;
		*lent = (smlm_lent_t){ .length = length,
		    .room = o->room[next_block(o)].samples };
	}
	o->port->unlock(before);
	return (answered);
}

/* Takes the lent block back with so many samples in it, which play if there are any. */
static void
accept(smlm_samples_output_t *o, uint32_t samples, bool is_speech)
{
	const uint32_t before = o->port->lock();

	o->lent = false;
	if (samples > 0) {
		o->lengths[next_block(o)] = (uint16_t)samples;
		o->is_speech[next_block(o)] = is_speech;
		o->accepted++;
		end_gap(o);
		top_up(o);
	}
	o->port->unlock(before);
}

static uint64_t
lend_block(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (lend(state, SMLM_SAMPLES_BLOCK,
	    SMLM_KINDS_ERROR_Samples_output_send_Busy, lent));
}

static void
accept_block(void *state, uint32_t count)
{
	smlm_samples_output_t *const o = state;

	o->speaks = false;
	accept(o, count, false);
}

static uint64_t
lend_recorded(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (lend(state, SMLM_SPEECH_BLOCK_BYTES,
	    SMLM_KINDS_ERROR_Samples_output_sendRecorded_Busy, lent));
}

/* Puts a sample for each of the count levels that begin at the sample from, or behind it. */
static void
write_samples(smlm_samples_block_t *block, uint32_t from, const int16_t levels[], uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		block->samples[from + i] = sample_of(levels[i]);
}

/*
 * Makes the samples of a recorded block over its bytes, a frame of its codec at a time, and
 * gives how many they are.  The levels of a second frame lie behind the samples of the first.
 */
static uint32_t
decode(smlm_samples_output_t *o, smlm_samples_block_t *block, uint32_t size)
{
	enum { FRAME = SMLM_SPEECH_GSM_FRAME_SAMPLES };
	uint8_t bytes[SMLM_SPEECH_BLOCK_BYTES];
	smlm_speech_decoder_t decoder;
	const bool goes_on = o->speaks;
	uint32_t count;

	__builtin_memcpy(bytes, block->samples, size);
	o->speaks = smlm_speech_gsm_samples(size) != 0;
	if (!o->speaks) {
		smlm_speech_decoder_begin(&decoder);
		count = (uint32_t)smlm_speech_decode(&decoder, bytes, size, block->levels);
		write_samples(block, 0, block->levels, count);
		return (count);
	}
	if (!goes_on)
		smlm_speech_gsm_decoder_begin(&o->decoder);
	count = 0;
	for (uint32_t frame = 0; frame < 2; frame++) {
		int16_t *const levels = &block->levels[count / 2];
		const uint32_t more = (uint32_t)smlm_speech_gsm_decode(&o->decoder, bytes, size,
		    frame > 0, levels);

		write_samples(block, count, levels, more);
		count += more;
	}
	return (count);
}

/*
 * Nobody else has the block that was lent before it is accepted, so its samples are made with
 * the handler let in; a report meanwhile frees blocks in front of it and moves it nowhere.
 */
static void
accept_recorded(void *state, uint32_t count)
{
	smlm_samples_output_t *const o = state;
	const uint32_t before = o->port->lock();
	smlm_samples_block_t *const block = &o->room[next_block(o)];

	o->port->unlock(before);
	accept(o, 2 * decode(o, block, count), true);
}

static void
discard_block(void *state)
{
	accept(state, 0, false);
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
	const uint64_t gaps = status == 0 ? o->gaps : 0;

	(void)first;
	(void)second;
	(void)third;
	o->port->unlock(before);
	return (gaps << 32 | status);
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
	o->speaks = false;
	if (end == SMLM_KINDS_END_Samples_output_cut)
		drop(o);
	o->ended = o->playing > 0;
	count_anew(o);
	o->port->unlock(before);
}

smlm_device_call_t *const
    smlm_samples_calls[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[CUT] = output_cut, [OVER] = output_over };
const smlm_scope_t
    smlm_samples_scopes[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[SEND] = { .open = lend_block, .close = accept_block,
	    .discard = discard_block },
		[SEND_RECORDED] = { .open = lend_recorded, .close = accept_recorded,
		    .discard = discard_block } };
const uint8_t smlm_samples_ends[SMLM_KINDS_ENDS_Samples_output] = {
	SMLM_KINDS_END_Samples_output_cut, SMLM_KINDS_END_Samples_output_finish };
