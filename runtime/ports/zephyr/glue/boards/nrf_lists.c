/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Lists on a PWM unit of an nRF52 (smlm_zephyr.h), over its registers: the unit of waves
 * that the board's board.h names, whose interrupt is that of nrf_waves.c and comes here
 * while the unit has lists.
 *
 * The two places for a list are the unit's two sequences, which it plays in turn by itself,
 * around and around.  What keeps it from playing one twice is a shortcut of the unit's: it
 * stops as the last value of the newest list begins, a period before that value would end.
 * Giving it the next list is a write of the shortcuts, which takes that stop back and sets
 * the one behind the next list.  Whether the unit was quicker shows in its event, looked
 * at behind the write; it is stopped for certain then, and begun anew once it stands.  What
 * it played of the next list meanwhile is heard again: a period, or as much as the giver was
 * held up between the write and that stop, and no more than the list.
 *
 * The unit counts its rounds and ends after the greatest count that it has.  Where a list
 * waits at the first place then, a second shortcut starts it, and the value before it has
 * lost one period of its two.  That shortcut makes false ends of lists on this chip where the
 * second list has one value alone (anomaly 183 of its errata), which none of these has.
 */

#include <zephyr/devicetree.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <hal/nrf_pwm.h>

#include "board.h"
#include "smlm_zephyr.h"

#define	UNIT	DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), wave_units, SMLM_ZEPHYR_SPEAKER_UNIT)

static NRF_PWM_Type *const unit = (NRF_PWM_Type *)DT_REG_ADDR(UNIT);

enum {
	CLOCK_HZ = 16000000,
	PERIODS = 2,
	ROUNDS = 0xffff,
	INTERRUPTS = NRF_PWM_INT_SEQEND0_MASK | NRF_PWM_INT_SEQEND1_MASK |
	    NRF_PWM_INT_STOPPED_MASK
};
BUILD_ASSERT(CLOCK_HZ / SMLM_ZEPHYR_LIST_COUNTS / PERIODS == SMLM_ZEPHYR_LIST_VALUES_A_SECOND,
    "the pace of the values");

static const nrf_pwm_event_t ends[SMLM_ZEPHYR_LISTS] = {
	NRF_PWM_EVENT_SEQEND0, NRF_PWM_EVENT_SEQEND1 };
static const nrf_pwm_task_t starts[SMLM_ZEPHYR_LISTS] = {
	NRF_PWM_TASK_SEQSTART0, NRF_PWM_TASK_SEQSTART1 };
/* The stop behind the newest list, and for one at the first place the way there. */
static const uint32_t shortcuts[SMLM_ZEPHYR_LISTS] = {
	NRF_PWM_SHORT_SEQEND0_STOP_MASK | NRF_PWM_SHORT_LOOPSDONE_SEQSTART0_MASK,
	NRF_PWM_SHORT_SEQEND1_STOP_MASK };

static struct {
	uint8_t		pad;
	uint8_t		given;	/* lists that it plays or will play */
	uint8_t		newest;	/* the place of the last of them */
	uint8_t		before;	/* lists of before a beginning, not told of yet */
	bool		is_on;	/* from a beginning until it stands behind a stop */
	bool		waits;	/* the lists that it has begin once it stands */
} lists;

void
smlm_zephyr_list_open(uint32_t pad)
{
	lists.pad = (uint8_t)pad;
	smlm_zephyr_pin_release(pad);
}

bool
smlm_zephyr_list_stopped(void)
{
	return (lists.given == 0 ||
	    (!lists.waits && nrf_pwm_event_check(unit, ends[lists.newest])));
}

/*
 * The unit, which stands, starts at the oldest list that it has.  An end from before is none
 * of this playing's: the unit may have gone through a list before it was stopped.
 */
static void
begin(void)
{
	const uint32_t oldest = lists.given == 2 ? lists.newest ^ 1 : lists.newest;

	lists.waits = false;
	nrf_pwm_event_clear(unit, NRF_PWM_EVENT_STOPPED);
	nrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND0);
	nrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND1);
	nrf_pwm_task_trigger(unit, starts[oldest]);
}

