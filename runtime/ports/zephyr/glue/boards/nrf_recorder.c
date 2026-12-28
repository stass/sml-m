/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses over two blocks of a Nordic chip: the PWM unit and the SPI
 * controller that the firmware's devicetree names in the properties pulse-player and
 * pulse-sampler of its node zephyr,user.  Both are on for a turn and off otherwise, when
 * their pads are plain pins.
 *
 * The two have one pad where a line has its pulse on its own.  The unit has it then: it
 * pulls it low through the pad's own drive, which only pulls, and at every other time has
 * it at the level of the pad's output register, which lets it go.
 */

#include <hal/nrf_gpio.h>
#include <hal/nrf_pwm.h>
#include <hal/nrf_spim.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#ifdef CONFIG_SOC_SERIES_NRF54L
#include <nrf_sys_event.h>
#ifndef CONFIG_NRF_SYS_EVENT
#error "the recorder and the radio count together who needs constant latency"
#endif
#endif

#include "smlm_zephyr.h"

#define	PLAYER	DT_PHANDLE(DT_PATH(zephyr_user), pulse_player)
#define	SAMPLER	DT_PHANDLE(DT_PATH(zephyr_user), pulse_sampler)

/* A driver of Zephyr's for either would take it too. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(PLAYER, reserved) && DT_NODE_HAS_STATUS(SAMPLER, reserved),
    "the recorder's two blocks are reserved in the devicetree");

static NRF_PWM_Type *const player = (NRF_PWM_Type *)DT_REG_ADDR(PLAYER);
static NRF_SPIM_Type *const sampler = (NRF_SPIM_Type *)DT_REG_ADDR(SAMPLER);

/*
 * How long the controller is ahead of the pulse, more than it takes to its first sample,
 * and the sample that is the next one then, as the boards' own test finds it.
 */
enum {
	LEAD_US = 16,
#ifdef CONFIG_SOC_SERIES_NRF54L
	KNOWN = 8
#else
	KNOWN = 6
#endif
};
BUILD_ASSERT(KNOWN + 1 < SMLM_ZEPHYR_SAMPLES_AHEAD, "samples before a pulse");

/* The unit counts at 500 kHz, and its pad changes once in its one period. */
enum { STEP_US = 2, HIGH_FIRST = 0x8000, LEAST_TOP = 3 };

/* Where the unit reads its period. */
static nrf_pwm_values_wave_form_t period;

static void
sampler_handler(const void *which)
{
	ARG_UNUSED(which);
	smlm_zephyr_recorder_event();
}

static int
recorder_ready(void)
{
	IRQ_CONNECT(DT_IRQN(SAMPLER), DT_IRQ(SAMPLER, priority), sampler_handler, NULL, 0);
	irq_enable(DT_IRQN(SAMPLER));
	return (0);
}

SYS_INIT(recorder_ready, APPLICATION, 0);

void
smlm_zephyr_recorder_open(uint32_t pad)
{
	nrf_gpio_pin_set(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLUP,
#ifndef SMLM_ZEPHYR_SEED_DRIVEN_HIGH
	    NRF_GPIO_PIN_S0D1,
#else
	    /* Seeded fault: a pad that is driven high against a part that pulls it low. */
	    NRF_GPIO_PIN_S0S1,
#endif
	    NRF_GPIO_PIN_NOSENSE);
}

