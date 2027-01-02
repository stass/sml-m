/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The codec is fixed to the bit, by the arithmetic that clause 5 of ETSI EN 300 961
 * states, and the numbers of clauses below are that standard's.  A level is a fraction
 * of 1 in 16 bits, held at the ends of its scale.
 *
 * A frame is a filter that follows the mouth, as eight logarithmic area ratios, and a
 * residual that the filter makes sound of, in four quarters of 40 samples.  A quarter is
 * an earlier piece of the residual, lag samples back and times gain, and on it every
 * third sample from grid on as a pulse, each a part of the loudest one.
 */

#include "speech_gsm.h"

enum {
	FRAME = SMLM_SPEECH_GSM_FRAME_SAMPLES,
	RATIOS = 8,
	QUARTERS = SMLM_SPEECH_GSM_QUARTERS,
	QUARTER = FRAME / QUARTERS,
	PULSES = 13,
	APART = 3,			/* from a pulse to the next */
	GRIDS = 4,
	SHORTEST_LAG = 40,
	LONGEST_LAG = 120,		/* as much as is kept of the residual */
	TAPS = 11,			/* of the filter that weighs */
	EMPHASIS = 28180		/* 0.86 */
};

/* The values of a quarter in the order of the stream, each in a byte. */
typedef struct {
	uint8_t	lag;
	uint8_t	gain;
	uint8_t	grid;
	uint8_t	loudest;
	uint8_t	pulses[PULSES];
} quarter_t;

/* How a coded loudest pulse scales its quarter. */
typedef struct {
	unsigned	shift;
	unsigned	mantissa;
} scale_t;

static const uint8_t ratio_bits[] = { SMLM_SPEECH_GSM_RATIO_BITS_ROW };
static const uint8_t quarter_bits[] = { SMLM_SPEECH_GSM_QUARTER_BITS_ROW };

/* Tables 5.1 and 5.2: a ratio times slope plus offset is what is coded of it. */
static const int16_t slope[] = { 20480, 20480, 20480, 20480, 13964, 15360, 8534, 9036 };
static const int16_t offset[] = { 0, 0, 2048, -2560, 94, -1792, -341, -1144 };
static const int16_t slope_inverse[] = {
	13107, 13107, 13107, 13107, 19223, 17476, 31454, 29708
};
/* Tables 5.3: the gains, and between each two the level above which the next is taken. */
static const int16_t gains[] = { 3277, 11469, 21299, 32767 };
static const int16_t gain_levels[] = { 6554, 16384, 26214 };
/* Table 5.4. */
static const int16_t weights[] = {
	-134, -374, 0, 2054, 5741, 8192, 5741, 2054, 0, -374, -134
};
/* Table 5.5. */
static const int16_t mantissa_inverse[] = {
	29128, 26215, 23832, 21846, 20165, 18725, 17476, 16384
};

static_assert(sizeof(ratio_bits) == RATIOS &&
    sizeof(quarter_bits) == sizeof(quarter_t));
static_assert(SMLM_SPEECH_GSM_BLOCK_SAMPLES == 2 * FRAME &&
    SMLM_SPEECH_GSM_PARTS == 1 + QUARTERS &&
    SMLM_SPEECH_GSM_FRAME_BITS == 8 * (SMLM_SPEECH_GSM_FRAME_BYTES - 1) + 4 &&
    SMLM_SPEECH_GSM_BLOCK_BYTES == 2 * SMLM_SPEECH_GSM_FRAME_BYTES - 1);

/*
 * For size at every level of optimization, but for the loops in which the work is: these are
 * unrolled, which is a fifth more code for a sixth less work to make a frame and a quarter less
 * to play one.
 */
#pragma clang attribute push([[clang::minsize]], apply_to = function)

/* ------------------------------------------------------------------ arithmetic */

static int16_t
held(int32_t value)
{
	if (value < INT16_MIN)
		return (INT16_MIN);
	if (value > INT16_MAX)
		return (INT16_MAX);
	return ((int16_t)value);
}

