/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The timer of pads that come up (nrf_rise.h), and the port's functions of a row of LEDs that
 * measures light (light_port.h), on a board with an nRF52.
 *
 * The third counter of the chip's slow clock times a pad.  It goes on while the processor
 * sleeps, and a wire inside the chip stops it at the pad's edge.  So no handler is in it,
 * however late.  Its tasks take effect at an edge of the slow clock, up to one and a half of
 * its steps later, which is what a time is off.
 *
 * The counter is read before it starts and is never cleared: a clear and a start that come
 * within a step of each other are not known to keep their order.
 *
 * A watcher of a pad's edge has the pad as an input, whatever its direction is, so the pad is
 * let go by giving it the watcher, and is driven as before once that is taken away.
 *
 * Light is measured at once, and takes the timer from a pad that feels a finger.  A row in
 * bright light is high within a step, so the counter runs for sure before the row is let go:
 * else the row's edge could be lost, and light would read as darkness.
 */

#include <gpiote_nrfx.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_gpiote.h>
#include <hal/nrf_rtc.h>
#include <helpers/nrfx_gppi.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "light_port.h"
#include "nrf_rise.h"
#include "touch_port.h"

#define	COUNTER		DT_NODELABEL(rtc2)
#define	WATCHERS	DT_NODELABEL(gpiote)
/* A driver of Zephyr's for it would take it too. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(COUNTER, reserved), "the counter is reserved in the devicetree");
BUILD_ASSERT(DT_PROP(COUNTER, clock_frequency) == SMLM_TOUCH_STEPS_A_SECOND &&
    DT_PROP(COUNTER, clock_frequency) == SMLM_LIGHT_STEPS_A_SECOND, "a step of the counter");
BUILD_ASSERT(CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC == SMLM_TOUCH_STEPS_A_SECOND,
    "a count of the kernel's clock");

enum { COUNTER_MASK = (1 << 24) - 1 };
#define	NO_PIN	UINT32_MAX

/*
 * The steps that a counter which runs may be behind the kernel's clock: two by its start, and
 * one at each end, where a step can fall between the two readings.  One that is further behind
 * has stopped.
 */
enum { BEHIND = 4 };

/* Two steps, by which a task of the counter has taken effect, and no second one meets it. */
enum { TASK_US = 62 };

static NRF_RTC_Type *const counter = (NRF_RTC_Type *)DT_REG_ADDR(COUNTER);
static NRF_GPIOTE_Type *const watchers = (NRF_GPIOTE_Type *)DT_REG_ADDR(WATCHERS);
static uint8_t			watcher;
static nrfx_gppi_handle_t	wire;	/* from the watcher to the counter's stop */

/*
 * The pad that is timed, or none; the kernel's clock and the counter as it was let go; and
 * whether it was high at once.
 */
static struct {
	uint32_t	pin;
	uint32_t	since;
	uint32_t	before;
	bool		was_high;
} timed = { .pin = NO_PIN };

/*
 * The measurement of light: it has the timer from begin on, times its row a little later,
 * and keeps what came of it.
 */
static struct {
	bool		has_timer, is_timing, is_known;
	uint16_t	time;
	uint32_t	stopped_at;	/* by the kernel's clock, as it gave the timer back */
} light;
BUILD_ASSERT(SMLM_LIGHT_MOST <= UINT16_MAX, "a time of the light is kept in 16 bits");

void
smlm_rise_count(void)
{
	nrf_rtc_task_trigger(counter, NRF_RTC_TASK_START);
}

void
smlm_rise_stop(void)
{
	nrf_rtc_task_trigger(counter, NRF_RTC_TASK_STOP);
}

/*
 * The watcher may tell of an edge as it gets its pad, so what it told is forgotten and the wire
 * is on only behind that.  A pad that something holds high has its edge in that time and no
 * other.
 */
void
smlm_rise_begin(uint32_t pin)
{
	timed.pin = pin;
	timed.since = k_cycle_get_32();
	timed.before = nrf_rtc_counter_get(counter);
	nrf_gpiote_event_configure(watchers, watcher, pin, NRF_GPIOTE_POLARITY_LOTOHI);
	nrf_gpiote_event_enable(watchers, watcher);
	nrf_gpiote_event_clear(watchers, nrf_gpiote_in_event_get(watcher));
	nrfx_gppi_conn_enable(wire);
	timed.was_high = nrf_gpio_pin_read(pin) != 0;
}

