/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of sound (ports/pins/samples.c) over hardware that the test plays: it
 * records every level, holds a run to what it was handed until it has played it, reports
 * it in time or late, and stops by itself where it has no other.  Every case runs over
 * hardware that rests in the middle and over hardware that rests at the lowest level.
 * SMLM_SAMPLES_SOURCE is the driver's source, or one with a fault planted in it.
 */

#include <stdlib.h>
#include <string.h>

#include "speech_gsm_made.h"
#include "speech_gsm_whole.h"
#include "unit.h"

#include SMLM_SAMPLES_SOURCE

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* What the contract says, stated apart from the driver's own figures. */
enum { RUN = 128, BLOCK = 512, BLOCKS = 8, STEP = 256, LOUDEST = 32124, RECORDED = 124,
	MOST = 2 * SMLM_SPEECH_GSM_BLOCK_SAMPLES };

/* A sample of each: silence, and the two levels that are furthest apart. */
enum { SILENT = 0xff, HIGHEST = 0x80, LOWEST = 0x00 };

enum { HEARD_MOST = 1 << 15, GUARD = 64, GUARDED = 0xa5 };

/* ------------------------------------------------------------ the hardware */

static struct {
	/* The runs without a report, the played first, as they were at their starts. */
	smlm_samples_run_t	*runs[2];
	smlm_samples_run_t	 handed[2];
	uint32_t		 has;
	uint32_t		 played;	/* and not yet reported */
	uint32_t		 silent;	/* runs since it began anew */
	uint32_t		 opens, stops, locks, locked;
	bool			 still;		/* since a stop, or from the start */
	const char		*fault;		/* the first breach, or null */
} hardware;

/* The level at which the hardware of this round of the cases rests. */
static int32_t at_rest;

static int32_t heard[HEARD_MOST];
static uint32_t heard_count;

/* The place between two guards, and its flag. */
static struct {
	uint8_t			before[GUARD];
	smlm_samples_output_t	output;
	uint8_t			behind[GUARD];
} place;
static smlm_ready_t ready;

/* The place as it was when the hardware was stopped. */
static smlm_samples_output_t at_the_stop;

static void	model_made(const int16_t levels[RUN]);
static uint32_t	port_needs(void);

static void
hold(bool holds, const char *what)
{
	if (!holds && hardware.fault == NULL)
		hardware.fault = what;
}

static void
hardware_open(smlm_samples_output_t *output)
{
	hold(output == &place.output, "another place");
	hardware.opens++;
}

static bool
hardware_stopped(smlm_samples_output_t *output)
{
	hold(output == &place.output, "another place");
	hold(hardware.locked == 1, "a look outside the lock");
	return (hardware.has == 0);
}

/*
 * Hardware without a run begins anew and from rest: it needs its runs of that, and no
 * level further than a step from there.
 */
static void
hold_to_a_beginning(const smlm_samples_run_t *run)
{
	if (hardware.has == 0)
		hardware.silent = 0;
	if (hardware.silent++ < port_needs())
		for (uint32_t i = 0; i < RUN; i++)
			hold(run->levels[i] == at_rest, "a sound as it wakes");
	if (hardware.has == 0)
		hold(run->levels[0] >= at_rest - STEP && run->levels[0] <= at_rest + STEP,
		    "a click at a beginning");
}

/* Writes the run as an I2S block sends it, over its levels. */
static void
hardware_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	hold(output == &place.output, "another place");
	hold(hardware.locked == 1, "a start outside the lock");
	hold(hardware.has + hardware.played < 2, "a third run");
	for (uint32_t i = 0; i < hardware.played + hardware.has; i++)
		hold(hardware.runs[i] != run, "a run started over its report");
	if (hardware.fault != NULL)
		return;
	hold_to_a_beginning(run);
	model_made(run->levels);
	for (uint32_t i = RUN; i-- > 0;) {
		const uint32_t level = (uint16_t)run->levels[i];

		run->frames[i] = level << 16 | level;
	}
	hardware.runs[hardware.played + hardware.has] = run;
	hardware.handed[hardware.played + hardware.has] = *run;
	hardware.has++;
	hardware.still = false;
}

static void
hardware_stop(smlm_samples_output_t *output)
{
	hold(output == &place.output, "another place");
	hold(hardware.locked == 1, "a stop outside the lock");
	hold(hardware.has == 0 && hardware.played == 0, "a stop over a run");
	for (uint32_t i = 1; i <= RUN; i++)
		hold(heard_count >= i && heard[heard_count - i] == at_rest,
		    "a stop behind a sound");
	hardware.still = true;
	hardware.stops++;
	/* The place may be another's from here on, until the port is given it again. */
	memcpy(&at_the_stop, &place.output, sizeof(at_the_stop));
}

static uint32_t
hardware_lock(void)
{
	hardware.locks++;
	return (hardware.locked++);
}

static void
hardware_unlock(uint32_t before)
{
	hardware.locked = before;
}

static smlm_samples_port_t port = { .open = hardware_open,
	.stopped = hardware_stopped, .start = hardware_start,
	.stop = hardware_stop,
	.lock = hardware_lock, .unlock = hardware_unlock };

static uint32_t
port_needs(void)
{
	return (port.silent_runs);
}

/* The hardware plays its first run to the end, and has no more to do with it. */
static void
play_unreported(void)
{
	const smlm_samples_run_t *run;

	hold(hardware.has > 0, "no run to play");
	hold(heard_count + RUN <= HEARD_MOST, "a sound without an end");
	if (hardware.fault != NULL)
		return;
	run = hardware.runs[hardware.played];
	hold(memcmp(run, &hardware.handed[hardware.played], sizeof(*run)) == 0,
	    "a run written as it played");
	for (uint32_t i = 0; i < RUN; i++)
		heard[heard_count++] =
		    (int16_t)(uint16_t)run->frames[i];
	hardware.has--;
	hardware.played++;
}

