/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A speaker (speaker.c) from the calls of a program to the amplifier's pads: the driver of
 * sound and the ESP32-S3's glue over a model of its I2S unit and its DMA
 * (esp32s3_i2s_model.h), which watches what the DMA reads and when, and ends the test at the
 * first breach.  Each case runs over every chip that the manual leaves possible.
 *
 * The T-Deck's pads and the greatest level of its loudspeaker are written here again.
 */

#include <string.h>

#include "esp32s3_i2s_model.h"
#include "smlm_zephyr.h"
#include "speaker.h"
#include "unit.h"

enum { CLOCK = 7, WORD = 5, DATA = 6, MOST = 8192 };
enum { RUN = 128, BLOCK = 512, FRAMES_MOST = 20000, SECOND = 16000 };
enum { FINISH = SMLM_KINDS_END_Samples_output_finish, CUT = SMLM_KINDS_END_Samples_output_cut };

static const struct {
	bool		looks_ahead;
	uint32_t	queues;
} chips[] = { { false, 128 }, { true, 128 }, { false, 296 }, { true, 296 }, { false, 424 },
	{ true, 424 } };
#define	FOR_EACH_CHIP(c)	for (size_t c = 0; c < sizeof(chips) / sizeof(chips[0]); c++)

static smlm_samples_output_t place;
static smlm_ready_t ready;
static uint32_t rings;

void	smlm_zephyr_doorbell_ring(void)		{ rings++; }

/* ---- what the driver alone has to say: the same calls over a port that records ---- */

static smlm_samples_output_t plain;
static int16_t levels[I2S_MODEL_HEARD];
static uint32_t level_count, plain_runs;

static void	plain_none(smlm_samples_output_t *output)	{ (void)output; }
static bool	plain_stopped(smlm_samples_output_t *o)	{ (void)o; return (plain_runs == 0); }
static uint32_t	plain_lock(void)			{ return (0); }
static void	plain_unlock(uint32_t before)		{ (void)before; }

static void
plain_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	(void)output;
	memcpy(levels + level_count, run->levels, sizeof(run->levels));
	level_count += RUN;
	plain_runs++;
}

static const smlm_samples_port_t plain_port = { .silent_runs = 1, .open = plain_none,
	.stopped = plain_stopped, .start = plain_start, .stop = plain_none,
	.lock = plain_lock, .unlock = plain_unlock };

/* ---- the program ---- */

static bool
send(smlm_samples_output_t *to, const uint8_t samples[], uint32_t count)
{
	const smlm_scope_t *const scope =
	    &smlm_samples_scopes[SMLM_KINDS_OPERATION_Samples_output_send];
	smlm_lent_t lent;

	if (scope->open(to, 0, 0, 0, &lent) != 0)
		return (false);
	memcpy(lent.room, samples, count);
	scope->close(to, count);
	return (true);
}

/* A frame's time passes, and the handler comes where nothing holds it off. */
static void
frame_passes(void)
{
	i2s_model_frame();
	(void)i2s_model_serve();
}

/* As many of the samples as there is room for go to the output, from *sent on. */
static void
fill(smlm_samples_output_t *to, const uint8_t samples[], uint32_t count, uint32_t *sent)
{
	while (*sent < count) {
		const uint32_t left = count - *sent, next = left < BLOCK ? left : BLOCK;

		if (!send(to, samples + *sent, next))
			return;
		*sent += next;
	}
}

static void
rest(smlm_unit_t *unit)
{
	for (uint32_t i = 0; !smlm_zephyr_speaker_quiet(); i++) {
		SMLM_CHECK(unit, i < FRAMES_MOST);
		frame_passes();
	}
}

static void
play(smlm_unit_t *unit, const uint8_t samples[], uint32_t count)
{
	uint32_t sent = 0;

	for (uint32_t i = 0; sent < count; i++) {
		SMLM_CHECK(unit, i < FRAMES_MOST);
		fill(&place, samples, count, &sent);
		frame_passes();
	}
	rest(unit);
}

