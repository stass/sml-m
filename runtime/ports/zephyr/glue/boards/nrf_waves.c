/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The PWM units of an nRF52 that waves.c drives, over their registers: those that the
 * firmware's devicetree lists in the property wave-units of its node zephyr,user.
 *
 * A unit is enabled for one wave and disabled otherwise.  It makes the last value that it
 * has read from memory again and again, and reads the next one, asked by the task that
 * starts it, for the next period.  The value is one halfword, so the unit sees the old one
 * or the new one.
 *
 * One unit may play lists in place of a wave (nrf_lists.c), with this file's interrupt.
 *
 * A value is the count for which the pad is high from the beginning of a period on, with the
 * top bit, which says that the pad begins high.  With a count of 0 it is low throughout, and
 * with one that no period has, high.
 */

#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <hal/nrf_pwm.h>

#include "board.h"
#include "smlm_zephyr.h"

#define	UNIT(node, property, n)	DT_PHANDLE_BY_IDX(node, property, n)
#define	REGISTERS(node, property, n)	\
	(NRF_PWM_Type *)DT_REG_ADDR(UNIT(node, property, n)),
/* A driver of Zephyr's for a unit would take it too. */
#define	IS_RESERVED(node, property, n)	\
	BUILD_ASSERT(DT_NODE_HAS_STATUS(UNIT(node, property, n), reserved),	\
	    "the units of waves are reserved in the devicetree");
DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), wave_units, IS_RESERVED)

static NRF_PWM_Type *const units[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), wave_units, REGISTERS)
};
BUILD_ASSERT(ARRAY_SIZE(units) == SMLM_ZEPHYR_PWM_OUTPUTS,
    "a unit for each counter of the board's table");

enum { HIGH_FIRST = 0x8000, NEVER_REACHED = 0x7fff };
BUILD_ASSERT(SMLM_ZEPHYR_PWM_COUNTS <= NEVER_REACHED, "the counts of a period");

/* What each unit reads for its next period, written before the task that has it read. */
static volatile uint16_t values[ARRAY_SIZE(units)];

static void
set_value(uint32_t n, uint32_t high, uint32_t counts)
{
	values[n] = (uint16_t)(HIGH_FIRST | (high >= counts ? NEVER_REACHED : high));
}

void
smlm_zephyr_unit_begin(uint32_t n, const smlm_zephyr_unit_wave_t *wave)
{
	NRF_PWM_Type *const unit = units[n];
	const nrf_pwm_sequence_t sequence = {
		.values.p_common = (const uint16_t *)(uintptr_t)&values[n],
		.length = 1 };
	const uint32_t pads[NRF_PWM_CHANNEL_COUNT] = { wave->pad,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED };

	set_value(n, wave->high, wave->counts);
	nrf_pwm_pins_set(unit, pads);
	nrf_pwm_enable(unit);
	nrf_pwm_configure(unit, (nrf_pwm_clk_t)wave->divider, NRF_PWM_MODE_UP,
	    (uint16_t)wave->counts);
	nrf_pwm_decoder_set(unit, NRF_PWM_LOAD_COMMON, NRF_PWM_STEP_AUTO);
	nrf_pwm_loop_set(unit, 0);
	nrf_pwm_sequence_set(unit, 0, &sequence);
	nrf_pwm_shorts_set(unit, 0);
	nrf_pwm_event_clear(unit, NRF_PWM_EVENT_STOPPED);
	nrf_pwm_int_set(unit, NRF_PWM_INT_STOPPED_MASK);
	nrf_pwm_task_trigger(unit, NRF_PWM_TASK_SEQSTART0);
}

void
smlm_zephyr_unit_high(uint32_t n, uint32_t high)
{
	set_value(n, high, SMLM_ZEPHYR_PWM_COUNTS);
	nrf_pwm_task_trigger(units[n], NRF_PWM_TASK_SEQSTART0);
}

/* The one register of the pads that is written under a wave: it counts immediately. */
void
smlm_zephyr_unit_leave(uint32_t n)
{
	nrf_pwm_pin_set(units[n], 0, NRF_PWM_PIN_NOT_CONNECTED);
}

void
smlm_zephyr_unit_stop(uint32_t n)
{
	nrf_pwm_task_trigger(units[n], NRF_PWM_TASK_STOP);
}

static void
unit_handler(const void *which)
{
	const uint32_t n = (uint32_t)(uintptr_t)which;

#ifdef CONFIG_SMLMICRO_SPEAKER
	if (n == SMLM_ZEPHYR_SPEAKER_UNIT && smlm_zephyr_list_event())
		return;
#endif
	if (!nrf_pwm_event_check(units[n], NRF_PWM_EVENT_STOPPED))
		return;
	nrf_pwm_event_clear(units[n], NRF_PWM_EVENT_STOPPED);
	nrf_pwm_disable(units[n]);
	smlm_zephyr_unit_stopped(n);
}

#define	CONNECT(node, property, n)						\
	IRQ_CONNECT(DT_IRQN(UNIT(node, property, n)),				\
	    DT_IRQ(UNIT(node, property, n), priority), unit_handler,		\
	    (const void *)(uintptr_t)(n), 0);					\
	irq_enable(DT_IRQN(UNIT(node, property, n)));

static int
waves_ready(void)
{
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), wave_units, CONNECT)
	return (0);
}

SYS_INIT(waves_ready, APPLICATION, 0);

uint32_t
smlm_zephyr_unit_lock(void)
{
#ifdef SMLM_ZEPHYR_SEED_NO_LOCK
	return (0);
#endif
	return (irq_lock());
}

void
smlm_zephyr_unit_unlock(uint32_t before)
{
	irq_unlock(before);
}