/* a times b, rounded.  They are never both the lowest level, as one is a factor. */
static int32_t
times(int32_t a, int32_t b)
{
	return ((a * b + (1 << 14)) >> 15);
}

static int32_t
size_of(int32_t value)
{
	return (value < 0 ? -value : value);
}

/* The bits that value, which is not below zero, has. */
static int
bits_of(int32_t value)
{
	return (value == 0 ? 0 : 32 - __builtin_clz((unsigned)value));
}

/* The upper half of value, once it is moved up as a number of so many bits can be. */
static int32_t
upper_half(int32_t value, int bits)
{
	return ((int32_t)((uint32_t)value << (31 - bits)) >> 16);
}

/* How loud the loudest of count samples is, each of which is apart from the next. */
static int32_t
loudest_of(const int16_t *samples, size_t count, size_t apart)
{
	int32_t loudest = 0;

	for (size_t i = 0; i < count; i++) {
		int32_t size = size_of(samples[i * apart]);

		loudest = size > loudest ? size : loudest;
	}
	return (held(loudest));
}

/* ---------------------------------------------------------------- what both ways do */

/* The reflection coefficient of a logarithmic area ratio, in three straight pieces. */
static int32_t
reflection(int32_t ratio)
{
	int32_t size = size_of(ratio);

	if (size < 11059)
		size *= 2;
	else if (size < 20070)
		size += 11059;
	else
		size = (size >> 2) + 26112;
	return (ratio < 0 ? -size : size);
}

/*
 * The ratio with which the part of a frame is filtered: the last frame's goes over into
 * this one's in three steps.
 */
static int32_t
ratio_between(int32_t last, int32_t now, int part)
{
	switch (part) {
	case 0:
		return ((last >> 2) + (now >> 2) + (last >> 1));
	case 1:
		return ((last >> 1) + (now >> 1));
	case 2:
		return ((last >> 2) + (now >> 2) + (now >> 1));
	default:
		return (now);
	}
}

/* The residual's sample of a sample. */
static int16_t
analyzed(int16_t delays[RATIOS], const int16_t reflections[RATIOS], int16_t sample)
{
	int16_t passed = sample;

#pragma clang loop unroll(full)
	for (int i = 0; i < RATIOS; i++) {
		int16_t next = held(delays[i] + times(reflections[i], sample));

		sample = held(sample + times(reflections[i], delays[i]));
		delays[i] = passed;
		passed = next;
	}
	return (sample);
}

/* The sample of the residual's sample. */
static int16_t
synthesized(int16_t delays[RATIOS], const int16_t reflections[RATIOS], int16_t sample)
{
#pragma clang loop unroll(full)
	for (int i = RATIOS - 1; i >= 0; i--) {
		sample = held(sample - times(reflections[i], delays[i]));
		if (i < RATIOS - 1)
			delays[i + 1] = held(delays[i] + times(reflections[i], sample));
	}
	delays[0] = sample;
	return (sample);
}

/* Takes a frame through the filter of its ratios: 5.2.8 to 5.2.10, and 5.3.3 and 5.3.4. */
static void
filter(smlm_speech_gsm_past_t *past, const uint8_t coded[RATIOS], int16_t samples[FRAME],
    bool is_played)
{
	static const uint8_t ends[] = { 13, 27, 40, FRAME };
	int16_t now[RATIOS], reflections[RATIOS];
	size_t at = 0;

	for (int i = 0; i < RATIOS; i++) {
		int32_t middle = 1 << (ratio_bits[i] - 1);

		now[i] = (int16_t)(2 * times(slope_inverse[i],
		    (coded[i] - middle) * 1024 - 2 * offset[i]));
	}
	for (int part = 0; part < (int)sizeof(ends); part++) {
		for (int i = 0; i < RATIOS; i++)
			reflections[i] = (int16_t)reflection(
			    ratio_between(past->ratios[i], now[i], part));
		for (; at < ends[part]; at++)
			samples[at] = is_played ?
			    synthesized(past->delays, reflections, samples[at]) :
			    analyzed(past->delays, reflections, samples[at]);
	}
	__builtin_memcpy(past->ratios, now, sizeof(now));
}