/* Whether a call of the driver took the lock once and opened it, since locks. */
static void
hold_locked(uint32_t locks)
{
	hold(hardware.locks == locks + 1 && hardware.locked == 0,
	    "a call without its lock");
}

/* Reports the first run that was played.  A stop is the last that touches the place. */
static void
report(void)
{
	const uint32_t locks = hardware.locks;
	const uint32_t stops = hardware.stops;

	hardware.played--;
	hardware.runs[0] = hardware.runs[1];
	hardware.handed[0] = hardware.handed[1];
	smlm_samples_ended(&place.output);
	hold_locked(locks);
	if (hardware.stops != stops)
		hold(memcmp(&place.output, &at_the_stop,
		    sizeof(place.output)) == 0, "a place touched behind a stop");
}

/* A run that is reported in time, as the next one begins. */
static void
play_run(void)
{
	play_unreported();
	if (hardware.fault != NULL)
		return;
	report();
	hold(hardware.still || hardware.has > 0, "no run behind another");
}

static void
play_to_rest(void)
{
	while (!hardware.still && hardware.fault == NULL)
		play_run();
}

/* ------------------------------------------------- what is to be heard */

static int32_t wanted[HEARD_MOST];
static uint32_t wanted_count;

static void
want(int32_t level)
{
	if (wanted_count < HEARD_MOST)
		wanted[wanted_count++] = level;
}

static void
want_silence(uint32_t count)
{
	while (count-- > 0)
		want(at_rest);
}

/* The levels between where the output stands and one that it goes to. */
static void
want_way_to(int32_t to)
{
	int32_t level = wanted_count > 0 ? wanted[wanted_count - 1] : at_rest;

	while (level - to > STEP || to - level > STEP) {
		level += level < to ? STEP : -STEP;
		want(level);
	}
}

/* A sample's level as the law's table has it: segments of 16 even steps. */
static int32_t
law(uint8_t sample)
{
	const int32_t segment = 7 - (sample >> 4 & 7);
	const int32_t step = 15 - (sample & 15);
	const int32_t magnitude = ((2 * step + 33) * (1 << segment) - 33) * 4;

	return (sample < 0x80 ? -magnitude : magnitude);
}

/* A sound behind what is wanted already, with the way to its first level. */
static void
want_sound(const uint8_t samples[], uint32_t count)
{
	want_way_to(law(samples[0]));
	for (uint32_t i = 0; i < count; i++)
		want(law(samples[i]));
}

/*
 * The level in the middle of eight, by a half-band of 15 places whose even ones are 0: what
 * the driver's filter is to answer.
 */
static int32_t
middle_of(const int32_t last[8])
{
	static const int32_t places[8] = { -286, 630, -1462, 5214, 5214, -1462, 630, -286 };
	int32_t sum = 0;

	for (uint32_t i = 0; i < COUNT(places); i++)
		sum += places[i] * last[i];
	sum /= 8192;
	return (sum > INT16_MAX ? INT16_MAX : sum < INT16_MIN ? INT16_MIN : sum);
}

/* A level of speech as it leaves the driver over the port as it is. */
static int32_t
softly(int32_t level)
{
	return (level - level * port.softer / 256);
}

static void
push(int32_t last[8], int32_t level)
{
	memmove(last, last + 1, 7 * sizeof(last[0]));
	last[7] = level;
}

/*
 * The level of the sample that the law has for another one: beside the 132 that it adds, a
 * segment begins at 128 and at each double of it, and has 16 even steps.
 */
static int32_t
by_law(int32_t level)
{
	const int32_t size = (abs(level) > LOUDEST + 511 ? LOUDEST + 511 : abs(level)) + 132;
	int32_t begins = 128, played;

	while (size >= 2 * begins)
		begins *= 2;
	played = begins + (size - begins) / (begins / 16) * (begins / 16) + begins / 32 - 132;
	return (level < 0 ? -played : played);
}

/* The denser codec's recording as the test follows it: whether its next block goes on. */
static struct {
	smlm_speech_gsm_decoder_t decoder;
	bool	goes_on;
} dense;

/* The levels of a block of recorded speech by either codec, and how many they are. */
static uint32_t
spoken_by(const uint8_t block[], uint32_t count, int32_t levels[SMLM_SPEECH_GSM_BLOCK_SAMPLES])
{
	int16_t spoken[SMLM_SPEECH_GSM_BLOCK_SAMPLES];
	smlm_speech_decoder_t decoder;
	uint32_t samples;

	if (smlm_speech_gsm_samples(count) > 0) {
		if (!dense.goes_on)
			smlm_speech_gsm_decoder_begin(&dense.decoder);
		dense.goes_on = true;
		samples = (uint32_t)smlm_gsm_play(&dense.decoder, block, count, spoken);
	} else {
		dense.goes_on = false;
		smlm_speech_decoder_begin(&decoder);
		samples = (uint32_t)smlm_speech_decode(&decoder, block, count, spoken);
	}
	for (uint32_t i = 0; i < samples; i++)
		levels[i] = by_law(spoken[i]);
	return (samples);
}

/*
 * A recorded block behind what is wanted already, where last has the eight levels of speech
 * before it: for each of its levels the one in the middle of the last eight and the one
 * behind that.
 */
static void
want_spoken(int32_t last[8], const int32_t speech[], uint32_t samples)
{
	for (uint32_t i = 0; i < samples; i++) {
		push(last, speech[i]);
		want(softly(middle_of(last)));
		want(softly(last[4]));
	}
}

