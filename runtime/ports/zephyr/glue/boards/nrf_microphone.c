/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a board with an nRF52, over the registers of its converter.
 *
 * The converter takes samples by a timer of its own, eight to a level, and writes their
 * mean.  At the end of a run a wire inside the chip starts it on the run that it was handed
 * last, so no level is missing between two runs, however late the handler is.  The handler
 * hands it the run that it has just had read, for the time behind the one that is filled now.
 *
 * So a handler that comes before the next run is full is in time, and one that does not
 * finds the converter in a run that it had filled already.  It knows by the last level of
 * that run, in which it leaves a mark before the converter gets the run: a level that no
 * conversion has.  Once the handler has handed a run on and the mark still stands, the run
 * was handed on in time.
 *
 * Each step that is waited for here takes the chip less than a conversion, and a wait has
 * an end where the chip stands still.
 */

#include <hal/nrf_gpio.h>
#include <hal/nrf_saadc.h>
#include <helpers/nrfx_gppi.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "smlm_zephyr.h"

#define	CONVERTER	DT_NODELABEL(adc)
/* A driver of Zephyr's for it would take it too. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(CONVERTER, reserved),
    "the converter is reserved in the devicetree");
BUILD_ASSERT(DT_IRQ(CONVERTER, priority) == DT_IRQ(DT_NODELABEL(gpiote), priority),
    "a handler that codes speech has the lowest rank that another one has");
#ifdef CONFIG_BT_CTLR_ULL_LOW_PRIO
BUILD_ASSERT(DT_IRQ(CONVERTER, priority) > CONFIG_BT_CTLR_ULL_LOW_PRIO,
    "a handler that codes speech lets the radio's in");
#endif

static NRF_SAADC_Type *const converter = (NRF_SAADC_Type *)DT_REG_ADDR(CONVERTER);

/*
 * The converter's timer counts at 16 MHz.  A conversion is 5 microseconds at the most, 320
 * of the processor's clocks, of which a look takes 5 at least: so these are three times
 * what the end of one needs.
 */
enum { TIMER_HZ = 16000000, SAMPLES_TO_A_LEVEL = 8, LOOKS = 200, MARK = INT16_MIN };

BUILD_ASSERT(SMLM_ZEPHYR_MICROPHONE_BITS == 14, "the resolution that is set");

/* What the converter fills, from a start to a stop; no run at any other time. */
static struct {
	int16_t		*runs[2];
	uint32_t	 count;
	uint32_t	 filling;	/* the run that the next report is of */
} microphone;

/* From the end of a run to the start of the next. */
static nrfx_gppi_handle_t	wire;

/* Looks for an event, which it clears, until it is there; false where the looks are over. */
static bool
has_come(nrf_saadc_event_t event)
{
	for (uint32_t looks = 0; looks < LOOKS; looks++)
		if (nrf_saadc_event_check(converter, event)) {
			nrf_saadc_event_clear(converter, event);
			return (true);
		}
	return (false);
}

static volatile int16_t *
last_of(uint32_t run)
{
	return (&microphone.runs[run][microphone.count - 1]);
}

/* Hands the converter the run that it fills behind the one that it fills now. */
static void
hand(uint32_t run)
{
	*last_of(run) = MARK;
	nrf_saadc_buffer_init(converter, microphone.runs[run], microphone.count);
}

/* The converter, which is off, begins with the first run. */
static void
begin(void)
{
	nrf_saadc_enable(converter);
	hand(0);
	nrf_saadc_task_trigger(converter, NRF_SAADC_TASK_START);
	(void)has_come(NRF_SAADC_EVENT_STARTED);
	/* No run has an end yet, so this one is a stop's, whenever the chip told of it. */
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_END);
	hand(1);
	microphone.filling = 0;
	nrfx_gppi_conn_enable(wire);
	nrf_saadc_task_trigger(converter, NRF_SAADC_TASK_SAMPLE);
}

/*
 * A stop is the end of a run too, for which the wire is cut before.  The converter is turned
 * off once it has stopped, so an event of an earlier stop must not pass for this one's.
 */
static void
halt(void)
{
	nrfx_gppi_conn_disable(wire);
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_STOPPED);
	nrf_saadc_task_trigger(converter, NRF_SAADC_TASK_STOP);
	(void)has_come(NRF_SAADC_EVENT_STOPPED);
	nrf_saadc_disable(converter);
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_STARTED);
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_END);
}