void
smlm_rise_end(void)
{
	if (timed.pin == NO_PIN)
		return;
	nrfx_gppi_conn_disable(wire);
	nrf_gpiote_te_default(watchers, watcher);
	timed.pin = NO_PIN;
}

bool
smlm_rise_is_of(uint32_t pin)
{
	return (timed.pin == pin);
}

static bool
edge_came(void)
{
	return (nrf_gpiote_event_check(watchers, nrf_gpiote_in_event_get(watcher)));
}

static uint32_t
counted(void)
{
	return ((nrf_rtc_counter_get(counter) - timed.before) & COUNTER_MASK);
}

bool
smlm_rise_is_up(uint32_t *steps)
{
	const bool is_up = timed.was_high || edge_came();

	*steps = timed.was_high ? 0 : counted();
	return (is_up);
}

/*
 * The edge stops the counter some steps later.  A start that came before that might be undone
 * by it, so the counter has to stand.  One that runs on from a pad which was high at once is
 * never that far behind.
 */
bool
smlm_rise_is_settled(void)
{
	/* Read first, so that it is not ahead of the kernel's clock. */
	const uint32_t steps = counted();

	return (!edge_came() || k_cycle_get_32() - timed.since - steps > BEHIND);
}

static void
give_back(void)
{
	smlm_rise_end();
	smlm_rise_stop();
	light.stopped_at = k_cycle_get_32();
	light.has_timer = light.is_timing = false;
}

/* Keeps what came of a row that was high or has had its time, and gives the timer back. */
static void
look_at_light(void)
{
	uint32_t steps;
	bool is_up;

	if (!light.is_timing)
		return;
	is_up = smlm_rise_is_up(&steps);
	if (!is_up && k_cycle_get_32() - timed.since < SMLM_LIGHT_MOST)
		return;
	light.time = is_up && steps < SMLM_LIGHT_MOST ? (uint16_t)steps : SMLM_LIGHT_MOST;
	light.is_known = true;
	give_back();
}

/* A holder that never asks for its level keeps the timer for the time of one and no longer. */
bool
smlm_rise_is_free(void)
{
	look_at_light();
	return (!light.has_timer && k_cycle_get_32() - light.stopped_at > BEHIND);
}

/*
 * A stop has taken effect before the start comes, and the start before the row is let go.
 * Interrupts go on meanwhile, and a pad that feels a finger finds the timer taken.
 */
void
smlm_light_begin(uint32_t pin)
{
	unsigned int key = irq_lock();

	smlm_rise_end();
	light.has_timer = true;
	light.is_timing = light.is_known = false;
	smlm_rise_stop();
	irq_unlock(key);
	k_busy_wait(TASK_US);
	smlm_rise_count();
	k_busy_wait(TASK_US);
	key = irq_lock();
	smlm_rise_begin(pin);
	light.is_timing = true;
	irq_unlock(key);
}

bool
smlm_light_is_over(uint32_t *time)
{
	const unsigned int key = irq_lock();
	bool is_over;

	look_at_light();
	is_over = light.is_known;
	*time = light.time;
	irq_unlock(key);
	return (is_over);
}

void
smlm_light_forget(void)
{
	const unsigned int key = irq_lock();

	if (light.has_timer)
		give_back();
	light.is_known = false;
	irq_unlock(key);
}

static int
rise_ready(void)
{
	if (nrfx_gpiote_channel_alloc(&GPIOTE_NRFX_INST_BY_NODE(WATCHERS), &watcher) != 0 ||
	    nrfx_gppi_conn_alloc(nrf_gpiote_event_address_get(watchers,
	    nrf_gpiote_in_event_get(watcher)),
	    nrf_rtc_task_address_get(counter, NRF_RTC_TASK_STOP), &wire) != 0)
		k_panic();
	nrf_rtc_prescaler_set(counter, 0);
	return (0);
}

SYS_INIT(rise_ready, APPLICATION, 0);
