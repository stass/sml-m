/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's side of the test of timed pulses (test_pulse_pad.h).  The firmware holds no
 * driver of this PWM unit or of these timers, so the test has them whole.
 *
 * One timer runs, and takes the time of each change of the watched pad and of the rise of
 * the trigger, at which the wave starts; and one counts how often the radio goes to send.
 */

#include <hal/nrf_egu.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_gpiote.h>
#include <hal/nrf_pwm.h>
#include <hal/nrf_radio.h>
#include <hal/nrf_timer.h>
#ifdef CONFIG_SOC_SERIES_NRF54L
#include <hal/nrf_dppi.h>
#include <hal/nrf_ppib.h>
#else
#include <hal/nrf_ppi.h>
#endif
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/kernel.h>

#include "test_pulse_pad.h"

#ifdef CONFIG_SOC_SERIES_NRF54L
#define	TIMES		NRF_TIMER20
#define	SENDINGS	NRF_TIMER22
#define	EDGES		NRF_GPIOTE20
#define	WAVE		NRF_PWM21
#define	EDGE_EGU	NRF_EGU20
#define	EDGE_IRQ	EGU20_IRQn
#else
#define	TIMES		NRF_TIMER3
#define	SENDINGS	NRF_TIMER2
#define	EDGES		NRF_GPIOTE
#define	WAVE		NRF_PWM2
#define	EDGE_EGU	NRF_EGU0
#define	EDGE_IRQ	SWI0_EGU0_IRQn
#endif

/* The last channels, which Zephyr's driver of the pins would take last. */
enum { CHANGE_CHANNEL = 7, RISE_CHANNEL = 6 };
#define	CHANGE_EVENT	NRF_GPIOTE_EVENT_IN_7
#define	RISE_EVENT	NRF_GPIOTE_EVENT_IN_6

/* The places of the running timer. */
enum {
	LAST = NRF_TIMER_CC_CHANNEL0,		/* the change before now */
	RISE = NRF_TIMER_CC_CHANNEL1,		/* the trigger's */
};

/* The channels of the PPI, or of the DPPI, that the radio's controller leaves. */
#ifdef CONFIG_SOC_SERIES_NRF54L
enum { ON_CHANGE = 11, ON_RISE = 12, ON_SENDING = 13, RADIO_SENDING = 20, BRIDGE = 15 };
#else
enum { ON_CHANGE = 0, ON_RISE = 17, ON_SENDING = 18 };
#endif

static uint32_t changes_at[SMLM_TEST_MOST_CHANGES];
static uint32_t changes;

static struct onoff_client crystal;

ISR_DIRECT_DECLARE(change_handler)
{
	nrf_egu_event_clear(EDGE_EGU, NRF_EGU_EVENT_TRIGGERED0);
	if (changes < ARRAY_SIZE(changes_at))
		changes_at[changes] = nrf_timer_cc_get(TIMES, LAST);
	changes++;
	return (0);
}

#ifdef CONFIG_SOC_SERIES_NRF54L
static void
join_events(void)
{
	nrf_gpiote_publish_set(EDGES, CHANGE_EVENT, ON_CHANGE);
	nrf_timer_subscribe_set(TIMES, nrf_timer_capture_task_get(LAST), ON_CHANGE);
	nrf_egu_subscribe_set(EDGE_EGU, NRF_EGU_TASK_TRIGGER0, ON_CHANGE);
	nrf_gpiote_publish_set(EDGES, RISE_EVENT, ON_RISE);
	nrf_timer_subscribe_set(TIMES, nrf_timer_capture_task_get(RISE), ON_RISE);
	nrf_pwm_subscribe_set(WAVE, NRF_PWM_TASK_SEQSTART0, ON_RISE);
	/* The radio's events are in its own domain, and a bridge brings one over. */
	nrf_radio_publish_set(NRF_RADIO, NRF_RADIO_EVENT_TXREADY, RADIO_SENDING);
	nrf_ppib_subscribe_set(NRF_PPIB11, nrf_ppib_send_task_get(BRIDGE), RADIO_SENDING);
	nrf_ppib_publish_set(NRF_PPIB21, nrf_ppib_receive_event_get(BRIDGE), ON_SENDING);
	nrf_timer_subscribe_set(SENDINGS, NRF_TIMER_TASK_COUNT, ON_SENDING);
	nrf_dppi_channels_enable(NRF_DPPIC10, BIT(RADIO_SENDING));
	nrf_dppi_channels_enable(NRF_DPPIC20, BIT(ON_CHANGE) | BIT(ON_RISE) |
	    BIT(ON_SENDING));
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
	join(ON_CHANGE, nrf_gpiote_event_address_get(EDGES, CHANGE_EVENT),
	    nrf_timer_task_address_get(TIMES, nrf_timer_capture_task_get(LAST)),
	    nrf_egu_task_address_get(EDGE_EGU, NRF_EGU_TASK_TRIGGER0));
	join(ON_RISE, nrf_gpiote_event_address_get(EDGES, RISE_EVENT),
	    nrf_timer_task_address_get(TIMES, nrf_timer_capture_task_get(RISE)),
	    nrf_pwm_task_address_get(WAVE, NRF_PWM_TASK_SEQSTART0));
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
	start_timer(TIMES, NRF_TIMER_MODE_TIMER);
	start_timer(SENDINGS, NRF_TIMER_MODE_COUNTER);
	join_events();
	IRQ_DIRECT_CONNECT(EDGE_IRQ, 0, change_handler, 0);
	/* A number of the chip's, where 0 is above all that Zephyr gives and masks. */
	NVIC_SetPriority(EDGE_IRQ, 0);
}