static void
want_recorded(int32_t last[8], const uint8_t block[], uint32_t count)
{
	int32_t speech[SMLM_SPEECH_GSM_BLOCK_SAMPLES];

	want_spoken(last, speech, spoken_by(block, count, speech));
}

/* The way to rest, and a whole run of it behind the one where it ends. */
static void
want_rest(void)
{
	want_way_to(at_rest);
	if (wanted[wanted_count - 1] != at_rest)
		want(at_rest);
	want_silence((RUN - wanted_count % RUN) % RUN + RUN);
}

static bool
heard_as_wanted(void)
{
	return (hardware.fault == NULL && heard_count == wanted_count &&
	    memcmp(heard, wanted, heard_count * sizeof(heard[0])) == 0);
}

static bool
guards_stand(void)
{
	for (uint32_t i = 0; i < GUARD; i++)
		if (place.before[i] != GUARDED || place.behind[i] != GUARDED)
			return (false);
	return (true);
}

/* ------------------------------------------------------------- the program */

static smlm_lent_t lent;
static uint8_t sound[BLOCKS * MOST];

static uint32_t
open_block(void)
{
	const uint32_t locks = hardware.locks;
	const uint32_t status = (uint32_t)smlm_samples_scopes[SEND].open(
	    &place.output, 0, 0, 0, &lent);

	hold_locked(locks);
	return (status);
}

static void
close_block(uint32_t count)
{
	const uint32_t locks = hardware.locks;

	smlm_samples_scopes[SEND].close(&place.output, count);
	hold_locked(locks);
}

/* Sends a block, or answers the number of Busy. */
static uint32_t
send(const uint8_t samples[], uint32_t count)
{
	const uint32_t status = open_block();

	if (status == 0) {
		memcpy(lent.room, samples, count);
		close_block(count);
	}
	return (status);
}

static uint32_t
open_recorded(void)
{
	return ((uint32_t)smlm_samples_scopes[SEND_RECORDED].open(&place.output, 0, 0, 0,
	    &lent));
}

static void
close_recorded(uint32_t count)
{
	smlm_samples_scopes[SEND_RECORDED].close(&place.output, count);
	hold(hardware.locked == 0, "a lock that is left");
}

/* Sends a recorded block, or answers the number of Busy. */
static uint32_t
send_recorded(const uint8_t block[], uint32_t count)
{
	const uint32_t status = open_recorded();

	if (status == 0) {
		memcpy(lent.room, block, count);
		close_recorded(count);
	}
	return (status);
}

static uint64_t
answer_of(uint32_t operation)
{
	const uint32_t locks = hardware.locks;
	const uint64_t answered = smlm_samples_calls[operation](&place.output, 0, 0, 0);

	hold_locked(locks);
	return (answered);
}

static uint32_t
call(uint32_t operation)
{
	return ((uint32_t)answer_of(operation));
}

static uint32_t
cut(void)
{
	return (call(CUT));
}

static uint32_t
over(void)
{
	return (call(OVER));
}

/* The gaps of a sound that is over, or a number that no count is. */
static uint32_t
gaps(void)
{
	const uint64_t answered = answer_of(OVER);

	return ((uint32_t)answered == 0 ? (uint32_t)(answered >> 32) : UINT32_MAX);
}

/* Ends the holder under an end policy. */
static void
reset(uint32_t end)
{
	const uint32_t locks = hardware.locks;

	smlm_samples_reset(&place.output, end);
	hold_locked(locks);
}

static bool
signaled(void)
{
	const bool was = ready.signaled != 0;

	ready.signaled = 0;
	return (was);
}

/* ----------------------------------------------------------- the same, modeled */

/*
 * What a run is to hold, from a plain list of the samples that were accepted and neither
 * played nor cut, for the case that does everything at random.
 */
static struct {
	bool		on;
	int16_t		levels[BLOCKS * MOST];
	enum { A_SAMPLE, SPEECH_COMES, SPEECH_GOES } what[BLOCKS * MOST];
	uint32_t	count;
	uint32_t	lengths[BLOCKS];	/* of the blocks they are of */
	uint32_t	blocks;
	uint32_t	silent;			/* runs still to come */
	int32_t		level;
	bool		joined;
	int32_t		last[8];		/* levels of speech */
	uint32_t	gaps;
	bool		ran_dry;
	bool		lent, recorded, refused, signal, ended;
} model;

static void
model_tell(void)
{
	model.signal = model.signal || model.refused;
	model.refused = false;
}

static int32_t
model_take(void)
{
	int32_t level = model.levels[0];

	if (model.what[0] == A_SAMPLE) {
		memset(model.last, 0, sizeof(model.last));
	} else if (model.what[0] == SPEECH_COMES) {
		push(model.last, level);
		level = softly(middle_of(model.last));
	} else {
		level = softly(model.last[4]);
	}
	memmove(model.what, model.what + 1, --model.count * sizeof(model.what[0]));
	memmove(model.levels, model.levels + 1, model.count * sizeof(model.levels[0]));
	if (--model.lengths[0] == 0) {
		memmove(model.lengths, model.lengths + 1,
		    --model.blocks * sizeof(model.lengths[0]));
		model_tell();
	}
	return (level);
}

static void
model_add(int32_t level, uint32_t what)
{
	model.levels[model.count] = (int16_t)level;
	model.what[model.count++] = what;
}

/* The output leaves a sound, if it was in one, of which there is more or comes none. */
static void
model_leave(void)
{
	if (model.joined && model.count > 0)
		model.gaps++;
	else if (model.joined)
		model.ran_dry = true;
	model.joined = false;
	memset(model.last, 0, sizeof(model.last));
}