/* Everything of the unit but its lists, while it stands. */
static void
turn_on(void)
{
	const uint32_t pads[NRF_PWM_CHANNEL_COUNT] = { lists.pad,
		NRF_PWM_PIN_NOT_CONNECTED, NRF_PWM_PIN_NOT_CONNECTED,
		NRF_PWM_PIN_NOT_CONNECTED };

	lists.is_on = true;
	smlm_zephyr_pin_drive(lists.pad, false);
	nrf_pwm_pins_set(unit, pads);
	nrf_pwm_enable(unit);
	nrf_pwm_configure(unit, NRF_PWM_CLK_16MHz, NRF_PWM_MODE_UP, SMLM_ZEPHYR_LIST_COUNTS);
	nrf_pwm_decoder_set(unit, NRF_PWM_LOAD_COMMON, NRF_PWM_STEP_AUTO);
	nrf_pwm_loop_set(unit, ROUNDS);
	nrf_pwm_int_set(unit, INTERRUPTS);
}

static void
turn_off(void)
{
	lists.is_on = false;
	nrf_pwm_int_disable(unit, INTERRUPTS);
	nrf_pwm_shorts_set(unit, 0);
	nrf_pwm_disable(unit);
}

void
smlm_zephyr_list_send(uint32_t which, const uint16_t values[])
{
	const nrf_pwm_sequence_t sequence = { .values.p_common = values,
		.length = SMLM_ZEPHYR_LIST_VALUES, .repeats = PERIODS - 1 };
	bool anew;

	nrf_pwm_sequence_set(unit, (uint8_t)which, &sequence);
	nrf_pwm_shorts_set(unit, shortcuts[which]);
	anew = smlm_zephyr_list_stopped();
	if (anew) {
		lists.before = (uint8_t)(lists.before + lists.given);
		lists.given = 0;
		nrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND0);
		nrf_pwm_event_clear(unit, NRF_PWM_EVENT_SEQEND1);
	}
	lists.newest = (uint8_t)which;
	lists.given++;
	if (!anew)
		return;
	if (lists.is_on) {
		/* It is about to stop, or went on to this list as the stop was taken back. */
		lists.waits = true;
		nrf_pwm_task_trigger(unit, NRF_PWM_TASK_STOP);
	} else {
		turn_on();
		begin();
	}
}

void
smlm_zephyr_list_stop(void)
{
	if (lists.given == 0)
		return;
	/* Nothing starts the unit again as it stops. */
	nrf_pwm_shorts_set(unit, 0);
	nrf_pwm_task_trigger(unit, NRF_PWM_TASK_STOP);
}

static bool
take(nrf_pwm_event_t event)
{
	if (!nrf_pwm_event_check(unit, event))
		return (false);
	nrf_pwm_event_clear(unit, event);
	return (true);
}

/*
 * The stop is looked at before the ends of lists, since it follows the last of them: a
 * handler that is held up between the two looks else turns off a unit whose last list it
 * has not seen end.
 */
bool
smlm_zephyr_list_event(void)
{
	uint32_t ended;
	bool stands;

	if (!lists.is_on)
		return (false);
	stands = take(NRF_PWM_EVENT_STOPPED);
	ended = lists.before;
	lists.before = 0;
	while (lists.given > 0 && !lists.waits &&
	    take(ends[lists.given == 2 ? lists.newest ^ 1 : lists.newest])) {
		lists.given--;
		ended++;
	}
	if (stands && lists.waits)
		begin();
	else if (stands)
		turn_off();
	while (ended-- > 0)
		smlm_zephyr_list_sent();
	return (true);
}

uint32_t
smlm_zephyr_list_lock(void)
{
	const bool before = irq_is_enabled(DT_IRQN(UNIT));

	irq_disable(DT_IRQN(UNIT));
	return (before);
}

void
smlm_zephyr_list_unlock(uint32_t before)
{
	if (before)
		irq_enable(DT_IRQN(UNIT));
}