static void
converter_handler(const void *which)
{
	const uint32_t full = microphone.filling;
	bool is_in_time;

	ARG_UNUSED(which);
	if (microphone.runs[0] == NULL || !nrf_saadc_event_check(converter, NRF_SAADC_EVENT_END))
		return;
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_END);
	smlm_zephyr_microphone_full(full);
	if (microphone.runs[0] == NULL)
		return;
	is_in_time = has_come(NRF_SAADC_EVENT_STARTED);
#ifdef SMLM_ZEPHYR_SEED_LATE_UNSEEN
	*last_of(1 - full) = MARK;
#endif
	hand(full);
	if (is_in_time && *last_of(1 - full) == MARK) {
		microphone.filling = 1 - full;
		return;
	}
	smlm_zephyr_microphone_missed();
	if (microphone.runs[0] == NULL)
		return;
	halt();
	begin();
}

static void
feed(bool on)
{
	nrf_gpio_pin_write(SMLM_ZEPHYR_MICROPHONE_SUPPLY, on ? 1 : 0);
}

void
smlm_zephyr_microphone_start(int16_t *first, int16_t *second, uint32_t count, uint32_t rate)
{
	const nrf_saadc_channel_config_t channel = {
		.resistor_p = NRF_SAADC_RESISTOR_DISABLED,
		.resistor_n = NRF_SAADC_RESISTOR_DISABLED,
		.gain = NRF_SAADC_GAIN4,
		.reference = NRF_SAADC_REFERENCE_VDD4,
		.acq_time = NRF_SAADC_ACQTIME_3US,
		.mode = NRF_SAADC_MODE_SINGLE_ENDED,
		.burst = NRF_SAADC_BURST_DISABLED };

	microphone.runs[0] = first;
	microphone.runs[1] = second;
	microphone.count = count;
	nrf_saadc_resolution_set(converter, NRF_SAADC_RESOLUTION_14BIT);
	nrf_saadc_oversample_set(converter, NRF_SAADC_OVERSAMPLE_8X);
	nrf_saadc_continuous_mode_enable(converter,
	    (uint16_t)(TIMER_HZ / (SAMPLES_TO_A_LEVEL * rate)));
	nrf_saadc_channel_init(converter, 0, &channel);
	nrf_saadc_channel_input_set(converter, 0,
	    (nrf_saadc_input_t)(NRF_SAADC_INPUT_AIN0 + SMLM_ZEPHYR_MICROPHONE_INPUT),
	    NRF_SAADC_INPUT_DISABLED);
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_STARTED);
	nrf_saadc_event_clear(converter, NRF_SAADC_EVENT_END);
	nrf_saadc_int_enable(converter, NRF_SAADC_INT_END);
	feed(true);
	begin();
}

void
smlm_zephyr_microphone_stop(void)
{
	nrf_saadc_int_disable(converter, NRF_SAADC_INT_END);
	halt();
#ifndef SMLM_ZEPHYR_SEED_LEFT_FED
	/* Left out by a seeded fault: a microphone whose light stays on. */
	feed(false);
#endif
	microphone.runs[0] = NULL;
}

/*
 * An engine's end rests the microphone by its reset.  Where a host left that out, it is at
 * work still.
 */
void
smlm_zephyr_microphone_open(void)
{
	if (microphone.runs[0] != NULL)
		smlm_zephyr_microphone_stop();
	nrf_gpio_cfg_default(SMLM_ZEPHYR_ANALOG_PAD_OF(SMLM_ZEPHYR_MICROPHONE_INPUT));
	feed(false);
	nrf_gpio_cfg(SMLM_ZEPHYR_MICROPHONE_SUPPLY, NRF_GPIO_PIN_DIR_OUTPUT,
	    NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_H0H1,
	    NRF_GPIO_PIN_NOSENSE);
}

uint32_t
smlm_zephyr_microphone_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_microphone_unlock(uint32_t before)
{
	irq_unlock(before);
}

static int
microphone_ready(void)
{
	if (nrfx_gppi_conn_alloc(nrf_saadc_event_address_get(converter, NRF_SAADC_EVENT_END),
	    nrf_saadc_task_address_get(converter, NRF_SAADC_TASK_START), &wire) != 0)
		k_panic();
	IRQ_CONNECT(DT_IRQN(CONVERTER), DT_IRQ(CONVERTER, priority), converter_handler, NULL, 0);
	irq_enable(DT_IRQN(CONVERTER));
	return (0);
}

SYS_INIT(microphone_ready, APPLICATION, 0);
