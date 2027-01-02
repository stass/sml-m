/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The analog inputs of an nRF52, over the registers of its converter: input n is the
 * chip's analog input n.
 *
 * Nothing of the converter is held between two reads.  A read prepares the one channel
 * that it uses, converts once and turns the converter off, so an input can be held against
 * either of two voltages, the supply and the chip's own.
 *
 * The converter tells of each step by an event, which stays until it is cleared.  A read
 * looks for them a number of times and no more, all of them together, so a converter that
 * stands still holds the thread for a while and not for good.  What keeps the thread away
 * meanwhile takes none of the looks.
 */

#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <hal/nrf_saadc.h>

#include "board.h"
#include "smlm_zephyr.h"

#define	CONVERTER	DT_NODELABEL(adc)
/* A driver of Zephyr's for it would take it too. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(CONVERTER, reserved),
    "the converter is reserved in the devicetree");

static NRF_SAADC_Type *const converter = (NRF_SAADC_Type *)DT_REG_ADDR(CONVERTER);

/*
 * The looks of one read.  A look takes the processor 5 clocks at least, and a conversion
 * 10 microseconds and some, which are 900 of its clocks: so these are five times what a
 * read needs at least.  The stop has looks of its own, since a converter that has used up
 * the others may be in the middle of something.
 */
enum { LOOKS = 1000, STOP_LOOKS = 100 };

/* Where the converter writes, which an overdue one may do behind the read. */
static volatile nrf_saadc_value_t result;

/*
 * A gain of a quarter makes a quarter of the supply the supply itself, and one of a sixth
 * the chip's 0.6 V the full scale of 3.6 V.
 */
BUILD_ASSERT(SMLM_ZEPHYR_ANALOG_FULL_MV == 3600 && SMLM_ZEPHYR_ANALOG_BITS == 12,
    "the scale of volts and the resolution that are set");

static void
prepare(uint32_t input, bool in_volts)
{
	const nrf_saadc_channel_config_t channel = {
		.resistor_p = NRF_SAADC_RESISTOR_DISABLED,
		.resistor_n = NRF_SAADC_RESISTOR_DISABLED,
		.gain = in_volts ? NRF_SAADC_GAIN1_6 : NRF_SAADC_GAIN1_4,
		.reference = in_volts ? NRF_SAADC_REFERENCE_INTERNAL :
		    NRF_SAADC_REFERENCE_VDD4,
		.acq_time = NRF_SAADC_ACQTIME_10US,
		.mode = NRF_SAADC_MODE_SINGLE_ENDED,
		.burst = NRF_SAADC_BURST_DISABLED };

	nrf_saadc_resolution_set(converter, NRF_SAADC_RESOLUTION_12BIT);
	nrf_saadc_oversample_set(converter, NRF_SAADC_OVERSAMPLE_DISABLED);
	nrf_saadc_continuous_mode_disable(converter);
	nrf_saadc_channel_init(converter, 0, &channel);
	nrf_saadc_channel_input_set(converter, 0,
	    (nrf_saadc_input_t)(NRF_SAADC_INPUT_AIN0 + input),
	    NRF_SAADC_INPUT_DISABLED);
	nrf_saadc_buffer_init(converter, (nrf_saadc_value_t *)(uintptr_t)&result, 1);
}

/* Asks for a step and waits for its event; false where the looks are over. */
static bool
is_done(nrf_saadc_task_t task, nrf_saadc_event_t event, uint32_t *looks)
{
	nrf_saadc_event_clear(converter, event);
	nrf_saadc_task_trigger(converter, task);
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD
	while (!nrf_saadc_event_check(converter, event))
		continue;
#endif
	while (*looks > 0) {
		(*looks)--;
		if (nrf_saadc_event_check(converter, event))
			return (true);
	}
	return (false);
}

/* An input at ground can read a little below nothing. */
uint32_t
smlm_zephyr_analog_count(uint32_t input, bool in_volts)
{
	uint32_t looks = LOOKS, stop_looks = STOP_LOOKS;
	nrf_saadc_value_t count;
	bool is_measured;

#ifdef SMLM_ZEPHYR_SEED_ONE_REFERENCE
	in_volts = false;
#endif
	prepare(input, in_volts);
	nrf_saadc_enable(converter);
	is_measured = is_done(NRF_SAADC_TASK_START, NRF_SAADC_EVENT_STARTED, &looks) &&
	    is_done(NRF_SAADC_TASK_SAMPLE, NRF_SAADC_EVENT_END, &looks);
	(void)is_done(NRF_SAADC_TASK_STOP, NRF_SAADC_EVENT_STOPPED, &stop_looks);
	nrf_saadc_disable(converter);
	count = result;
	return (is_measured && count > 0 ? (uint32_t)count : 0);
}
