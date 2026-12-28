/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's side of the test of timed pulses (test_pulse_pad.h).  The firmware holds
 * no driver of this SPI controller, of this PWM unit or of these timers, so the test has
 * them whole.
 *
 * One timer runs, and takes the time of each change of the watched pad; one counts the
 * changes; and one counts how often the radio goes to send.
 */

#include <hal/nrf_egu.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_gpiote.h>
#include <hal/nrf_pwm.h>
#include <hal/nrf_radio.h>
#include <hal/nrf_spim.h>
#include <hal/nrf_timer.h>
#ifdef CONFIG_SOC_SERIES_NRF54L
#include <hal/nrf_dppi.h>
#include <hal/nrf_ppib.h>
#include <nrf_sys_event.h>
#else
#include <hal/nrf_ppi.h>
#endif
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/kernel.h>

#include "test_pulse_pad.h"

#ifdef CONFIG_SOC_SERIES_NRF54L
#define	TIMES		NRF_TIMER20
#define	CHANGES		NRF_TIMER21
#define	SENDINGS	NRF_TIMER22
#define	EDGES		NRF_GPIOTE20
#define	WAVE		NRF_PWM22
#define	SAMPLER		NRF_SPIM22
#define	EDGE_EGU	NRF_EGU20
#define	EDGE_IRQ	EGU20_IRQn
#else
#define	TIMES		NRF_TIMER3
#define	CHANGES		NRF_TIMER4
#define	SENDINGS	NRF_TIMER2
#define	EDGES		NRF_GPIOTE
#define	WAVE		NRF_PWM3
#define	SAMPLER		NRF_SPIM2
#define	EDGE_EGU	NRF_EGU0
#define	EDGE_IRQ	SWI0_EGU0_IRQn
#endif

/* The last channel, which Zephyr's driver of the pins would take last. */
#define	EDGE_CHANNEL	7
#define	EDGE_EVENT	NRF_GPIOTE_EVENT_IN_7

/* The places of the running timer. */
enum {
	LAST = NRF_TIMER_CC_CHANNEL0,		/* the change before now */
	NOW = NRF_TIMER_CC_CHANNEL1,
	HANDLER = NRF_TIMER_CC_CHANNEL2,	/* now, for the handler alone */
};

/* The channels of the PPI, or of the DPPI, that the radio's controller leaves. */
#ifdef CONFIG_SOC_SERIES_NRF54L
enum { ON_CHANGE = 11, ON_SENDING = 13, RADIO_SENDING = 20, BRIDGE = 15 };
#else
enum { ON_CHANGE = 0, ON_INTERRUPT = 17, ON_SENDING = 18 };
#endif

static struct {
	uint32_t	*at;
	uint32_t	room;
	uint32_t	interrupts;
	uint32_t	longest;
} captures;

static struct onoff_client crystal;

/* ------------------------------------------------------------- the changes of a pad */

static uint32_t
time_in(nrf_timer_cc_channel_t place)
{
	nrf_timer_task_trigger(TIMES, nrf_timer_capture_task_get(place));
	return (nrf_timer_cc_get(TIMES, place));
}

ISR_DIRECT_DECLARE(change_handler)
{
	const uint32_t began = time_in(HANDLER);
	const uint32_t at = nrf_timer_cc_get(TIMES, LAST);

	nrf_egu_event_clear(EDGE_EGU, NRF_EGU_EVENT_TRIGGERED0);
	if (captures.interrupts < captures.room)
		captures.at[captures.interrupts] = at;
	captures.interrupts++;
	captures.longest = MAX(captures.longest, time_in(HANDLER) - began);
	return (0);
}

#ifdef CONFIG_SOC_SERIES_NRF54L
static void
join_events(void)
{
	nrf_gpiote_publish_set(EDGES, EDGE_EVENT, ON_CHANGE);
	nrf_timer_subscribe_set(TIMES, nrf_timer_capture_task_get(LAST), ON_CHANGE);
	nrf_timer_subscribe_set(CHANGES, NRF_TIMER_TASK_COUNT, ON_CHANGE);
	nrf_egu_subscribe_set(EDGE_EGU, NRF_EGU_TASK_TRIGGER0, ON_CHANGE);
	/* The radio's events are in its own domain, and a bridge brings one over. */
	nrf_radio_publish_set(NRF_RADIO, NRF_RADIO_EVENT_TXREADY, RADIO_SENDING);
	nrf_ppib_subscribe_set(NRF_PPIB11, nrf_ppib_send_task_get(BRIDGE), RADIO_SENDING);
	nrf_ppib_publish_set(NRF_PPIB21, nrf_ppib_receive_event_get(BRIDGE), ON_SENDING);
	nrf_timer_subscribe_set(SENDINGS, NRF_TIMER_TASK_COUNT, ON_SENDING);
	nrf_dppi_channels_enable(NRF_DPPIC10, BIT(RADIO_SENDING));
	nrf_dppi_channels_enable(NRF_DPPIC20, BIT(ON_CHANGE) | BIT(ON_SENDING));
}
#else
static void
join(uint32_t channel, uint32_t event, uint32_t task, uint32_t second)
{
	nrf_ppi_channel_and_fork_endpoint_setup(NRF_PPI, (nrf_ppi_channel_t)channel,
	    event, task, second);
	nrf_ppi_channel_enable(NRF_PPI, (nrf_ppi_channel_t)channel);
}

