/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a microphone: samples_input.h.
 */

#include "samples_input.h"

enum {
	LISTEN = SMLM_KINDS_OPERATION_Samples_input_listen,
	LOUDNESS = SMLM_KINDS_OPERATION_Samples_input_loudness,
	RECORD = SMLM_KINDS_OPERATION_Samples_input_record,
	TAKE = SMLM_KINDS_OPERATION_Samples_input_take
};

static_assert(SMLM_SAMPLES_HEARD_RUN == 2 * SMLM_VOICE_RUN &&
    SMLM_SAMPLES_HEARD_A_SECOND == 2 * SMLM_SPEECH_A_SECOND,
    "two samples of the microphone are one level of speech");

/* What listen is asked for. */
enum { REST, MEASURE, DOINGS };

/* A mean square of 1, on the scale of loudest, which is its least value. */
static const uint64_t quietest = SMLM_SAMPLES_HEARD_RUN * SMLM_SAMPLES_HEARD_RUN;

/*
 * The mean square of a run around its mean, times the square of its length, with which it
 * is a whole number: 32 bits for a square of two levels, and twice the bits of the length.
 */
static uint64_t
square_of(const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	int64_t sum = 0;
	uint64_t squares = 0;

	for (uint32_t i = 0; i < SMLM_SAMPLES_HEARD_RUN; i++) {
		const int32_t level = run[i];

		sum += level;
		squares += (uint32_t)(level * level);
	}
	return (SMLM_SAMPLES_HEARD_RUN * squares - (uint64_t)(sum * sum));
}

/*
 * The logarithm of a value above 0 to the base 2, in parts of 256.  Between two powers it
 * goes straight, which is below the logarithm by some quarter of a decibel at the most.
 */
static uint32_t
logarithm(uint64_t value)
{
	const uint32_t power = 63 - (uint32_t)__builtin_clzll(value);

	return (power * 256 + (uint32_t)(value << (63 - power) >> 55 & 0xff));
}

/* A decibel is a tenth of a power of ten: 3.0103 of them double a square. */
static int32_t
decibels_over_quietest(uint64_t square)
{
	const uint32_t doublings = logarithm(square) - logarithm(quietest);

	return ((int32_t)((doublings * 30103 + 1280000) / 2560000));
}

/* Keeps the run's loudness, where it is the loudest since the last answer. */
static void
measure(smlm_samples_input_t *input, const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	uint64_t square = square_of(run);

	if (square < quietest)
		square = quietest;
	if (!input->is_measured || square > input->loudest)
		input->loudest = square;
	input->is_measured = true;
	if (input->refused) {
		input->refused = false;
		smlm_device_ready(input->ready);
	}
}

/* Ends what the hardware does, if it listens, and nobody is told how loud it was. */
static void
rest(smlm_samples_input_t *input)
{
	if (!input->listens)
		return;
	input->source->stop(input);
	input->listens = false;
	input->is_measured = false;
}

static void
start_listening(smlm_samples_input_t *input)
{
	if (input->listens)
		return;
	input->settling = input->source->settling_runs;
	input->listens = true;
	input->source->start(input);
}

/* Signals that there is something to take, where a take was answered Empty. */
static void
tell_taker(smlm_samples_input_t *input)
{
	if (!input->refused_take)
		return;
	input->refused_take = false;
	smlm_device_ready(input->ready);
}

/* Counts levels that the recording lacks: the greatest count, which an int holds, stays. */
static void
lose(smlm_samples_input_t *input, uint32_t count)
{
	const uint64_t lost = (uint64_t)input->lost + count;

	input->lost = lost < INT32_MAX ? (uint32_t)lost : INT32_MAX;
}

/* Makes a block of the levels that are gathered, or loses them. */
static void
finish_block(smlm_samples_input_t *input)
{
	const uint32_t at = (input->first + input->kept) % SMLM_SAMPLES_HEARD_BLOCKS;

	if (input->lost > 0 || input->kept == SMLM_SAMPLES_HEARD_BLOCKS) {
		lose(input, input->gathered);
	} else {
		input->lengths[at] = (uint8_t)smlm_speech_encode(&input->encoder,
		    input->levels, input->gathered, input->room[at]);
		input->kept++;
	}
	input->gathered = 0;
	tell_taker(input);
}

/* Takes count levels off what the recording still wants, with the last of which it ends. */
static void
pass(smlm_samples_input_t *input, uint32_t count)
{
	input->left -= count;
	if (input->left > 0)
		return;
	if (input->gathered > 0)
		finish_block(input);
	rest(input);
	tell_taker(input);
}

static void
record(smlm_samples_input_t *input, const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	const uint32_t count = input->left < SMLM_VOICE_RUN ?
	    (uint32_t)input->left : SMLM_VOICE_RUN;
	int16_t levels[SMLM_VOICE_RUN];

	smlm_voice_make(&input->voice, input->source->greatest_factor, run, levels);
	for (uint32_t i = 0; i < count; i++) {
		input->levels[input->gathered++] = levels[i];
		if (input->gathered == SMLM_SPEECH_BLOCK_SAMPLES)
			finish_block(input);
	}
	pass(input, count);
}

void
smlm_samples_heard(smlm_samples_input_t *input, const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	if (input->settling > 0) {
		input->settling--;
		return;
	}
	measure(input, run);
	if (input->left > 0)
		record(input, run);
}

