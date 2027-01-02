/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's functions of pads that feel a finger (touch_port.h), on a board with an nRF52:
 * the turns, by a timer of the kernel's.  What times a pad is nrf_rise.c's, and no handler
 * that is late is in its time.
 */

#include <hal/nrf_gpio.h>
#include <zephyr/kernel.h>

#include "nrf_rise.h"
#include "smlm_zephyr.h"
#include "touch_port.h"

BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC == SMLM_TOUCH_STEPS_A_SECOND,
    "a step of the kernel's clock");

/* The pad that was let go last, or was to be. */
static uint32_t	last;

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
	if (smlm_rise_is_of(pin))
		smlm_rise_end();
}

/* Its level is read from the moment it is let go, so its buffer is on. */
void
smlm_touch_pull(uint32_t pin)
{
	nrf_gpio_pin_clear(pin);
	nrf_gpio_cfg(pin, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

/* While light is measured the pad stays low for its turn. */
void
smlm_touch_let_go(uint32_t pin)
{
	const unsigned int key = irq_lock();

	last = pin;
	if (smlm_rise_is_free()) {
		smlm_rise_count();
		smlm_rise_begin(pin);
	}
	irq_unlock(key);
}

/* Light that was measured took the timer from the pad, or kept it. */
bool
smlm_touch_is_up(uint32_t *time)
{
	if (!smlm_rise_is_of(last)) {
		*time = 0;
		return (false);
	}
	return (smlm_rise_is_up(time));
}

bool
smlm_touch_is_ready(void)
{
	return (smlm_rise_is_settled());
}

/*
 * A pad that is not up by the end of its turn leaves the counter running, and the end of the
 * turns stops it, but for light that is being measured.  A stop within a step of a start may
 * leave it running too: the next look is right all the same, since it begins with what the
 * counter has.
 */
void
smlm_touch_take_turns(bool takes)
{
	if (takes) {
		k_timer_start(&turns, K_TICKS(SMLM_TOUCH_TURN), K_TICKS(SMLM_TOUCH_TURN));
	} else {
		k_timer_stop(&turns);
		if (smlm_rise_is_free())
			smlm_rise_stop();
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