static void
join_events(void)
{
	const uint32_t edge = nrf_gpiote_event_address_get(EDGES, EDGE_EVENT);

	join(ON_CHANGE, edge, nrf_timer_task_address_get(TIMES,
	    nrf_timer_capture_task_get(LAST)),
	    nrf_timer_task_address_get(CHANGES, NRF_TIMER_TASK_COUNT));
	join(ON_INTERRUPT, edge,
	    nrf_egu_task_address_get(EDGE_EGU, NRF_EGU_TASK_TRIGGER0), 0);
	join(ON_SENDING, nrf_radio_event_address_get(NRF_RADIO, NRF_RADIO_EVENT_TXREADY),
	    nrf_timer_task_address_get(SENDINGS, NRF_TIMER_TASK_COUNT), 0);
}
#endif

static void
start_timer(NRF_TIMER_Type *timer, nrf_timer_mode_t mode)
{
	nrf_timer_mode_set(timer, mode);
	nrf_timer_bit_width_set(timer, NRF_TIMER_BIT_WIDTH_32);
	nrf_timer_prescaler_set(timer, 0);
	nrf_timer_task_trigger(timer, NRF_TIMER_TASK_CLEAR);
	nrf_timer_task_trigger(timer, NRF_TIMER_TASK_START);
}

void
smlm_test_pulse_ready(void)
{
	const struct device *clock = DEVICE_DT_GET_ONE(COND_CODE_1(
	    NRF_CLOCK_HAS_HFCLK, (nordic_nrf_clock_hfclk), (nordic_nrf_clock_xo)));

	enum { CRYSTAL_MS = 10 };	/* more than any start takes */
	int result;

	sys_notify_init_spinwait(&crystal.notify);
	if (nrf_clock_control_request(clock, NULL, &crystal) < 0)
		k_panic();
	k_sleep(K_MSEC(CRYSTAL_MS));
	if (sys_notify_fetch_result(&crystal.notify, &result) != 0 || result < 0)
		k_panic();
#ifdef CONFIG_SOC_SERIES_NRF54L
	(void)nrf_sys_event_request_global_constlat();
#endif
	start_timer(TIMES, NRF_TIMER_MODE_TIMER);
	start_timer(CHANGES, NRF_TIMER_MODE_COUNTER);
	start_timer(SENDINGS, NRF_TIMER_MODE_COUNTER);
	join_events();
	IRQ_DIRECT_CONNECT(EDGE_IRQ, 0, change_handler, 0);
}

uint32_t
smlm_test_steps(void)
{
	return (time_in(NOW));
}

uint32_t
smlm_test_mask(void)
{
	return (irq_lock());
}

void
smlm_test_unmask(uint32_t before)
{
	irq_unlock(before);
}

void
smlm_test_open_pad(uint32_t pad)
{
	nrf_gpio_pin_set(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_S0D1, NRF_GPIO_PIN_NOSENSE);
}

