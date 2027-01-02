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
	LOUDNESS = SMLM_KINDS_OPERATION_Samples_input_loudness
};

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

void
smlm_samples_heard(smlm_samples_input_t *input, const int16_t run[SMLM_SAMPLES_HEARD_RUN])
{
	uint64_t square;

	if (input->settling > 0) {
		input->settling--;
		return;
	}
	square = square_of(run);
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

/* Ends what the hardware does, and nobody is told of what it heard. */
static void
rest(smlm_samples_input_t *input)
{
	input->source->stop(input);
	input->listens = false;
	input->is_measured = false;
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
	if (what == REST && input->listens) {
		rest(input);
	} else if (what == MEASURE && !input->listens) {
		input->settling = input->source->settling_runs;
		input->listens = true;
		input->source->start(input);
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
	if (input->listens)
		rest(input);
	input->refused = false;
	input->source->unlock(before);
}

smlm_device_call_t *const
    smlm_samples_input_calls[SMLM_KINDS_OPERATIONS_Samples_input] = {
	[LISTEN] = input_listen, [LOUDNESS] = input_loudness };
const uint8_t smlm_samples_input_ends[SMLM_KINDS_ENDS_Samples_input] = {
	SMLM_KINDS_END_Samples_input_drop };
