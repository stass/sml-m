/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a pad does through a reset, on a board with nothing wired to it: two firmwares,
 * one behind the other.  The first, one build for each case, has the pad high by a wave
 * that is high throughout, and ends:
 *
 * held           by the reset that the runner asks for;
 * held_hang      by the watchdog, which it feeds no more;
 * isolated_hang  by the watchdog too, with the pad isolated from its registers before:
 *                whatever such a pad was, it keeps.
 *
 * The second, with no case, reads the pad by the converter in its start, before the pads'
 * blocks are reset and any pad is written (SMLM_RP2_LOOK_AT_PADS), and says what it read and
 * which case it came behind.  A low reading says that the pad was not high then, but not
 * since when it has been low.  A look with no answer of the converter, which reads as 0, is
 * refused: a pad driven low reads some counts.  It then reads the pad at each level of its
 * own, for the look to be compared with.
 */

#include <stdint.h>

#include "hardware/resets.h"
#include "hardware/structs/adc.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/watchdog.h"

#include "analog.h"
#include "board.h"
#include "port_test.h"
#include "rp2.h"

#define	CASE	"board_pad_left"

/* The pad is an output of a wave and the converter's first input. */
enum { INPUT = 0, PAD = SMLM_CHIP_FIRST_ANALOG + INPUT };

/* Counts of 4,095 for a level of the pad's own, by its output or its pull-down. */
enum { LOW_MOST = 250, HIGH_LEAST = 3845 };

/*
 * A scratch register of the watchdog, which neither its reset nor the boot ROM writes: the
 * first firmware's case for the second, beside a word that no other firmware leaves there.
 */
enum { LEFT_BY = 0x70616400 };
#define	NOTE	(watchdog_hw->scratch[0])

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail(CASE, what, value));
}

static void
settle(void)
{
	const uint64_t from = smlm_rp2_now_us();

	while (smlm_rp2_now_us() < from + 1000)
		continue;
}

/* No device interrupts here. */
void
smlm_port_test_device_irq(void)
{
}

#ifdef SMLM_RP2_PAD_CASE

static_assert(SMLM_RP2_PAD_CASE >= 1 && SMLM_RP2_PAD_CASE <= 3, "the three cases");
enum { HELD = 1, HELD_HANG = 2, ISOLATED_HANG = 3 };

static smlm_rp2_output_t output;

/* Out of line, so that one function makes the call through the table. */
[[gnu::noinline]] static uint64_t
set_wave(uint32_t period, uint32_t high)
{
	return (smlm_pwm_calls[SMLM_KINDS_OPERATION_Pwm_output_set](
	    &output, period, high, 0));
}

/* The pad as an output of waves by the board's table, high for all of each millisecond. */
static bool
wave_high(void)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const device = &smlm_board.devices[i];

		if (device->kind != &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output] ||
		    smlm_number_of(device->state) != PAD)
			continue;
		smlm_pwm_configure(device->state, NULL, &output, NULL, NULL,
		    SMLM_KINDS_END_Pwm_output_release);
		return ((uint32_t)set_wave(1000000, 1000000) == 0);
	}
	return (false);
}

bool
smlm_port_test_run(void)
{
	uint32_t level;

	NOTE = 0;
	if (!wave_high())
		return (fail("no wave", PAD));
	adc_hw->cs = ADC_CS_EN_BITS;
	settle();
	if (SMLM_RP2_PAD_CASE == ISOLATED_HANG) {
		hw_set_bits(&pads_bank0_hw->io[PAD], PADS_BANK0_GPIO0_ISO_BITS);
		settle();
	}
	level = smlm_analog_count(INPUT, SMLM_ANALOG_PART);
	smlm_port_test_value(CASE, "the pad before the reset", level);
	if (level < HIGH_LEAST)
		return (fail("the wave is not high", level));
	NOTE = LEFT_BY | SMLM_RP2_PAD_CASE;
	if (SMLM_RP2_PAD_CASE == HELD)
		return (smlm_port_test_report(CASE, true));
	smlm_port_test_say("hangs from here on");
	for (uint32_t i = 0; i < 200; i++)
		settle();
	for (;;)
		;
}

#else

/* What the start found: the first reading, and the least and the most of them all. */
enum { READINGS = 64 };
static uint32_t first, least = UINT32_MAX, most;

/* The start calls it once its clocks run, with the blocks as the reset left them. */
void
smlm_rp2_look_at_pads(void)
{
	reset_block(RESETS_RESET_ADC_BITS);
	unreset_block_wait(RESETS_RESET_ADC_BITS);
	adc_hw->cs = ADC_CS_EN_BITS;
	while ((adc_hw->cs & ADC_CS_READY_BITS) == 0)
		continue;
	for (uint32_t i = 0; i < READINGS; i++) {
		const uint32_t count = smlm_analog_count(INPUT, SMLM_ANALOG_PART);

		if (i == 0)
			first = count;
		if (count < least)
			least = count;
		if (count > most)
			most = count;
	}
}

static uint32_t
level_of(const char *what, bool driven, bool high)
{
	uint32_t count;

	sio_hw->gpio_clr = 1u << PAD;
	if (high)
		sio_hw->gpio_set = 1u << PAD;
	if (driven)
		sio_hw->gpio_oe_set = 1u << PAD;
	settle();
	count = smlm_analog_count(INPUT, SMLM_ANALOG_PART);
	smlm_port_test_value(CASE, what, count);
	return (count);
}

bool
smlm_port_test_run(void)
{
	const uint32_t note = NOTE;
	uint32_t pulled, low, high;

	NOTE = 0;
	smlm_port_test_value(CASE, "behind", note);
	smlm_port_test_value(CASE, "the pad, first", first);
	smlm_port_test_value(CASE, "the pad, least", least);
	smlm_port_test_value(CASE, "the pad, most", most);
	adc_hw->cs = ADC_CS_EN_BITS;
	pulled = level_of("pulled low", false, false);
	low = level_of("driven low", true, false);
	high = level_of("driven high", true, true);
	if (pulled > LOW_MOST || low > LOW_MOST || high < HIGH_LEAST)
		return (fail("the converter does not follow the pad", high));
	if ((note & 0xffffff00u) != LEFT_BY)
		return (fail("behind no firmware that held the pad", note));
	if (least == 0)
		return (fail("the look has no reading", most));
	return (smlm_port_test_report(CASE, most <= LOW_MOST ||
	    fail("the pad was high", most)));
}
#endif
