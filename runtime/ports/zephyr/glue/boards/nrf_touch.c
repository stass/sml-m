/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's functions of pads that feel a finger (touch_port.h), on a board with an nRF52.
 *
 * The third counter of the chip's slow clock times a pad.  It goes on while the processor
 * sleeps, and a wire inside the chip stops it at the pad's edge.  So no handler is in it,
 * however late.  Its tasks take effect at an edge of the slow clock, up to one and a half of
 * its steps later, which is what a look is off.
 *
 * The counter is read before it starts and is never cleared: a clear and a start that come
 * within a step of each other are not known to keep their order.
 *
 * A watcher of a pad's edge has the pad as an input, whatever its direction is, so the pad is
 * let go by giving it the watcher.
 */

#include <gpiote_nrfx.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_gpiote.h>
#include <hal/nrf_rtc.h>
#include <helpers/nrfx_gppi.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"
#include "touch_port.h"

#define	COUNTER		DT_NODELABEL(rtc2)
#define	WATCHERS	DT_NODELABEL(gpiote)
/* A driver of Zephyr's for it would take it too. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(COUNTER, reserved), "the counter is reserved in the devicetree");
BUILD_ASSERT(DT_PROP(COUNTER, clock_frequency) == SMLM_TOUCH_STEPS_A_SECOND,
    "a step of the counter");
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC == SMLM_TOUCH_STEPS_A_SECOND,
    "a step of the kernel's clock");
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

static void
turn_is_over(struct k_timer *timer)
{
	ARG_UNUSED(timer);
	if (smlm_touch_next())
		smlm_zephyr_doorbell_ring();
}

static K_TIMER_DEFINE(turns, turn_is_over, NULL);

void
smlm_touch_rest(uint32_t pin)
{
	nrf_gpio_cfg_default(pin);
	if (timed.pin != pin)
		return;
	nrfx_gppi_conn_disable(wire);
	nrf_gpiote_te_default(watchers, watcher);
	timed.pin = NO_PIN;
}

/* Its level is read from the moment it is let go, so its buffer is on. */
void
smlm_touch_pull(uint32_t pin)
{
	nrf_gpio_pin_clear(pin);
	nrf_gpio_cfg(pin, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

/*
 * The watcher may tell of an edge as it gets its pad, so what it told is forgotten and the wire
 * is on only behind that.  A pad that something holds high has its edge in that time and no
 * other.
 */
void
smlm_touch_let_go(uint32_t pin)
{
	const unsigned int key = irq_lock();

	timed.pin = pin;
	timed.since = k_cycle_get_32();
	timed.before = nrf_rtc_counter_get(counter);
	nrf_rtc_task_trigger(counter, NRF_RTC_TASK_START);
	nrf_gpiote_event_configure(watchers, watcher, pin, NRF_GPIOTE_POLARITY_LOTOHI);
	nrf_gpiote_event_enable(watchers, watcher);
	nrf_gpiote_event_clear(watchers, nrf_gpiote_in_event_get(watcher));
	nrfx_gppi_conn_enable(wire);
	timed.was_high = nrf_gpio_pin_read(pin) != 0;
	irq_unlock(key);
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
smlm_touch_is_up(uint32_t *time)
{
	const bool is_up = timed.was_high || edge_came();

	*time = timed.was_high ? 0 : counted();
	return (is_up);
}

/*
 * The edge stops the counter some steps later.  A start that came before that might be undone
 * by it, so the counter has to stand.  One that runs on from a pad which was high at once is
 * never that far behind, and costs the next pad a turn.
 */
bool
smlm_touch_is_ready(void)
{
	/* Read first, so that it is not ahead of the kernel's clock. */
	const uint32_t steps = counted();

	return (!edge_came() || k_cycle_get_32() - timed.since - steps > BEHIND);
}

/*
 * A pad that is not up by the end of its turn leaves the counter running, and the end of the
 * turns stops it.  A stop within a step of a start may leave it running too: the next look is
 * right all the same, since it begins with what the counter has.
 */
void
smlm_touch_take_turns(bool takes)
{
	if (takes) {
		k_timer_start(&turns, K_TICKS(SMLM_TOUCH_TURN), K_TICKS(SMLM_TOUCH_TURN));
	} else {
		k_timer_stop(&turns);
		nrf_rtc_task_trigger(counter, NRF_RTC_TASK_STOP);
	}
}

uint32_t
smlm_touch_lock(void)
{
	return (irq_lock());
}

void
smlm_touch_unlock(uint32_t before)
{
	irq_unlock(before);
}

static int
touch_ready(void)
{
	if (nrfx_gpiote_channel_alloc(&GPIOTE_NRFX_INST_BY_NODE(WATCHERS), &watcher) != 0 ||
	    nrfx_gppi_conn_alloc(nrf_gpiote_event_address_get(watchers,
	    nrf_gpiote_in_event_get(watcher)),
	    nrf_rtc_task_address_get(counter, NRF_RTC_TASK_STOP), &wire) != 0)
		k_panic();
	nrf_rtc_prescaler_set(counter, 0);
	return (0);
}

SYS_INIT(touch_ready, APPLICATION, 0);