/* The enabling of a channel can be an event itself, which is none of the pad's. */
static void
channel_on(uint32_t channel, uint32_t pad, nrf_gpiote_polarity_t polarity)
{
	nrf_gpiote_event_configure(EDGES, channel, pad, polarity);
	nrf_gpiote_event_enable(EDGES, channel);
	k_busy_wait(5);
}

static void
channel_off(uint32_t channel)
{
	nrf_gpiote_event_disable(EDGES, channel);
	nrf_gpiote_te_default(EDGES, channel);
}

void
smlm_test_watch_begin(uint32_t pad)
{
	changes = 0;
	channel_on(CHANGE_CHANNEL, pad, NRF_GPIOTE_POLARITY_TOGGLE);
	nrf_egu_event_clear(EDGE_EGU, NRF_EGU_EVENT_TRIGGERED0);
	nrf_egu_int_enable(EDGE_EGU, NRF_EGU_INT_TRIGGERED0);
	NVIC_ClearPendingIRQ(EDGE_IRQ);
	irq_enable(EDGE_IRQ);
}

uint32_t
smlm_test_watch_end(const uint32_t **at)
{
	irq_disable(EDGE_IRQ);
	nrf_egu_int_disable(EDGE_EGU, NRF_EGU_INT_TRIGGERED0);
	channel_off(CHANGE_CHANNEL);
	*at = changes_at;
	return (changes);
}

/* ---------------------------------------------------------------------- the wave */

void
smlm_test_rest_low(uint32_t pad)
{
	nrf_gpio_pin_clear(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLDOWN, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

bool
smlm_test_pad_high(uint32_t pad)
{
	return (nrf_gpio_pin_read(pad) != 0);
}

/*
 * Below the first count of a period the pad is at one level, and at the other to its end.
 * The unit stops behind the last period, and its pad is then at the level that the program
 * gave it.
 */
void
smlm_test_wave_on(uint32_t pad, uint32_t trigger, const smlm_test_pair_t *pairs,
    uint32_t count)
{
	static nrf_pwm_values_wave_form_t periods[SMLM_TEST_MOST_PAIRS];
	const nrf_pwm_sequence_t sequence = {
		.values.p_wave_form = periods,
		.length = (uint16_t)(count * NRF_PWM_VALUES_LENGTH(periods[0])),
	};
	const uint32_t pads[NRF_PWM_CHANNEL_COUNT] = { pad, NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED };

	for (uint32_t i = 0; i < count; i++)
		periods[i] = (nrf_pwm_values_wave_form_t){ .channel_0 = pairs[i].low,
		    .counter_top = (uint16_t)(pairs[i].low + pairs[i].high) };
	nrf_pwm_disable(WAVE);
	nrf_pwm_pins_set(WAVE, pads);
	nrf_pwm_configure(WAVE, NRF_PWM_CLK_1MHz, NRF_PWM_MODE_UP, 100);
	nrf_pwm_decoder_set(WAVE, NRF_PWM_LOAD_WAVE_FORM, NRF_PWM_STEP_AUTO);
	nrf_pwm_loop_set(WAVE, 0);
	nrf_pwm_sequence_set(WAVE, 0, &sequence);
	nrf_pwm_shorts_set(WAVE, NRF_PWM_SHORT_SEQEND0_STOP_MASK);
#if NRF_PWM_HAS_IDLEOUT
	nrf_pwm_channel_idle_set(WAVE, 0, nrf_gpio_pin_out_read(pad) != 0);
#endif
	channel_on(RISE_CHANNEL, trigger, NRF_GPIOTE_POLARITY_LOTOHI);
	nrf_pwm_enable(WAVE);
}

uint32_t
smlm_test_wave_began(void)
{
	return (nrf_timer_cc_get(TIMES, RISE));
}

void
smlm_test_wave_off(void)
{
	channel_off(RISE_CHANNEL);
	nrf_pwm_disable(WAVE);
}

/* --------------------------------------------------------------------- the radio */

uint32_t
smlm_test_radio_sent(void)
{
	nrf_timer_task_trigger(SENDINGS, nrf_timer_capture_task_get(LAST));
	return (nrf_timer_cc_get(SENDINGS, LAST));
}