static void
open_on(size_t chip)
{
	memset(&place, 0, sizeof(place));
	i2s_model_reset(chips[chip].looks_ahead, chips[chip].queues, &place, sizeof(place));
	smlm_samples_configure((void *)(uintptr_t)&smlm_zephyr_speaker_port, &ready, &place,
	    NULL, NULL, FINISH);
}

/* The levels of the driver for a sound, each as often as it makes it. */
static void
make_plain(const uint8_t samples[], uint32_t count)
{
	uint32_t sent = 0;

	memset(&plain, 0, sizeof(plain));
	level_count = plain_runs = 0;
	smlm_samples_configure((void *)(uintptr_t)&plain_port, &ready, &plain, NULL, NULL,
	    FINISH);
	do {
		fill(&plain, samples, count, &sent);
		plain_runs--;
		smlm_samples_ended(&plain);
	} while (plain_runs > 0);
}

static bool
pads_are(i2s_pad_t pad)
{
	return (i2s_model_pad(CLOCK) == pad && i2s_model_pad(WORD) == pad &&
	    i2s_model_pad(DATA) == pad);
}

static bool
is_at_rest(void)
{
	return (pads_are(I2S_PAD_LOW) && !i2s_model_reads() && !i2s_model_clocks() &&
	    !smlm_zephyr_speaker_stands() && smlm_zephyr_i2s_stopped());
}

static int32_t
held(int32_t level)
{
	return (level > MOST ? MOST : level < -MOST ? -MOST : level);
}

/* From the frame first on the driver's levels went out, each held, and nothing else. */
static void
check_heard(smlm_unit_t *unit, uint32_t first)
{
	const uint32_t count = i2s_model.count - first;

	SMLM_CHECK(unit, count <= level_count && count + RUN > level_count);
	for (uint32_t i = 0; i < count; i++)
		SMLM_CHECK_EQ(unit, (int16_t)i2s_model.heard[first + i], held(levels[i]));
	for (uint32_t i = count; i < level_count; i++)
		SMLM_CHECK_EQ(unit, levels[i], 0);
	SMLM_CHECK_EQ(unit, i2s_model.dropped, 0);
}

/* ---- the sounds ---- */

static uint8_t sound[8 * BLOCK];

/* Every sample there is, over and over, but for those that are the same twice. */
static void
make_noise(void)
{
	for (uint32_t i = 0; i < sizeof(sound); i++)
		sound[i] = (uint8_t)(i * 37 + i / 256);
}

/*
 * A sound of which two neighbors tell their place: levels of at most a fade's step, so that
 * no fade is heard, one above 0 and one below, which count in 23s.  Nothing of it is 0.
 */
enum { DIGITS = 23, TOLD = 2 * DIGITS * DIGITS };

static uint8_t
quiet_sample(uint32_t digit, bool above)
{
	return ((uint8_t)((above ? 0xff : 0x7f) - 1 - digit));
}

static void
make_told(void)
{
	for (uint32_t i = 0; i < TOLD; i++)
		sound[i] = i % 2 == 0 ? quiet_sample(i / 2 % DIGITS, true) :
		    quiet_sample(i / 2 / DIGITS, false);
}

static uint32_t
digit_of(int32_t level)
{
	const int32_t size = level < 0 ? -level : level;

	return ((uint32_t)(size < 132 ? size / 8 - 1 : (size - 132) / 16 + 15));
}

/* The pairs that went out come in their order, none twice, and the last one is there. */
static void
check_told(smlm_unit_t *unit)
{
	uint32_t next = 0;

	for (uint32_t i = 0; i + 1 < i2s_model.count; i++) {
		const int32_t one = (int16_t)i2s_model.heard[i];
		const int32_t other = (int16_t)i2s_model.heard[i + 1];
		uint32_t at;

		if (one <= 0 || other >= 0)
			continue;
		at = digit_of(other) * DIGITS + digit_of(one);
		SMLM_CHECK(unit, at >= next && at < DIGITS * DIGITS);
		next = at + 1;
	}
	SMLM_CHECK_EQ(unit, next, DIGITS * DIGITS);
}

/* ---- the cases ---- */

