/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The pads and the sensor of a board for a test of what is above them: nothing happens. */

#include "pwm.h"
#include "smlm_zephyr.h"

void
smlm_zephyr_pin_release(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_pwm_later(uint32_t output, uint64_t at)
{
	(void)output;
	(void)at;
}

void
smlm_zephyr_pwm_set(uint32_t output, uint32_t period, uint32_t pulse,
    bool inverted)
{
	(void)output;
	(void)period;
	(void)pulse;
	(void)inverted;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	return (true);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

#if defined(CONFIG_SOC_NRF54L15) || defined(CONFIG_SOC_NRF52833) ||	\
    defined(CONFIG_BOARD_BANGLEJS2)
uint32_t
smlm_zephyr_analog_count(uint32_t input, bool in_volts)
{
	(void)in_volts;
	(void)input;
	return (0);
}
#endif

void
smlm_zephyr_temperature_start(void *place)
{
	(void)place;
}

bool
smlm_zephyr_temperature(void *place, int32_t *temperature)
{
	(void)place;
	(void)temperature;
	return (false);
}

void
smlm_zephyr_temperature_quiesce(void)
{
}

bool
smlm_zephyr_temperature_quiet(void)
{
	return (true);
}