void
smlm_test_driven_pad(uint32_t pad)
{
	nrf_gpio_pin_clear(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLDOWN, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

void
smlm_test_pull(uint32_t pad, bool low)
{
	nrf_gpio_pin_write(pad, low ? 0 : 1);
}

bool
smlm_test_pad_high(uint32_t pad)
{
	return (nrf_gpio_pin_read(pad) != 0);
}

static uint32_t
count_of(NRF_TIMER_Type *counter)
{
	nrf_timer_task_trigger(counter, nrf_timer_capture_task_get(LAST));
	return (nrf_timer_cc_get(counter, LAST));
}

/* The enabling of a channel can be an event itself, which is none of the pad's. */
void
smlm_test_watch_begin(uint32_t pad)
{
	nrf_gpiote_event_configure(EDGES, EDGE_CHANNEL, pad, NRF_GPIOTE_POLARITY_TOGGLE);
	nrf_gpiote_event_enable(EDGES, EDGE_CHANNEL);
	k_busy_wait(5);
	nrf_timer_task_trigger(CHANGES, NRF_TIMER_TASK_CLEAR);
}

uint32_t
smlm_test_watch_changes(void)
{
	return (count_of(CHANGES));
}

void
smlm_test_watch_end(void)
{
	nrf_gpiote_event_disable(EDGES, EDGE_CHANNEL);
	nrf_gpiote_te_default(EDGES, EDGE_CHANNEL);
}

/*
 * The handler's own priority is a number of the chip's, where 0 is above all that
 * Zephyr gives and masks, and 5 is behind the radio and the console.
 */
void
smlm_test_captures_begin(uint32_t pad, uint32_t *at, uint32_t room, bool above)
{
	captures.at = at;
	captures.room = room;
	captures.interrupts = 0;
	captures.longest = 0;
	smlm_test_watch_begin(pad);
	nrf_egu_event_clear(EDGE_EGU, NRF_EGU_EVENT_TRIGGERED0);
	nrf_egu_int_enable(EDGE_EGU, NRF_EGU_INT_TRIGGERED0);
	NVIC_ClearPendingIRQ(EDGE_IRQ);
	NVIC_SetPriority(EDGE_IRQ, above ? 0 : 5);
	irq_enable(EDGE_IRQ);
}

smlm_test_captures_t
smlm_test_captures_end(void)
{
	irq_disable(EDGE_IRQ);
	nrf_egu_int_disable(EDGE_EGU, NRF_EGU_INT_TRIGGERED0);
	smlm_test_watch_end();
	return ((smlm_test_captures_t){ .interrupts = captures.interrupts,
	    .longest = captures.longest });
}

/* ------------------------------------------------------------------- the sampler */

static uint32_t
pin_of(uint32_t pad)
{
	return (pad == SMLM_TEST_NO_PAD ? NRF_SPIM_PIN_NOT_CONNECTED : pad);
}

/*
 * A bit goes out at the clock's first edge and is taken at its second, so half a period
 * behind the change that the first one made.
 */
void
smlm_test_sampler_on(const smlm_test_sampler_t *sampler)
{
	if (sampler->clock != SMLM_TEST_NO_PAD) {
		nrf_gpio_pin_clear(sampler->clock);
		nrf_gpio_cfg(sampler->clock, NRF_GPIO_PIN_DIR_OUTPUT,
		    NRF_GPIO_PIN_INPUT_CONNECT, NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1,
		    NRF_GPIO_PIN_NOSENSE);
	}
	nrf_spim_disable(SAMPLER);
	nrf_spim_pins_set(SAMPLER, pin_of(sampler->clock), pin_of(sampler->out),
	    pin_of(sampler->in));
#if NRF_SPIM_HAS_FREQUENCY
	/* The divisors are the powers of two, and the register's value one bit. */
	nrf_spim_frequency_set(SAMPLER,
	    (nrf_spim_frequency_t)(1u << 31 >> (__builtin_ctz(sampler->divisor) - 1)));
#else
	nrf_spim_prescaler_set(SAMPLER, sampler->divisor);
#endif
	nrf_spim_configure(SAMPLER, NRF_SPIM_MODE_1, NRF_SPIM_BIT_ORDER_MSB_FIRST);
	nrf_spim_tx_buffer_set(SAMPLER, (const uint8_t *)sampler->samples, sampler->bytes);
	nrf_spim_rx_buffer_set(SAMPLER, (uint8_t *)sampler->samples, sampler->bytes);
	nrf_spim_event_clear(SAMPLER, NRF_SPIM_EVENT_END);
	nrf_spim_enable(SAMPLER);
}

void
smlm_test_sampler_start(void)
{
	nrf_spim_task_trigger(SAMPLER, NRF_SPIM_TASK_START);
}

/* A controller takes some 8 microseconds from its start to the first sample. */
void
smlm_test_sampler_lead(void)
{
	enum { LEAD_US = 16 };
	const uint32_t began = time_in(NOW);

	smlm_test_sampler_start();
	while (time_in(NOW) - began < LEAD_US * SMLM_TEST_STEPS)
		;
}

bool
smlm_test_sampler_done(void)
{
	return (nrf_spim_event_check(SAMPLER, NRF_SPIM_EVENT_END));
}

/* A turn that did not end is stopped first, for no longer than a byte and a margin. */
void
smlm_test_sampler_off(void)
{
	enum { STOP_US = 100 };

	nrf_spim_shorts_disable(SAMPLER, NRF_SPIM_SHORT_END_START_MASK);
	if (!smlm_test_sampler_done()) {
		nrf_spim_event_clear(SAMPLER, NRF_SPIM_EVENT_STOPPED);
		nrf_spim_task_trigger(SAMPLER, NRF_SPIM_TASK_STOP);
		for (uint32_t us = 0; us < STOP_US &&
		    !nrf_spim_event_check(SAMPLER, NRF_SPIM_EVENT_STOPPED); us++)
			k_busy_wait(1);
	}
	nrf_spim_disable(SAMPLER);
}

/* Waits for the turn's end.  Answers whether it came, and its time. */
static bool
take_end(uint32_t *at)
{
	enum { BOUND_US = 100000 };
	const uint32_t began = time_in(NOW);

	while (!smlm_test_sampler_done())
		if (time_in(NOW) - began > BOUND_US * SMLM_TEST_STEPS)
			return (false);
	*at = time_in(NOW);
	nrf_spim_event_clear(SAMPLER, NRF_SPIM_EVENT_END);
	return (true);
}

uint32_t
smlm_test_sampler_chain(const smlm_test_sampler_t *sampler, uint32_t turns)
{
	uint32_t began, ended = 0;
	bool all;

	smlm_test_sampler_on(sampler);
	nrf_spim_shorts_enable(SAMPLER, NRF_SPIM_SHORT_END_START_MASK);
	smlm_test_sampler_start();
	all = take_end(&began);
	for (uint32_t i = 0; all && i < turns; i++)
		all = take_end(&ended);
	smlm_test_sampler_off();
	return (all ? ended - began : 0);
}

/* ---------------------------------------------------------------------- the wave */

/*
 * Below the first count of a period the pad is at one level, and at the other to its end.
 * The unit stops behind the last period, and its pad is then at the level that the program
 * gave it.
 */
static void
wave_on(uint32_t pad, const nrf_pwm_values_wave_form_t *periods, uint32_t count,
    nrf_pwm_clk_t clock)
{
	const nrf_pwm_sequence_t sequence = {
		.values.p_wave_form = periods,
		.length = (uint16_t)(count * NRF_PWM_VALUES_LENGTH(periods[0])),
	};
	const uint32_t pads[NRF_PWM_CHANNEL_COUNT] = { pad, NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED };

	nrf_pwm_disable(WAVE);
	nrf_pwm_pins_set(WAVE, pads);
	nrf_pwm_configure(WAVE, clock, NRF_PWM_MODE_UP, 100);
	nrf_pwm_decoder_set(WAVE, NRF_PWM_LOAD_WAVE_FORM, NRF_PWM_STEP_AUTO);
	nrf_pwm_loop_set(WAVE, 0);
	nrf_pwm_sequence_set(WAVE, 0, &sequence);
	nrf_pwm_shorts_set(WAVE, NRF_PWM_SHORT_SEQEND0_STOP_MASK);
#if NRF_PWM_HAS_IDLEOUT
	nrf_pwm_channel_idle_set(WAVE, 0, nrf_gpio_pin_out_read(pad) != 0);
#endif
	nrf_pwm_enable(WAVE);
}

void
smlm_test_wave_on(uint32_t pad, const smlm_test_pair_t *pairs, uint32_t count)
{
	static nrf_pwm_values_wave_form_t periods[SMLM_TEST_MOST_PAIRS];

	for (uint32_t i = 0; i < count; i++)
		periods[i] = (nrf_pwm_values_wave_form_t){ .channel_0 = pairs[i].low,
		    .counter_top = (uint16_t)(pairs[i].low + pairs[i].high) };
	wave_on(pad, periods, count, NRF_PWM_CLK_1MHz);
}

/* A count's highest bit has the period begin high. */
void
smlm_test_pulse_on(uint32_t pad, uint32_t pulse, bool high)
{
	enum { STEP_US = 2, HIGH_FIRST = 0x8000, LEAST_TOP = 3 };
	static nrf_pwm_values_wave_form_t period;
	const uint32_t steps = DIV_ROUND_UP(pulse, STEP_US);

	period = (nrf_pwm_values_wave_form_t){
		.channel_0 = (uint16_t)(steps | (high ? HIGH_FIRST : 0)),
		.counter_top = (uint16_t)MAX(steps + 1, LEAST_TOP),
	};
	wave_on(pad, &period, 1, NRF_PWM_CLK_500kHz);
}

void
smlm_test_wave_start(void)
{
	nrf_pwm_task_trigger(WAVE, NRF_PWM_TASK_SEQSTART0);
}

void
smlm_test_wave_off(void)
{
	nrf_pwm_disable(WAVE);
}

/* --------------------------------------------------------------------- the radio */

uint32_t
smlm_test_radio_sent(void)
{
	return (count_of(SENDINGS));
}
