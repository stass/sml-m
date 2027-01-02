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

enum {
	PLAIN = SMLM_KINDS_WORD_Samples_input_codec_adpcm,
	DENSE = SMLM_KINDS_WORD_Samples_input_codec_gsm
};

/* How a codec is fed. */
typedef struct {
	uint32_t	frame;		/* levels */
	uint32_t	parts;		/* of the work on a frame */
	uint32_t	block;		/* bytes of a full one */
} codec_t;

static const codec_t codecs[] = {
	[PLAIN] = { .frame = SMLM_SPEECH_BLOCK_SAMPLES, .parts = 1,
	    .block = SMLM_SPEECH_BLOCK_BYTES },
	[DENSE] = { .frame = SMLM_SPEECH_GSM_FRAME_SAMPLES, .parts = SMLM_SPEECH_GSM_PARTS,
	    .block = SMLM_SPEECH_GSM_BLOCK_BYTES } };

/* The parts that are done behind a run. */
enum { PARTS_A_RUN = 2 };
static_assert(PARTS_A_RUN * SMLM_SPEECH_GSM_FRAME_SAMPLES >=
    SMLM_SPEECH_GSM_PARTS * SMLM_VOICE_RUN, "a frame is done before the next is there");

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

/*
 * Counts levels that the recording lacks, and tells whoever waits: the greatest count, which
 * an int holds, stays.
 */
static void
lose(smlm_samples_input_t *input, uint32_t count)
{
	const uint64_t lost = (uint64_t)input->lost + count;

	input->lost = lost < INT32_MAX ? (uint32_t)lost : INT32_MAX;
	tell_taker(input);
}

static const codec_t *
codec_of(const smlm_samples_input_t *input)
{
	return (&codecs[input->is_dense ? DENSE : PLAIN]);
}

static uint8_t *
block_at(smlm_samples_input_t *input, uint32_t at)
{
	return (input->is_dense ? input->speech.dense.room[at] : input->speech.plain.room[at]);
}

/* Keeps the block in the making with the bytes that it has, if it has any. */
static void
keep_block(smlm_samples_input_t *input)
{
	if (input->made == 0)
		return;
	input->lengths[(input->first + input->kept) % SMLM_SAMPLES_HEARD_BLOCKS] =
	    (uint8_t)input->made;
	input->made = 0;
	input->kept++;
	tell_taker(input);
}

/* Does the next part of the frame at work, with the last of which its bytes are there. */
static void
work_part(smlm_samples_input_t *input)
{
	const codec_t *const codec = codec_of(input);
	uint8_t *const block = block_at(input,
	    (input->first + input->kept) % SMLM_SAMPLES_HEARD_BLOCKS);
	int16_t *const levels = &input->levels[input->works];
	const uint32_t part = codec->parts - input->parts;
	size_t bytes;

	bytes = input->is_dense ?
	    smlm_speech_gsm_encode(&input->speech.dense.encoder, part, levels, input->worked,
		block, input->made) :
	    smlm_speech_encode(&input->speech.plain.encoder, levels, input->worked, block);
	input->parts--;
	if (input->parts > 0)
		return;
	input->made = (uint32_t)bytes;
	if (input->made == codec->block)
		keep_block(input);
}

/* Does so many parts at the most, and gives how many of them were not needed. */
static uint32_t
work(smlm_samples_input_t *input, uint32_t most)
{
	for (; most > 0 && input->parts > 0; most--)
		work_part(input);
	return (most);
}

/* Ends the work on what is there, as nothing will be gathered behind it. */
static void
finish_work(smlm_samples_input_t *input)
{
	(void)work(input, UINT32_MAX);
	keep_block(input);
}

/*
 * Puts the levels that are gathered to work, or loses them where no block can be made of them.
 * The frame before is done by then, but for the last one of a recording, which may be short.
 */
static void
hand_over(smlm_samples_input_t *input)
{
	const codec_t *const codec = codec_of(input);
	const uint32_t behind = input->gathers + codec->frame;

	(void)work(input, UINT32_MAX);
	if (input->lost > 0 || input->kept == SMLM_SAMPLES_HEARD_BLOCKS) {
		lose(input, input->gathered);
	} else {
		input->works = input->gathers;
		input->worked = input->gathered;
		input->parts = codec->parts;
		input->gathers = behind + codec->frame <= SMLM_SAMPLES_HEARD_LEVELS ? behind : 0;
	}
	input->gathered = 0;
}

/*
 * Takes count levels off what the recording still wants, with the last of which it ends.  The
 * hardware rests then, so what is left of the work has the time, and the last block or loss has
 * told whoever waits.
 */
static void
pass(smlm_samples_input_t *input, uint32_t count)
{
	input->left -= count;
	if (input->left > 0)
		return;
	if (input->gathered > 0)
		hand_over(input);
	finish_work(input);
	rest(input);
}

static void
record(smlm_samples_input_t *input, const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	const uint32_t count = input->left < SMLM_VOICE_RUN ?
	    (uint32_t)input->left : SMLM_VOICE_RUN;
	const uint32_t frame = codec_of(input)->frame;
	uint32_t most = work(input, PARTS_A_RUN);
	int16_t levels[SMLM_VOICE_RUN];

	smlm_voice_make(&input->voice, input->source->greatest_factor, run, levels);
	for (uint32_t i = 0; i < count; i++) {
		input->levels[input->gathers + input->gathered++] = levels[i];
		if (input->gathered < frame)
			continue;
		hand_over(input);
		most = work(input, most);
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

/*
 * What was gathered lies before what is missing, so it is lost with it, and a block that has a
 * frame already is kept before both.
 */
void
smlm_samples_missed(smlm_samples_input_t *input, uint32_t runs)
{
	const uint64_t missing = (uint64_t)runs * SMLM_VOICE_RUN;
	uint32_t count;

	if (input->settling > 0 || input->left == 0)
		return;
	count = (uint32_t)(input->left < missing ? input->left : missing);
	finish_work(input);
	lose(input, input->gathered + count);
	input->gathered = 0;
	pass(input, count);
}

/* Drops the recording.  A block that is lent keeps its place until it is given back. */
static void
forget(smlm_samples_input_t *input)
{
	input->kept = input->lent ? 1 : 0;
	input->made = 0;
	input->parts = 0;
	input->gathers = 0;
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
	smlm_voice_begin(&input->voice, input->source->greatest_factor,
	    input->source->most_hiss);
	if (input->is_dense)
		smlm_speech_gsm_encoder_begin(&input->speech.dense.encoder);
	else
		smlm_speech_encoder_begin(&input->speech.plain.encoder);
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
		*lent = (smlm_lent_t){ .bytes = block_at(input, input->first),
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

	(void)strings;
	(void)end;
	input->is_dense = parameters[SMLM_KINDS_PARAMETER_Samples_input_codec] == DENSE;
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
const smlm_range_t smlm_samples_input_codecs[SMLM_KINDS_PARAMETERS_Samples_input] = {
	[SMLM_KINDS_PARAMETER_Samples_input_codec] = {
		SMLM_KINDS_LEAST_Samples_input_codec, SMLM_KINDS_GREATEST_Samples_input_codec } };