/* Begins the residual of a quarter with an earlier piece of it: 5.2.12 and 5.3.2. */
static void
repeat(smlm_speech_gsm_past_t *past, unsigned lag, unsigned gain)
{
	int16_t *quarter = &past->residual[LONGEST_LAG];

	for (int i = 0; i < QUARTER; i++)
		quarter[i] = (int16_t)times(gains[gain], quarter[i - (int)lag]);
}

/* 5.2.15, the exponent and the mantissa of what stands for the loudest pulse. */
static scale_t
scale_of(unsigned loudest)
{
	int exponent = loudest > 15 ? (int)(loudest >> 3) - 1 : 0;
	int mantissa = (int)loudest - exponent * 8;

	for (; mantissa < 8; exponent--)
		mantissa = mantissa * 2 + 1;
	return ((scale_t){ (unsigned)(6 - exponent), (unsigned)(mantissa - 8) });
}

/* Puts a quarter's pulses on its residual, which is then the past: 5.2.16 to 5.2.18. */
static void
add_pulses(smlm_speech_gsm_past_t *past, const quarter_t *coded)
{
	scale_t scale = scale_of(coded->loudest);
	int32_t factor = 18431 + 2048 * (int32_t)scale.mantissa;	/* table 5.6 */
	int32_t half = (1 << scale.shift) >> 1;
	int16_t *to = &past->residual[LONGEST_LAG + coded->grid];

	for (int i = 0; i < PULSES; i++, to += APART) {
		int32_t pulse = times(factor, (coded->pulses[i] * 2 - 7) * 4096);

		*to = held(*to + ((pulse + half) >> scale.shift));
	}
	__builtin_memmove(past->residual, &past->residual[QUARTER],
	    LONGEST_LAG * sizeof(past->residual[0]));
}

/* Where a part of a frame begins in its block: the filter is part 0, and a quarter each other. */
static size_t
bit_of(bool is_second, unsigned part)
{
	return ((is_second ? SMLM_SPEECH_GSM_FRAME_BITS : 0) + (part == 0 ? 0 :
	    SMLM_SPEECH_GSM_FILTER_BITS + (part - 1) * SMLM_SPEECH_GSM_A_QUARTER_BITS));
}

/* ------------------------------------------------------------------ to make a frame */

/*
 * Takes off the level at which the samples rest, and lifts the high ones: 5.2.1 to 5.2.3.
 * The samples are halved first, so the filter's level stays within 30 bits and none of the
 * sums for it can go beyond the scale.
 */
static void
prepare(smlm_speech_gsm_encoder_t *encoder, int16_t samples[FRAME])
{
	for (int i = 0; i < FRAME; i++) {
		int16_t sample = (int16_t)((samples[i] >> 3) * 4);
		int32_t step = sample - encoder->last;
		int32_t high = encoder->level >> 15, low = encoder->level & 0x7fff;
		int16_t clean;

		encoder->last = sample;
		encoder->level = high * 32735 + step * (1 << 15) +
		    times(low, 32735);
		clean = (int16_t)((encoder->level + (1 << 14)) >> 15);
		samples[i] = held(clean + times(encoder->past.emphasis, -EMPHASIS));
		encoder->past.emphasis = clean;
	}
}

/* 5.2.4.  The samples lose the bits that the sums have no room for. */
static void
correlate(int16_t samples[FRAME], int32_t sums[RATIOS + 1])
{
	int bits = bits_of(loudest_of(samples, FRAME, 1));
	int shift = bits > 11 ? bits - 11 : 0;

	for (int i = 0; i < FRAME; i++)
		samples[i] = (int16_t)((samples[i] + ((1 << shift) >> 1)) >> shift);
	for (int lag = 0; lag <= RATIOS; lag++) {
		int32_t sum = 0;

#pragma clang loop unroll_count(4)
		for (int i = lag; i < FRAME; i++)
			sum += samples[i] * samples[i - lag];
		sums[lag] = sum;
	}
	/* The loudest sample may come out as the lowest level, as the standard has it. */
	for (int i = 0; i < FRAME; i++)
		samples[i] = (int16_t)(samples[i] * (1 << shift));
}