void
smlm_zephyr_recorder_drive(uint32_t pad)
{
	nrf_gpio_pin_clear(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

/* The controller's clock, one sample to a period. */
enum { CLOCK_HZ = 1000000 / SMLM_ZEPHYR_SAMPLE_US };
#if NRF_SPIM_HAS_FREQUENCY
BUILD_ASSERT(CLOCK_HZ == 500000, "the frequency that is set");
#endif

/* The data in is the one line of the bus that is used, and the clock where it is one. */
static void
set_up_sampler(const smlm_zephyr_recorder_turn_t *turn)
{
	nrf_spim_pins_set(sampler, turn->clock == SMLM_ZEPHYR_NO_PAD ?
	    NRF_SPIM_PIN_NOT_CONNECTED : turn->clock, NRF_SPIM_PIN_NOT_CONNECTED,
	    turn->heard);
#if NRF_SPIM_HAS_FREQUENCY
	nrf_spim_frequency_set(sampler, NRF_SPIM_FREQ_500K);
#else
	nrf_spim_prescaler_set(sampler, 16000000 / CLOCK_HZ);
#endif
	nrf_spim_configure(sampler, NRF_SPIM_MODE_1, NRF_SPIM_BIT_ORDER_MSB_FIRST);
	nrf_spim_tx_buffer_set(sampler, NULL, 0);
	nrf_spim_rx_buffer_set(sampler, (uint8_t *)turn->samples,
	    turn->words * sizeof(turn->samples[0]));
	nrf_spim_event_clear(sampler, NRF_SPIM_EVENT_END);
	nrf_spim_int_enable(sampler, NRF_SPIM_INT_END_MASK);
	nrf_spim_enable(sampler);
}

/*
 * One period, in which the pad is at the pulse's level up to the count and then at its
 * level at rest, and behind which the unit stops.  No unit takes a period of fewer than
 * three steps.
 */
static void
set_up_player(const smlm_zephyr_recorder_turn_t *turn)
{
	const nrf_pwm_sequence_t sequence = { .values.p_wave_form = &period,
		.length = NRF_PWM_VALUES_LENGTH(period) };
	const uint32_t pads[NRF_PWM_CHANNEL_COUNT] = { turn->played,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED };
#ifndef SMLM_ZEPHYR_SEED_SHORT_PULSE
	const uint32_t steps = DIV_ROUND_UP(turn->pulse, STEP_US);
#else
	/* Seeded fault: a pulse of odd microseconds is one short. */
	const uint32_t steps = turn->pulse / STEP_US;
#endif

	period = (nrf_pwm_values_wave_form_t){
		.channel_0 = (uint16_t)(steps | (turn->high ? HIGH_FIRST : 0)),
		.counter_top = (uint16_t)MAX(steps + 1, LEAST_TOP) };
	nrf_pwm_pins_set(player, pads);
	nrf_pwm_configure(player, NRF_PWM_CLK_500kHz, NRF_PWM_MODE_UP, LEAST_TOP);
	nrf_pwm_decoder_set(player, NRF_PWM_LOAD_WAVE_FORM, NRF_PWM_STEP_AUTO);
	nrf_pwm_loop_set(player, 0);
	nrf_pwm_sequence_set(player, 0, &sequence);
	nrf_pwm_shorts_set(player, NRF_PWM_SHORT_SEQEND0_STOP_MASK);
#if NRF_PWM_HAS_IDLEOUT
	nrf_pwm_channel_idle_set(player, 0, !turn->high);
#endif
	nrf_pwm_enable(player);
}

uint32_t
smlm_zephyr_recorder_begin(const smlm_zephyr_recorder_turn_t *turn)
{
	uint32_t before;

#ifdef CONFIG_SOC_SERIES_NRF54L
	/* A start that first wakes the blocks' clock would take its samples later. */
	(void)nrf_sys_event_request_global_constlat();
#endif
	set_up_sampler(turn);
	if (turn->pulse > 0)
		set_up_player(turn);
#ifndef SMLM_ZEPHYR_SEED_LEAD_UNMASKED
	before = irq_lock();
#else
	/* Seeded fault: another's handler comes between the two starts. */
	before = 0;
#endif
	nrf_spim_task_trigger(sampler, NRF_SPIM_TASK_START);
	k_busy_wait(LEAD_US);
	if (turn->pulse > 0)
		nrf_pwm_task_trigger(player, NRF_PWM_TASK_SEQSTART0);
	irq_unlock(before);
	return (KNOWN);
}

bool
smlm_zephyr_recorder_ended(uint32_t *words)
{
	if (!nrf_spim_event_check(sampler, NRF_SPIM_EVENT_END))
		return (false);
	nrf_spim_event_clear(sampler, NRF_SPIM_EVENT_END);
	*words = nrf_spim_rx_amount_get(sampler) / sizeof(uint32_t);
#ifndef SMLM_ZEPHYR_SEED_LEFT_ON
	/* Left out by a seeded fault: blocks that still have the pads and the memory. */
	nrf_spim_int_disable(sampler, NRF_SPIM_INT_END_MASK);
	nrf_spim_disable(sampler);
	nrf_pwm_disable(player);
#endif
#ifdef CONFIG_SOC_SERIES_NRF54L
	(void)nrf_sys_event_release_global_constlat();
#endif
	return (true);
}

void
smlm_zephyr_recorder_pend(void)
{
	NVIC_SetPendingIRQ((IRQn_Type)DT_IRQN(SAMPLER));
}

uint32_t
smlm_zephyr_recorder_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_recorder_unlock(uint32_t before)
{
	irq_unlock(before);
}
