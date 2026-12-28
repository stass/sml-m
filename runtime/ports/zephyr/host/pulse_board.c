/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The boards' own test of timed pulses (test_pulse_board.c) over the model of the two
 * blocks, with a part that plays the test's wave.  The recorder takes its first sample a
 * microsecond behind the pulse's edge, or with an argument that many nanoseconds.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fake_recorder.h"
#include "recorder_model.h"
#include "smlm_zephyr.h"
#include "test_pulse_pad.h"

enum { STEP_NS = 125, STEPS_OF_IT = 2, US = 1000 };	/* 62.5 ns are a step */

static struct {
	uint32_t	line, trigger;
	const smlm_test_pair_t	*pairs;
	uint32_t	count;
	bool		on;
} part;

static struct {
	uint32_t	pad;
	bool		on;
	uint32_t	at[SMLM_TEST_MOST_CHANGES];
	uint32_t	count;
} watch;

static uint32_t
steps_of(uint64_t ns)
{
	return ((uint32_t)(ns * STEPS_OF_IT / STEP_NS));
}

/* ----------------------------------------------------------------------- the part */

/*
 * The part holds a line that rests low, and has it at the wave's level from the moment of
 * the trigger's pulse on.
 */
static bool
part_pulls(uint32_t pad, uint64_t at, uint64_t *until)
{
	uint64_t edge = recorder_model.moment;

	*until = RECORDER_MODEL_NEVER;
	if (pad != SMLM_ZEPHYR_PULSE_LINE || recorder_model_let_go(pad))
		return (false);
	if (!part.on || at < edge) {
		*until = at < edge ? edge : RECORDER_MODEL_NEVER;
		return (true);
	}
	for (uint32_t i = 0; i < 2 * part.count; i++) {
		edge += (uint64_t)(i % 2 == 0 ? part.pairs[i / 2].low :
		    part.pairs[i / 2].high) * US;
		if (at < edge) {
			*until = edge;
			return (i % 2 == 0);
		}
	}
	return (true);
}

static void
take(uint64_t at)
{
	if (watch.count < SMLM_TEST_MOST_CHANGES)
		watch.at[watch.count] = steps_of(at);
	watch.count++;
}

/* The trigger's rise begins the wave, whose changes are all known from there on. */
static void
pad_moves(uint32_t pad, bool high, uint64_t at)
{
	uint64_t edge = at;

	if (watch.on && watch.pad == pad)
		take(at);
	if (!part.on || pad != part.trigger || !high || watch.pad != part.line)
		return;
	for (uint32_t i = 0; i < 2 * part.count; i++) {
		edge += (uint64_t)(i % 2 == 0 ? part.pairs[i / 2].low :
		    part.pairs[i / 2].high) * US;
		take(edge);
	}
}

/* -------------------------------------------------------------------- the chip's side */

void
smlm_test_pulse_ready(void)
{
}

void
smlm_test_watch_begin(uint32_t pad)
{
	watch.pad = pad;
	watch.count = 0;
	watch.on = true;
}

uint32_t
smlm_test_watch_end(const uint32_t **at)
{
	watch.on = false;
	*at = watch.at;
	return (watch.count);
}

void
smlm_test_rest_low(uint32_t pad)
{
	nrf_gpio_pin_clear(pad);
}

bool
smlm_test_pad_high(uint32_t pad)
{
	return (recorder_model_level(pad, recorder_model.now));
}

void
smlm_test_wave_on(uint32_t pad, uint32_t trigger, const smlm_test_pair_t *pairs,
    uint32_t count)
{
	part.line = pad;
	part.trigger = trigger;
	part.pairs = pairs;
	part.count = count;
	part.on = true;
}

uint32_t
smlm_test_wave_began(void)
{
	return (steps_of(recorder_model.moment));
}

void
smlm_test_wave_off(void)
{
	part.on = false;
}

bool
smlm_test_radio_on(void)
{
	return (false);
}

smlm_test_radio_t
smlm_test_radio_now(void)
{
	return ((smlm_test_radio_t){ 0 });
}

uint32_t
smlm_test_radio_sent(void)
{
	return (0);
}

/* ---------------------------------------------------------------------- the port */

/* Each look at the clock takes a tick, and what is due comes with it. */
uint64_t
smlm_zephyr_now(void)
{
	recorder_model_pass_to(recorder_model.now + 1000000000 / smlm_zephyr_tick_hz + 1);
	return (recorder_model.now * smlm_zephyr_tick_hz / 1000000000);
}

void
smlm_zephyr_idle_until(uint64_t wake)
{
	(void)wake;
	if (recorder_model.ends != RECORDER_MODEL_NEVER &&
	    recorder_model.ends > recorder_model.now)
		recorder_model_pass_to(recorder_model.ends);
}

void
smlm_zephyr_put(char byte)
{
	static char said[256];
	static size_t count;

	putchar(byte);
	said[count++] = byte;
	if (byte != '\n' && count < sizeof(said) - 1)
		return;
	said[count] = '\0';
	count = 0;
	if (strstr(said, "pulses: PASSED") != NULL)
		exit(EXIT_SUCCESS);
	if (strstr(said, "pulses: FAILED") != NULL)
		exit(EXIT_FAILURE);
}

int
main(int argc, char *argv[])
{
	recorder_model_reset();
	recorder_model.phase = argc > 1 ? (int32_t)strtol(argv[1], NULL, 10) : US;
	recorder_model.pulls = part_pulls;
	recorder_model.moves = pad_moves;
	smlm_zephyr_main();
	return (EXIT_FAILURE);
}