/* What was gathered lies before what is missing, so it is lost with it. */
void
smlm_samples_missed(smlm_samples_input_t *input, uint32_t runs)
{
	const uint64_t missing = (uint64_t)runs * SMLM_VOICE_RUN;
	uint32_t count;

	if (input->settling > 0 || input->left == 0)
		return;
	count = (uint32_t)(input->left < missing ? input->left : missing);
	lose(input, input->gathered + count);
	input->gathered = 0;
	tell_taker(input);
	pass(input, count);
}

/* Drops the recording.  A block that is lent keeps its place until it is given back. */
static void
forget(smlm_samples_input_t *input)
{
	input->kept = input->lent ? 1 : 0;
	input->gathered = 0;
	input->lost = 0;
	input->left = 0;
}

static uint64_t
input_listen(void *state, uint32_t what, uint32_t second, uint32_t third)
{
	smlm_samples_input_t *const input = state;
	uint32_t before;

	(void)second;
	(void)third;
	if (what >= DOINGS)
		return (SMLM_KINDS_ERROR_Samples_input_listen_Range);
	before = input->source->lock();
	if (what == MEASURE) {
		start_listening(input);
	} else {
		rest(input);
		forget(input);
		tell_taker(input);
	}
	input->source->unlock(before);
	return (0);
}

static uint64_t
input_loudness(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	smlm_samples_input_t *const input = state;
	const uint32_t before = input->source->lock();
	const bool is_measured = input->is_measured;
	const uint64_t loudest = input->loudest;
	int32_t decibels;

	(void)first;
	(void)second;
	(void)third;
	input->is_measured = false;
	input->refused = !is_measured;
	input->source->unlock(before);
	if (!is_measured)
		return (SMLM_KINDS_ERROR_Samples_input_loudness_Empty);
	decibels = input->source->least_decibels + decibels_over_quietest(loudest);
	return ((uint64_t)(uint32_t)decibels << 32);
}

static uint64_t
input_record(void *state, uint32_t length, uint32_t second, uint32_t third)
{
	smlm_samples_input_t *const input = state;
	uint32_t before;

	(void)second;
	(void)third;
	if (length > INT32_MAX)
		return (SMLM_KINDS_ERROR_Samples_input_record_Range);
	before = input->source->lock();
	forget(input);
	input->left = (uint64_t)length * SMLM_SPEECH_A_SECOND / 1000;
	smlm_voice_begin(&input->voice, input->source->greatest_factor);
	smlm_speech_encoder_begin(&input->encoder);
	if (input->left > 0) {
		start_listening(input);
	} else {
		rest(input);
		tell_taker(input);
	}
	input->source->unlock(before);
	return (0);
}

/*
 * What a take is answered that is lent nothing: a loss, behind which there is nothing but
 * the end, which a watch is owed; or that there is no more, or none yet.
 */
static uint64_t
nothing_to_lend(smlm_samples_input_t *input)
{
	const uint64_t lost = input->lost;

	if (!input->lent && lost > 0) {
		input->lost = 0;
		if (input->left == 0)
			smlm_device_ready(input->ready);
		return (lost << 32 | SMLM_KINDS_ERROR_Samples_input_take_Lost);
	}
	if (!input->lent && input->left == 0)
		return (SMLM_KINDS_ERROR_Samples_input_take_Over);
	input->refused_take = true;
	return (SMLM_KINDS_ERROR_Samples_input_take_Empty);
}

static uint64_t
lend_heard(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_samples_input_t *const input = state;
	const uint32_t before = input->source->lock();
	uint64_t status = 0;

	(void)first;
	(void)second;
	(void)third;
	if (!input->lent && input->kept > 0) {
		input->lent = true;
		*lent = (smlm_lent_t){ .bytes = input->room[input->first],
		    .length = input->lengths[input->first] };
	} else {
		status = nothing_to_lend(input);
	}
	input->source->unlock(before);
	return (status);
}

/* A take that leaves something behind it owes the watch another look. */
static void
take_heard(void *state, uint32_t count)
{
	smlm_samples_input_t *const input = state;
	const uint32_t before = input->source->lock();

	(void)count;
	input->lent = false;
	input->first = (input->first + 1) % SMLM_SAMPLES_HEARD_BLOCKS;
	input->kept--;
	if (input->kept > 0 || input->lost > 0 || input->left == 0)
		smlm_device_ready(input->ready);
	input->source->unlock(before);
}

void
smlm_samples_input_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_samples_input_t *const input = storage;

	(void)parameters;
	(void)strings;
	(void)end;
	input->source = state;
	input->ready = ready;
	input->source->open(input);
}

void
smlm_samples_input_reset(void *state, uint32_t end)
{
	smlm_samples_input_t *const input = state;
	const uint32_t before = input->source->lock();

	(void)end;
	rest(input);
	input->lent = false;
	forget(input);
	input->refused = false;
	input->refused_take = false;
	input->source->unlock(before);
}

smlm_device_call_t *const
    smlm_samples_input_calls[SMLM_KINDS_OPERATIONS_Samples_input] = {
		[LISTEN] = input_listen, [LOUDNESS] = input_loudness,
		[RECORD] = input_record };
const smlm_scope_t
    smlm_samples_input_scopes[SMLM_KINDS_OPERATIONS_Samples_input] = {
		[TAKE] = { .open = lend_heard, .close = take_heard } };
const uint8_t smlm_samples_input_ends[SMLM_KINDS_ENDS_Samples_input] = {
	SMLM_KINDS_END_Samples_input_drop };