/* The logarithmic area ratio of a reflection coefficient's size: 5.2.6. */
static int32_t
area_ratio(int32_t size)
{
	if (size < 22118)
		return (size >> 1);
	if (size < 31130)
		return (size - 11059);
	return ((size - 26112) * 4);
}

static uint8_t
coded_ratio(int i, int32_t ratio)
{
	int32_t middle = 1 << (ratio_bits[i] - 1);
	int32_t code = ((slope[i] * ratio >> 15) + offset[i] + 256) >> 9;

	code = code < -middle ? -middle : code;
	return ((uint8_t)((code < middle ? code : middle - 1) + middle));
}

/* The filter that leaves the least of a frame, by Schur's recursion: 5.2.5 to 5.2.7. */
static void
find_filter(int16_t samples[FRAME], uint8_t coded[RATIOS])
{
	int32_t sums[RATIOS + 1];
	int16_t upper[RATIOS + 1], lower[RATIOS + 1];
	bool is_stable;
	int bits;

	correlate(samples, sums);
	bits = bits_of(sums[0]);
	for (int i = 0; i <= RATIOS; i++)
		upper[i] = lower[i] = (int16_t)upper_half(sums[i], bits);
	is_stable = sums[0] != 0;
	for (int i = 0; i < RATIOS; i++) {
		int32_t size = size_of(upper[1]), factor, ratio;

		is_stable = is_stable && upper[0] >= size;
		if (!is_stable) {
			coded[i] = coded_ratio(i, 0);
			continue;
		}
		/* Nothing may be left of a sound that the filter follows wholly. */
		factor = size == 0 ? 0 : held(size * (1 << 15) / upper[0]);
		ratio = area_ratio(factor);
		if (upper[1] > 0) {
			factor = -factor;
			ratio = -ratio;
		}
		coded[i] = coded_ratio(i, ratio);
		upper[0] = held(upper[0] + times(upper[1], factor));
		for (int k = 1; k < RATIOS - i; k++) {
			int16_t next = upper[k + 1];

			upper[k] = held(next + times(lower[k], factor));
			lower[k] = held(lower[k] + times(next, factor));
		}
	}
}

/*
 * The lag at which the past is most like the quarter, and its gain: 5.2.11.  The search
 * is most of an encoder's work.
 */
static void
find_lag(const int16_t past[LONGEST_LAG], const int16_t quarter[QUARTER], quarter_t *coded)
{
	int bits = bits_of(loudest_of(quarter, QUARTER, 1));
	int shift = bits > 9 ? bits - 9 : 0;
	int16_t scaled[QUARTER];
	int32_t most = 0, power = 0;
	unsigned lag = SHORTEST_LAG, gain = 0;

	for (int i = 0; i < QUARTER; i++)
		scaled[i] = (int16_t)(quarter[i] >> shift);
	for (unsigned l = SHORTEST_LAG; l <= LONGEST_LAG; l++) {
		const int16_t *from = &past[LONGEST_LAG - l];
		int32_t sum = 0;

#pragma clang loop unroll_count(8)
		for (int i = 0; i < QUARTER; i++)
			sum += scaled[i] * from[i];
		if (sum > most) {
			most = sum;
			lag = l;
		}
	}
	most = most * 2 >> (6 - shift);
	for (int i = 0; i < QUARTER; i++) {
		int32_t level = past[LONGEST_LAG - lag + (unsigned)i] >> 3;

		power += level * level * 2;
	}
	if (most > 0 && most >= power) {
		gain = 3;
	} else if (most > 0) {
		int32_t alike = upper_half(most, bits_of(power));
		int32_t whole = upper_half(power, bits_of(power));

		while (gain < 3 && alike > whole * gain_levels[gain] >> 15)
			gain++;
	}
	coded->lag = (uint8_t)lag;
	coded->gain = (uint8_t)gain;
}