/* The level that a sound begins with, behind no other level of speech. */
static int32_t
model_first(void)
{
	int32_t last[8] = { 0 };

	if (model.what[0] == A_SAMPLE)
		return (model.levels[0]);
	if (model.what[0] == SPEECH_COMES)
		push(last, model.levels[0]);
	return (softly(middle_of(last)));
}

static void
model_made(const int16_t levels[RUN])
{
	bool samples;

	if (!model.on)
		return;
	if (hardware.has == 0) {
		model.level = at_rest;
		model_leave();
		model.silent = port.silent_runs;
	}
	samples = model.silent == 0;
	for (uint32_t i = 0; i < RUN; i++) {
		const bool sample = samples && model.count > 0;
		const int32_t to = sample ? model_first() : at_rest;
		const int32_t away = to - model.level;

		if (!sample)
			model_leave();
		else if (!model.joined)
			model.joined = away >= -STEP && away <= STEP;
		if (model.joined)
			model.level = model_take();
		else if (away > STEP)
			model.level += STEP;
		else if (away < -STEP)
			model.level -= STEP;
		else
			model.level = to;
		hold(levels[i] == model.level, "a level that is not due");
	}
	if (!samples)
		model.silent--;
}

static void
model_count_anew(void)
{
	model.gaps = 0;
	model.ran_dry = false;
}

static void
model_cut(void)
{
	model.count = model.blocks = 0;
	model.joined = false;
	dense.goes_on = false;
	model_leave();
	model_count_anew();
}

static uint32_t
model_refuse(bool busy)
{
	model.refused = model.refused || busy;
	return (busy ? 1 : 0);
}

/* A new engine's output over hardware that stands still, and needs so many runs. */
static void
renew_over(uint32_t silent_runs)
{
	memset(&hardware, 0, sizeof(hardware));
	hardware.still = true;
	memset(&place, GUARDED, sizeof(place));
	memset(&place.output, 0, sizeof(place.output));
	heard_count = wanted_count = 0;
	dense.goes_on = false;
	ready.signaled = 0;
	memset(&model, 0, sizeof(model));
	port.silent_runs = silent_runs;
	port.rest = at_rest;
	smlm_samples_configure(&port, &ready, &place.output, NULL, NULL,
	    SMLM_KINDS_END_Samples_output_finish);
}

/* The same, with the run of zeros that it needs wanted, and a sound of one level. */
static void
renew(uint8_t sample)
{
	renew_over(1);
	want_silence(RUN);
	memset(sound, sample, sizeof(sound));
}

/* ------------------------------------------------------------- the cases */

/* Every byte has the level of the law. */
static void
test_law(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, law(HIGHEST), LOUDEST);
	SMLM_CHECK_EQ(unit, law(LOWEST), -LOUDEST);
	SMLM_CHECK_EQ(unit, law(SILENT), 0);
	renew(SILENT);
	for (uint32_t i = 0; i < 256; i++)
		sound[i] = (uint8_t)i;
	want_sound(sound, 256);
	want_rest();
	SMLM_CHECK_EQ(unit, send(sound, 256), 0);
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/*
 * A sound of any length is heard once and whole between its two ways, also one that
 * ends with a block or with a run, and one of a single sample.
 */
static void
test_lengths(smlm_unit_t *unit)
{
	static const uint32_t lengths[] = { 1, 2, 3, 127, 128, 129, 255, 256,
		511, 512, 513, 1024, 1025, 4095, 4096 };
	static const uint8_t levels[] = { HIGHEST, LOWEST, SILENT, 0xc3 };

	for (uint32_t l = 0; l < COUNT(levels); l++) {
		for (uint32_t n = 0; n < COUNT(lengths); n++) {
			const uint32_t length = lengths[n];

			renew(levels[l]);
			want_sound(sound, length);
			want_rest();
			for (uint32_t at = 0; at < length; at += BLOCK)
				SMLM_CHECK_EQ(unit, send(sound + at,
				    length - at < BLOCK ? length - at : BLOCK),
				    0);
			play_to_rest();
			SMLM_CHECK(unit, heard_as_wanted());
			SMLM_CHECK_EQ(unit, hardware.stops, 1);
			SMLM_CHECK(unit, guards_stand());
		}
	}
}

/* Hardware that needs no run of zeros before a sound has none, and other all it needs. */
static void
test_silent_runs(smlm_unit_t *unit)
{
	for (uint32_t runs = 0; runs <= 3; runs++) {
		renew_over(runs);
		memset(sound, HIGHEST, BLOCK);
		for (uint32_t round = 0; round < 2; round++) {
			want_silence(runs * RUN);
			want_sound(sound, BLOCK);
			want_rest();
			SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
			play_to_rest();
			SMLM_CHECK(unit, heard_as_wanted());
		}
	}
}

/*
 * The room is eight blocks, however short; a program that was refused is told once when
 * one is free, and one that was not is told nothing.
 */
static void
test_room(smlm_unit_t *unit)
{
	renew(SILENT);
	/* The first is in the second run at once, and its block free again. */
	SMLM_CHECK_EQ(unit, send(sound, 1), 0);
	for (uint32_t i = 0; i < BLOCKS; i++)
		SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_run();
	SMLM_CHECK(unit, !signaled());
	SMLM_CHECK_EQ(unit, send(sound, BLOCK),
	    SMLM_KINDS_ERROR_Samples_output_send_Busy);
	for (uint32_t i = 0; i < 2; i++) {
		play_run();
		SMLM_CHECK(unit, !signaled());
	}
	play_run();
	SMLM_CHECK(unit, signaled());
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	for (uint32_t i = 0; i < 2 * BLOCK / RUN; i++)
		play_run();
	SMLM_CHECK(unit, !signaled());
	SMLM_CHECK(unit, hardware.fault == NULL);
}