static void
test_sound(smlm_unit_t *unit)
{
	static const uint32_t lengths[] = { 1, 127, 128, 129, 512, 700, sizeof(sound) };

	make_noise();
	FOR_EACH_CHIP(chip)
		for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
			open_on(chip);
			rings = 0;
			frame_passes();
			SMLM_CHECK(unit, pads_are(I2S_PAD_FLOATS) && !i2s_model_reads());
			SMLM_CHECK(unit, smlm_zephyr_speaker_quiet());
			play(unit, sound, lengths[i]);
			SMLM_CHECK(unit, is_at_rest());
			make_plain(sound, lengths[i]);
			check_heard(unit, 0);
			SMLM_CHECK_EQ(unit, i2s_model.begun, 1);
			SMLM_CHECK_EQ(unit, rings, level_count / RUN);
		}
}

/* A wave and a level that stands, each at the full scale, go out at the board's greatest. */
static void
test_loudest(smlm_unit_t *unit)
{
	int32_t least = 0, greatest = 0;

	for (uint32_t i = 0; i < sizeof(sound); i++)
		sound[i] = i < 2 * BLOCK && i / 9 % 2 == 0 ? 0x00 : 0x80;
	open_on(0);
	play(unit, sound, sizeof(sound));
	make_plain(sound, sizeof(sound));
	check_heard(unit, 0);
	for (uint32_t i = 0; i < i2s_model.count; i++) {
		const int32_t level = (int16_t)i2s_model.heard[i];

		least = level < least ? level : least;
		greatest = level > greatest ? level : greatest;
	}
	SMLM_CHECK_EQ(unit, least, -MOST);
	SMLM_CHECK_EQ(unit, greatest, MOST);
}

/*
 * A handler that comes late by any time and from any moment of a run on: a gap of silence at
 * the most, and the sound goes on behind it.  One that is late by less than a run but for
 * its tail is not heard at all.
 */
static void
test_late(smlm_unit_t *unit)
{
	enum { NOT_HEARD = 100 };

	make_told();
	FOR_EACH_CHIP(chip)
		for (uint32_t from = 300; from < 300 + RUN; from += 9)
			for (uint32_t late = 1; late < 700; late += 13) {
				uint32_t sent = 0;

				open_on(chip);
				for (uint32_t i = 0; i < from + late; i++) {
					i2s_model.masked = i >= from;
					fill(&place, sound, TOLD, &sent);
					frame_passes();
				}
				i2s_model.masked = false;
				play(unit, sound + sent, TOLD - sent);
				SMLM_CHECK(unit, is_at_rest());
				check_told(unit);
				if (late < NOT_HEARD)
					SMLM_CHECK(unit, i2s_model.begun == 1 &&
					    i2s_model.dropped == 0);
			}
}

/*
 * The program sends a block to hardware that has halted behind its last run, before the handler
 * reports that run: the sound begins anew from there, and the run of before is reported all the
 * same.
 */
static void
test_sent_behind_a_halt(smlm_unit_t *unit)
{
	make_told();
	FOR_EACH_CHIP(chip) {
		open_on(chip);
		SMLM_CHECK(unit, send(&place, sound, BLOCK));
		while (place.playing != 1)
			frame_passes();
		i2s_model.masked = true;
		for (uint32_t i = 0; i < 2 * RUN; i++)
			frame_passes();
		SMLM_CHECK(unit, smlm_zephyr_i2s_stopped() && !i2s_model_reads());
		SMLM_CHECK(unit, send(&place, sound + BLOCK, TOLD - 2 * BLOCK));
		SMLM_CHECK(unit, !smlm_zephyr_i2s_stopped() && place.playing == 2);
		SMLM_CHECK(unit, send(&place, sound + TOLD - BLOCK, BLOCK));
		i2s_model.masked = false;
		rest(unit);
		SMLM_CHECK(unit, is_at_rest());
		check_told(unit);
	}
}