/* What of the quarter the past does not have, weighed by a filter: 5.2.12 and 5.2.13. */
static void
weigh(const int16_t repeated[QUARTER], int16_t quarter[QUARTER])
{
	int16_t left[QUARTER + TAPS - 1] = { 0 };

	for (int i = 0; i < QUARTER; i++)
		left[TAPS / 2 + i] = held(quarter[i] - repeated[i]);
	for (int i = 0; i < QUARTER; i++) {
		int32_t sum = 1 << 12;

#pragma clang loop unroll(full)
		for (int k = 0; k < TAPS; k++)
			sum += left[i + k] * weights[k];
		quarter[i] = held(sum >> 13);
	}
}

/* The loudest of the four ways to take every third sample: 5.2.14. */
static unsigned
find_grid(const int16_t quarter[QUARTER])
{
	int32_t most = 0;
	unsigned grid = 0;

	for (unsigned g = 0; g < GRIDS; g++) {
		int32_t power = 0;

		for (unsigned i = 0; i < PULSES; i++) {
			int32_t level = quarter[g + APART * i] >> 2;

			power += level * level;
		}
		if (power > most) {
			most = power;
			grid = g;
		}
	}
	return (grid);
}

/* The pulses from their first one on, each as a part of the loudest: 5.2.15. */
static void
code_pulses(const int16_t *pulses, quarter_t *coded)
{
	int32_t loudest = loudest_of(pulses, PULSES, APART);
	int exponent = bits_of(loudest) > 9 ? bits_of(loudest) - 9 : 0;
	scale_t scale;

	coded->loudest = (uint8_t)((loudest >> (exponent + 5)) + exponent * 8);
	scale = scale_of(coded->loudest);
	for (int i = 0; i < PULSES; i++) {
		int16_t scaled = (int16_t)(pulses[APART * i] * (1 << scale.shift));
		int32_t part = scaled * mantissa_inverse[scale.mantissa] >> 15;

		coded->pulses[i] = (uint8_t)((part >> 12) + 4);
	}
}

/*
 * Puts values into the block from a bit on, one behind the other and each with its lowest bit
 * first.  What a byte held that it begins is gone.
 */
static void
pack(const uint8_t *values, const uint8_t *bits, size_t count, uint8_t *block, size_t at)
{
	for (size_t i = 0; i < count; at += bits[i++]) {
		uint8_t *to = &block[at / 8];
		unsigned value = (unsigned)values[i] << at % 8;

		*to = (uint8_t)(at % 8 == 0 ? value : *to | value);
		if (at % 8 + bits[i] > 8)
			to[1] = (uint8_t)(value >> 8);
	}
}

void
smlm_speech_gsm_encoder_begin(smlm_speech_gsm_encoder_t *encoder)
{
	*encoder = (smlm_speech_gsm_encoder_t){ 0 };
}

/* The filter of a frame, and the residual that it leaves in the place of the samples. */
static void
code_filter(smlm_speech_gsm_encoder_t *encoder, int16_t samples[FRAME], uint8_t *block,
    bool is_second)
{
	uint8_t ratios[RATIOS];

	prepare(encoder, samples);
	find_filter(samples, ratios);
	filter(&encoder->past, ratios, samples, false);
	pack(ratios, ratio_bits, RATIOS, block, bit_of(is_second, 0));
}

static void
code_quarter(smlm_speech_gsm_past_t *past, int16_t quarter[QUARTER], uint8_t *block, size_t at)
{
	quarter_t coded;

	find_lag(past->residual, quarter, &coded);
	repeat(past, coded.lag, coded.gain);
	weigh(&past->residual[LONGEST_LAG], quarter);
	coded.grid = (uint8_t)find_grid(quarter);
	code_pulses(&quarter[coded.grid], &coded);
	add_pulses(past, &coded);
	pack((const uint8_t *)&coded, quarter_bits, sizeof(coded), block, at);
}