/* A callback that fails or writes nothing sends nothing and keeps no block. */
static void
test_nothing_sent(smlm_unit_t *unit)
{
	renew(HIGHEST);
	for (uint32_t i = 0; i < 2 * BLOCKS; i++) {
		SMLM_CHECK_EQ(unit, open_block(), 0);
		SMLM_CHECK_EQ(unit, lent.length, BLOCK);
		SMLM_CHECK_EQ(unit, open_block(),
		    SMLM_KINDS_ERROR_Samples_output_send_Busy);
		memset(lent.room, LOWEST, BLOCK);
		if (i % 2 == 0)
			smlm_samples_scopes[SEND].discard(&place.output);
		else
			close_block(0);
	}
	SMLM_CHECK_EQ(unit, hardware.has, 0);
	SMLM_CHECK_EQ(unit, over(), 0);
	SMLM_CHECK_EQ(unit, send(sound, 1), 0);
	want_sound(sound, 1);
	want_rest();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/*
 * A cut of a sound that ends at each sample of a run, behind each of its first runs:
 * what the hardware has plays out, no sample behind it is heard, and the next sound
 * follows over a way from the level where that ended.
 */
static void
test_cut(smlm_unit_t *unit)
{
	const uint8_t next = LOWEST;

	for (uint32_t runs = 0; runs < 4; runs++) {
		for (uint32_t length = 1; length <= 3 * RUN; length++) {
			renew(HIGHEST);
			want_sound(sound, length);
			want_rest();
			SMLM_CHECK_EQ(unit, send(sound, length), 0);
			for (uint32_t i = 0; i < runs; i++)
				play_run();
			/* Of the shortest the last run may be the only one left. */
			wanted_count = heard_count + hardware.has * RUN;
			SMLM_CHECK_EQ(unit, cut(), 0);
			SMLM_CHECK_EQ(unit, send(&next, 1), 0);
			if (hardware.still)
				want_silence(RUN);
			want_sound(&next, 1);
			want_rest();
			play_to_rest();
			SMLM_CHECK(unit, heard_as_wanted());
		}
	}
}

/* A cut inside a callback leaves it its block, which then is the next sound. */
static void
test_cut_in_a_fill(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	want_sound(sound, BLOCK);
	wanted_count = 2 * RUN;
	memset(sound, LOWEST, BLOCK);
	want_sound(sound, 200);
	want_rest();
	SMLM_CHECK_EQ(unit, open_block(), 0);
	memset(lent.room, LOWEST, 200);
	SMLM_CHECK_EQ(unit, cut(), 0);
	close_block(200);
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/* A program that is late is heard as a way to rest and one from there, with no click. */
static void
test_empty_room(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, send(sound, 300), 0);
	want_sound(sound, 300);
	want_rest();
	/* The last run of zeros plays alone as the rest of the sound comes. */
	while (heard_count + RUN < wanted_count && hardware.fault == NULL)
		play_run();
	SMLM_CHECK_EQ(unit, hardware.has, 1);
	SMLM_CHECK_EQ(unit, send(sound, 300), 0);
	want_sound(sound, 300);
	want_rest();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/*
 * over is Busy from the first sample to the end of the last run, and its program is told
 * then; a second sound begins the output anew.
 */
static void
test_over(smlm_unit_t *unit)
{
	renew(0xc0);
	SMLM_CHECK_EQ(unit, hardware.opens, 1);
	for (uint32_t round = 1; round <= 2; round++) {
		SMLM_CHECK_EQ(unit, over(), 0);
		SMLM_CHECK_EQ(unit, send(sound, 100), 0);
		while (hardware.has > 1 && hardware.fault == NULL)
			play_run();
		SMLM_CHECK_EQ(unit, hardware.stops, round - 1);
		SMLM_CHECK_EQ(unit, over(),
		    SMLM_KINDS_ERROR_Samples_output_over_Busy);
		SMLM_CHECK(unit, !signaled());
		play_run();
		SMLM_CHECK(unit, signaled());
		SMLM_CHECK_EQ(unit, over(), 0);
		SMLM_CHECK_EQ(unit, hardware.stops, round);
		SMLM_CHECK(unit, hardware.fault == NULL);
	}
}

/*
 * Behind a holder every operation is Busy until its end is carried out: finish is heard
 * whole, cut but for what the hardware has, and the next holder is told.
 */
static void
test_end(smlm_unit_t *unit)
{
	static const uint32_t ends[] = { SMLM_KINDS_END_Samples_output_finish,
		SMLM_KINDS_END_Samples_output_cut };

	for (uint32_t i = 0; i < COUNT(ends); i++) {
		renew(HIGHEST);
		want_sound(sound, 2 * BLOCK);
		if (ends[i] == SMLM_KINDS_END_Samples_output_cut)
			wanted_count = 2 * RUN;
		want_rest();
		SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
		SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
		/* A callback that its process never returned from. */
		SMLM_CHECK_EQ(unit, open_block(), 0);
		memset(lent.room, LOWEST, BLOCK);
		reset(ends[i]);
		while (!hardware.still && hardware.fault == NULL) {
			SMLM_CHECK_EQ(unit, open_block(),
			    SMLM_KINDS_ERROR_Samples_output_send_Busy);
			SMLM_CHECK_EQ(unit, cut(),
			    SMLM_KINDS_ERROR_Samples_output_cut_Busy);
			SMLM_CHECK_EQ(unit, over(),
			    SMLM_KINDS_ERROR_Samples_output_over_Busy);
			(void)signaled();
			/* A second holder that ends at once. */
			reset(ends[i]);
			play_run();
		}
		SMLM_CHECK(unit, signaled());
		SMLM_CHECK(unit, heard_as_wanted());
		SMLM_CHECK_EQ(unit, over(), 0);
		SMLM_CHECK_EQ(unit, cut(), 0);
		SMLM_CHECK_EQ(unit, open_block(), 0);
	}
}

/* A holder that never played leaves the pads as they were. */
static void
test_end_unplayed(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, open_block(), 0);
	reset(SMLM_KINDS_END_Samples_output_finish);
	SMLM_CHECK_EQ(unit, hardware.stops, 0);
	SMLM_CHECK_EQ(unit, hardware.has, 0);
	SMLM_CHECK_EQ(unit, over(), 0);
	SMLM_CHECK_EQ(unit, cut(), 0);
	SMLM_CHECK_EQ(unit, open_block(), 0);
}

/*
 * Hardware that stopped because the reports of both its runs came late plays neither
 * again: the sound goes on where it was, from rest and behind the zeros.
 */
static void
test_late_reports(smlm_unit_t *unit)
{
	const uint32_t way = (uint32_t)(LOUDEST - at_rest) / STEP;

	renew(HIGHEST);
	memset(sound + 2 * RUN - way, LOWEST, sizeof(sound) - 2 * RUN + way);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_run();
	want_sound(sound, BLOCK);
	wanted_count = 3 * RUN;
	want_silence(RUN);
	want_sound(sound + 2 * RUN - way, BLOCK - (2 * RUN - way));
	want_rest();
	play_unreported();
	play_unreported();
	SMLM_CHECK(unit, hardware.fault == NULL);
	report();
	report();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/*
 * A sound that comes when the last zeros are played and not yet reported finds hardware
 * that stopped: it has the zeros and the way of any beginning.
 */
static void
test_close_on_a_stop(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, send(sound, 100), 0);
	want_sound(sound, 100);
	want_rest();
	while (hardware.has > 1 && hardware.fault == NULL)
		play_run();
	play_unreported();
	SMLM_CHECK_EQ(unit, hardware.stops, 0);
	SMLM_CHECK_EQ(unit, send(sound, 100), 0);
	SMLM_CHECK_EQ(unit, hardware.has, 1);
	report();
	want_silence(RUN);
	want_sound(sound, 100);
	want_rest();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
	SMLM_CHECK_EQ(unit, hardware.stops, 1);
}

/* A cut and an end free no run that the hardware did not report. */
static void
test_cut_before_a_report(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	want_sound(sound, BLOCK);
	wanted_count = 2 * RUN;
	want_rest();
	play_unreported();
	SMLM_CHECK_EQ(unit, cut(), 0);
	reset(SMLM_KINDS_END_Samples_output_cut);
	SMLM_CHECK_EQ(unit, hardware.has, 1);
	SMLM_CHECK(unit, hardware.fault == NULL);
	report();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

static uint32_t
drawn(uint32_t below)
{
	static uint32_t state = 2463534242;

	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return (state % below);
}

/* Opens a block at random times, and writes it with what is never to be played. */
static bool
open_at_random(void)
{
	const bool busy = model.lent || model.ended || model.blocks == BLOCKS;

	const bool recorded = drawn(2) == 0;

	if ((recorded ? open_recorded() : open_block()) != model_refuse(busy))
		return (false);
	if (!busy) {
		model.lent = true;
		model.recorded = recorded;
		for (uint32_t i = 0; i < lent.length; i++)
			lent.room[i] = sound[i] = (uint8_t)drawn(256);
	}
	return (true);
}

/* Closes one, which nobody wrote but the program, with a part of it or all. */
static bool
close_at_random(void)
{
	static const uint32_t dense_ones[] = { SMLM_SPEECH_GSM_FRAME_BYTES,
	    SMLM_SPEECH_GSM_BLOCK_BYTES };
	const uint32_t any = drawn(2) == 0 ? lent.length : drawn(lent.length + 1);
	const uint32_t count = model.recorded && drawn(2) == 0 ? dense_ones[drawn(2)] : any;
	const uint32_t before = model.count;

	if (!model.lent)
		return (true);
	if (memcmp(lent.room, sound, lent.length) != 0)
		return (false);
	model.lent = false;
	if (model.recorded) {
		int32_t speech[SMLM_SPEECH_GSM_BLOCK_SAMPLES];
		const uint32_t samples = spoken_by(sound, count, speech);

		for (uint32_t i = 0; i < 2 * samples; i++)
			model_add(speech[i / 2], i % 2 == 0 ? SPEECH_COMES : SPEECH_GOES);
	} else {
		dense.goes_on = false;
		for (uint32_t i = 0; i < count; i++)
			model_add(law(sound[i]), A_SAMPLE);
	}
	if (model.count > before) {
		model.lengths[model.blocks++] = model.count - before;
		model.gaps += model.ran_dry ? 1 : 0;
		model.ran_dry = false;
	}
	if (model.recorded)
		close_recorded(count);
	else
		close_block(count);
	return (true);
}

static bool
cut_at_random(void)
{
	if (!model.ended)
		model_cut();
	return (cut() == model_refuse(model.ended));
}

static void
end_at_random(void)
{
	const bool cuts = drawn(2) == 0;

	if (cuts)
		model_cut();
	model.lent = false;
	model.ended = !hardware.still;
	dense.goes_on = false;
	model_count_anew();
	reset(cuts ?
	    SMLM_KINDS_END_Samples_output_cut :
	    SMLM_KINDS_END_Samples_output_finish);
}

static void
report_at_random(void)
{
	if (hardware.played == 0)
		return;
	report();
	if (hardware.still) {
		if (model.ended)
			model_count_anew();
		model.ended = false;
		model_tell();
	}
}

/* Does one thing at random, in the driver and in the model, and compares them. */
static bool
step_at_random(void)
{
	const uint32_t what = drawn(64);
	bool same = true;

	if (what < 14)
		same = open_at_random();
	else if (what < 28)
		same = close_at_random();
	else if (what < 30)
		same = cut_at_random();
	else if (what < 31)
		end_at_random();
	else if (what < 36)
		same = over() == model_refuse(!hardware.still) &&
		    (!hardware.still || gaps() == model.gaps);
	else if (what < 50 && hardware.has > 0)
		play_unreported();
	else if (what >= 50)
		report_at_random();
	same = same && signaled() == model.signal;
	model.signal = false;
	/* Whatever there is to play, the hardware has all that it takes. */
	return (same && hardware.fault == NULL && guards_stand() &&
	    (hardware.has + hardware.played == 2 ||
	    (model.count == 0 && (model.level == at_rest || hardware.has == 0))));
}

static void
test_at_random(smlm_unit_t *unit)
{
	for (uint32_t round = 0; round < 60; round++) {
		renew_over(round % 3);
		model.on = true;
		for (uint32_t i = 0; i < 2000; i++) {
			SMLM_CHECK(unit, step_at_random());
			/* A stop looks back over one run. */
			if (heard_count == HEARD_MOST) {
				memcpy(heard, heard + HEARD_MOST - RUN,
				    RUN * sizeof(heard[0]));
				heard_count = RUN;
			}
		}
	}
}

/* Recorded blocks among others, in their order and with no gap. */
static void
test_recorded(smlm_unit_t *unit)
{
	static const uint32_t lengths[] = { RECORDED, RECORDED, 40, 4 };
	int32_t last[8] = { 0 }, anew[8] = { 0 };
	uint8_t blocks[COUNT(lengths)][RECORDED];

	renew(0x90);
	for (uint32_t i = 0; i < COUNT(lengths); i++) {
		for (uint32_t at = 0; at < RECORDED; at++)
			blocks[i][at] = (uint8_t)(at * 37 + i * 11);
		blocks[i][2] = 50;
		blocks[i][3] = 0;
		SMLM_CHECK_EQ(unit, send_recorded(blocks[i], lengths[i]), 0);
	}
	SMLM_CHECK_EQ(unit, lent.length, RECORDED);
	SMLM_CHECK_EQ(unit, send(sound, 100), 0);
	SMLM_CHECK_EQ(unit, send_recorded(blocks[0], RECORDED), 0);
	push(anew, by_law((int16_t)(blocks[0][0] | blocks[0][1] << 8)));
	want_way_to(softly(middle_of(anew)));
	memset(anew, 0, sizeof(anew));
	for (uint32_t i = 0; i < COUNT(lengths); i++)
		want_recorded(last, blocks[i], lengths[i]);
	for (uint32_t i = 0; i < 100; i++)
		want(law(0x90));
	want_recorded(anew, blocks[0], RECORDED);
	want_rest();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/* The way to the first level of a recording by the denser codec that begins with the block. */
static void
want_way_to_dense(const uint8_t block[])
{
	int32_t speech[SMLM_SPEECH_GSM_BLOCK_SAMPLES], last[8] = { 0 };

	dense.goes_on = false;
	(void)spoken_by(block, SMLM_SPEECH_GSM_BLOCK_BYTES, speech);
	push(last, speech[0]);
	want_way_to(softly(middle_of(last)));
	dense.goes_on = false;
}

/* A block of the denser codec goes on from the one before, and from nothing behind all else. */
static void
test_dense(smlm_unit_t *unit)
{
	enum { DENSE = SMLM_SPEECH_GSM_BLOCK_BYTES, HALF = SMLM_SPEECH_GSM_FRAME_BYTES };
	static const struct {
		uint32_t	block, bytes;
	} sent[] = { { 0, DENSE }, { 1, DENSE }, { 2, 0 }, { 2, DENSE }, { 3, HALF },
	    { 4, 64 }, { 4, DENSE } };
	int32_t last[8] = { 0 }, anew[8] = { 0 };

	renew(0x90);
	want_way_to_dense(smlm_gsm_made[0]);
	for (uint32_t i = 0; i < COUNT(sent); i++) {
		const uint8_t *const block = smlm_gsm_made[sent[i].block];

		SMLM_CHECK_EQ(unit, send_recorded(block, sent[i].bytes), 0);
		want_recorded(last, block, sent[i].bytes);
	}
	SMLM_CHECK_EQ(unit, send(sound, 100), 0);
	SMLM_CHECK_EQ(unit, send_recorded(smlm_gsm_made[6], DENSE), 0);
	for (uint32_t i = 0; i < 100; i++)
		want(law(0x90));
	dense.goes_on = false;
	want_recorded(anew, smlm_gsm_made[6], DENSE);
	want_rest();
	play_to_rest();
	SMLM_CHECK(unit, heard_as_wanted());
}

/*
 * Where a port says so, speech by either codec is softer, from the way to its first level on,
 * and the samples among it are as loud as ever.
 */
static void
test_softer(smlm_unit_t *unit)
{
	static const int32_t parts[] = { 1, 128, 171, 255 };

	for (uint32_t i = 0; i < COUNT(parts); i++) {
		port.softer = parts[i];
		test_recorded(unit);
		test_dense(unit);
	}
	port.softer = 0;
}

/* A program that is late lost no block, so its recording goes on, and behind a cut another
 * begins. */
static void
test_dense_late(smlm_unit_t *unit)
{
	for (uint32_t is_cut = 0; is_cut < 2; is_cut++) {
		int32_t speech[SMLM_SPEECH_GSM_BLOCK_SAMPLES], last[8] = { 0 };

		renew(0x90);
		SMLM_CHECK_EQ(unit, send_recorded(smlm_gsm_made[0], sizeof(smlm_gsm_made[0])), 0);
		(void)spoken_by(smlm_gsm_made[0], sizeof(smlm_gsm_made[0]), speech);
		play_to_rest();
		if (is_cut > 0) {
			SMLM_CHECK_EQ(unit, cut(), 0);
			dense.goes_on = false;
		}
		heard_count = wanted_count = 0;
		want_silence(RUN);
		SMLM_CHECK_EQ(unit, send_recorded(smlm_gsm_made[1], sizeof(smlm_gsm_made[1])), 0);
		(void)spoken_by(smlm_gsm_made[1], sizeof(smlm_gsm_made[1]), speech);
		push(last, speech[0]);
		want_way_to(softly(middle_of(last)));
		memset(last, 0, sizeof(last));
		want_spoken(last, speech, SMLM_SPEECH_GSM_BLOCK_SAMPLES);
		want_rest();
		play_to_rest();
		SMLM_CHECK(unit, heard_as_wanted());
		SMLM_CHECK_EQ(unit, gaps(), is_cut > 0 ? 0 : 1);
	}
}

/* Bytes that are no block are nothing, and leave their place free. */
static void
test_recorded_nothing(smlm_unit_t *unit)
{
	static const uint32_t lengths[] = { 0, 1, 3, 5, 123 };

	renew_over(1);
	memset(sound, 0x55, sizeof(sound));
	for (uint32_t i = 0; i < 4 * COUNT(lengths); i++)
		SMLM_CHECK_EQ(unit, send_recorded(sound, lengths[i % COUNT(lengths)]), 0);
	SMLM_CHECK_EQ(unit, over(), 0);
	SMLM_CHECK(unit, hardware.still);
	for (uint32_t i = 0; i < BLOCKS; i++)
		SMLM_CHECK_EQ(unit, send_recorded(sound, RECORDED), 0);
	SMLM_CHECK_EQ(unit, send_recorded(sound, RECORDED),
	    SMLM_KINDS_ERROR_Samples_output_sendRecorded_Busy);
	SMLM_CHECK_EQ(unit, open_block(), SMLM_KINDS_ERROR_Samples_output_send_Busy);
}

/*
 * A gap is counted where more comes behind a sound that ran out, whether the hardware
 * plays on or not, and where it stopped in the middle; a sound that only ends has none, and
 * a cut forgets them.
 */
static void
test_gaps(smlm_unit_t *unit)
{
	renew(HIGHEST);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_to_rest();
	SMLM_CHECK_EQ(unit, gaps(), 0);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_run();
	play_unreported();
	play_unreported();
	report();
	report();
	play_to_rest();
	SMLM_CHECK_EQ(unit, gaps(), 2);
	SMLM_CHECK_EQ(unit, cut(), 0);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	while (hardware.has > 1 && hardware.fault == NULL)
		play_run();
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_to_rest();
	SMLM_CHECK_EQ(unit, gaps(), 1);
	SMLM_CHECK_EQ(unit, cut(), 0);
	SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
	play_to_rest();
	SMLM_CHECK_EQ(unit, gaps(), 0);
}

/* Gaps stay with the holder who made them, whose sound plays to its end or not. */
static void
test_gaps_of_a_holder(smlm_unit_t *unit)
{
	for (uint32_t plays_on = 0; plays_on < 2; plays_on++) {
		renew(HIGHEST);
		for (uint32_t i = 0; i < 2; i++) {
			SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
			if (i == 0 || plays_on == 0)
				play_to_rest();
		}
		reset(SMLM_KINDS_END_Samples_output_finish);
		play_to_rest();
		SMLM_CHECK_EQ(unit, gaps(), 0);
		SMLM_CHECK_EQ(unit, send(sound, BLOCK), 0);
		play_to_rest();
		SMLM_CHECK_EQ(unit, gaps(), 0);
	}
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_law),
		SMLM_UNIT_CASE(test_lengths),
		SMLM_UNIT_CASE(test_silent_runs),
		SMLM_UNIT_CASE(test_room),
		SMLM_UNIT_CASE(test_nothing_sent),
		SMLM_UNIT_CASE(test_cut),
		SMLM_UNIT_CASE(test_cut_in_a_fill),
		SMLM_UNIT_CASE(test_empty_room),
		SMLM_UNIT_CASE(test_over),
		SMLM_UNIT_CASE(test_end),
		SMLM_UNIT_CASE(test_end_unplayed),
		SMLM_UNIT_CASE(test_late_reports),
		SMLM_UNIT_CASE(test_close_on_a_stop),
		SMLM_UNIT_CASE(test_cut_before_a_report),
		SMLM_UNIT_CASE(test_recorded),
		SMLM_UNIT_CASE(test_recorded_nothing),
		SMLM_UNIT_CASE(test_dense),
		SMLM_UNIT_CASE(test_softer),
		SMLM_UNIT_CASE(test_dense_late),
		SMLM_UNIT_CASE(test_gaps),
		SMLM_UNIT_CASE(test_gaps_of_a_holder),
		SMLM_UNIT_CASE(test_at_random),
	};

	static const int32_t rests[] = { 0, INT16_MIN };
	int status = 0;

	for (uint32_t i = 0; i < COUNT(rests) && status == 0; i++) {
		at_rest = rests[i];
		status = smlm_unit_main(cases, COUNT(cases), argc, argv);
	}
	return (status);
}