/* With no handler any more the DMA reads two runs at the most, and then all is still. */
static void
test_hang(smlm_unit_t *unit)
{
	make_told();
	FOR_EACH_CHIP(chip)
		for (uint32_t from = 1; from < 600; from += 7) {
			uint32_t count;

			open_on(chip);
			SMLM_CHECK(unit, send(&place, sound, BLOCK) &&
			    send(&place, sound + BLOCK, BLOCK));
			for (uint32_t i = 0; i < from; i++)
				frame_passes();
			i2s_model.masked = true;
			for (uint32_t i = 0; i < 2 * RUN + 1; i++)
				frame_passes();
			SMLM_CHECK(unit, !i2s_model_reads());
			for (uint32_t i = 0; i < RUN; i++)
				frame_passes();
			SMLM_CHECK(unit, !i2s_model_clocks());
			count = i2s_model.count;
			SMLM_CHECK(unit, !smlm_zephyr_speaker_stands());
			for (uint32_t i = 0; i < SECOND; i++)
				frame_passes();
			SMLM_CHECK_EQ(unit, i2s_model.count, count);
			SMLM_CHECK(unit, smlm_zephyr_speaker_stands());
			SMLM_CHECK(unit, !smlm_zephyr_speaker_quiet());
			i2s_model.masked = false;
			rest(unit);
		}
}

/*
 * The holder ends at any moment.  The port is not quiet before the DMA is done with the place,
 * and from then on nothing reads it, whoever has it next, and the pads are low.
 */
static void
test_end(smlm_unit_t *unit)
{
	make_told();
	FOR_EACH_CHIP(chip)
		for (uint32_t end = 0; end < 2; end++)
			for (uint32_t at = 0; at < 1500; at += 11) {
				uint32_t sent = 0;

				open_on(chip);
				fill(&place, sound, TOLD, &sent);
				for (uint32_t i = 0; i < at; i++)
					frame_passes();
				smlm_samples_reset(&place, end == 0 ? CUT : FINISH);
				SMLM_CHECK(unit, smlm_zephyr_speaker_quiet() ==
				    !i2s_model_clocks());
				rest(unit);
				SMLM_CHECK(unit, is_at_rest());
				if (end != 0)
					check_told(unit);
				SMLM_CHECK_EQ(unit, i2s_model.dropped, 0);
				memset(&place, 0xa5, sizeof(place));
				i2s_model.to = i2s_model.from;
				for (uint32_t i = 0; i < 3 * RUN; i++)
					frame_passes();
				SMLM_CHECK(unit, is_at_rest());
			}
}

/* A second sound begins as the first did, and the next holder finds its pads let go. */
static void
test_again(smlm_unit_t *unit)
{
	make_noise();
	make_plain(sound, 700);
	FOR_EACH_CHIP(chip) {
		uint32_t first;

		open_on(chip);
		play(unit, sound, 700);
		first = i2s_model.count;
		play(unit, sound, 700);
		check_heard(unit, first);
		SMLM_CHECK_EQ(unit, i2s_model.begun, 2);
		smlm_samples_configure((void *)(uintptr_t)&smlm_zephyr_speaker_port, &ready,
		    &place, NULL, NULL, FINISH);
		SMLM_CHECK(unit, pads_are(I2S_PAD_FLOATS));
	}
}

/*
 * A firmware that has failed takes everything from the hardware at once.  It never plays
 * again, so this is the last case.
 */
static void
test_failure(smlm_unit_t *unit)
{
	make_told();
	open_on(1);
	SMLM_CHECK(unit, send(&place, sound, BLOCK) && send(&place, sound + BLOCK, BLOCK));
	for (uint32_t i = 0; i < 500; i++)
		frame_passes();
	i2s_model.masked = true;
	SMLM_CHECK(unit, i2s_model_reads() && pads_are(I2S_PAD_SIGNAL));
	smlm_zephyr_i2s_stop();
	SMLM_CHECK(unit, pads_are(I2S_PAD_LOW) && !i2s_model_reads() && !i2s_model_clocks());
	for (uint32_t i = 0; i < 3 * RUN; i++)
		frame_passes();
	SMLM_CHECK(unit, pads_are(I2S_PAD_LOW) && !i2s_model_reads() && !i2s_model_clocks());
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_sound), SMLM_UNIT_CASE(test_loudest), SMLM_UNIT_CASE(test_late),
	SMLM_UNIT_CASE(test_sent_behind_a_halt), SMLM_UNIT_CASE(test_hang),
	SMLM_UNIT_CASE(test_end), SMLM_UNIT_CASE(test_again), SMLM_UNIT_CASE(test_failure),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