size_t
smlm_speech_gsm_encode(smlm_speech_gsm_encoder_t *encoder, unsigned part,
    int16_t samples[static FRAME], size_t count,
    uint8_t block[static SMLM_SPEECH_GSM_BLOCK_BYTES], size_t size)
{
	bool is_second = size == SMLM_SPEECH_GSM_FRAME_BYTES;

	if (count == 0 || count > FRAME || (size != 0 && !is_second))
		return (0);
	if (part == 0) {
		for (size_t i = count; i < FRAME; i++)
			samples[i] = samples[count - 1];
		code_filter(encoder, samples, block, is_second);
		return (0);
	}
	code_quarter(&encoder->past, &samples[(part - 1) * QUARTER], block,
	    bit_of(is_second, part));
	if (part < QUARTERS)
		return (0);
	return (is_second ? SMLM_SPEECH_GSM_BLOCK_BYTES : SMLM_SPEECH_GSM_FRAME_BYTES);
}

/* ------------------------------------------------------------------ to play a frame */

/* The values that pack() put there. */
static void
unpack(const uint8_t *block, size_t at, const uint8_t *bits, size_t count, uint8_t *values)
{
	for (size_t i = 0; i < count; at += bits[i++]) {
		unsigned value = block[at / 8];

		if (at % 8 + bits[i] > 8)
			value |= (unsigned)block[at / 8 + 1] << 8;
		values[i] = (uint8_t)(value >> at % 8 & ((1u << bits[i]) - 1));
	}
}

size_t
smlm_speech_gsm_samples(size_t size)
{
	if (size == SMLM_SPEECH_GSM_BLOCK_BYTES)
		return (SMLM_SPEECH_GSM_BLOCK_SAMPLES);
	return (size == SMLM_SPEECH_GSM_FRAME_BYTES ? FRAME : 0);
}

void
smlm_speech_gsm_decoder_begin(smlm_speech_gsm_decoder_t *decoder)
{
	*decoder = (smlm_speech_gsm_decoder_t){ .lag = SHORTEST_LAG };
}

/* 5.3.2.  A lag that is none, which only a stranger's frame has, is the one before it. */
static void
play_quarter(smlm_speech_gsm_decoder_t *decoder, const quarter_t *coded,
    int16_t quarter[QUARTER])
{
	smlm_speech_gsm_past_t *past = &decoder->past;

	if (coded->lag >= SHORTEST_LAG && coded->lag <= LONGEST_LAG)
		decoder->lag = coded->lag;
	repeat(past, decoder->lag, coded->gain);
	add_pulses(past, coded);
	__builtin_memcpy(quarter, &past->residual[LONGEST_LAG - QUARTER],
	    QUARTER * sizeof(quarter[0]));
}

size_t
smlm_speech_gsm_decode(smlm_speech_gsm_decoder_t *decoder, const uint8_t *block, size_t size,
    bool is_second, int16_t samples[static FRAME])
{
	smlm_speech_gsm_past_t *past = &decoder->past;
	uint8_t ratios[RATIOS];

	if (smlm_speech_gsm_samples(size) <= (is_second ? FRAME : 0))
		return (0);
	for (unsigned q = 0; q < QUARTERS; q++) {
		quarter_t coded;

		unpack(block, bit_of(is_second, q + 1), quarter_bits, sizeof(coded),
		    (uint8_t *)&coded);
		play_quarter(decoder, &coded, &samples[q * QUARTER]);
	}
	unpack(block, bit_of(is_second, 0), ratio_bits, RATIOS, ratios);
	filter(past, ratios, samples, true);
	for (int i = 0; i < FRAME; i++) {
		past->emphasis = held(samples[i] + times(past->emphasis, EMPHASIS));
		samples[i] = (int16_t)(held(2 * past->emphasis) & ~7);
	}
	return (FRAME);
}

#pragma clang attribute pop
