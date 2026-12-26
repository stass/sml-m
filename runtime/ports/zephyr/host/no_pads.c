/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* For a test whose board has pads that no case of it uses. */

#include <stdlib.h>

#include "pwm.h"
#include "smlm_zephyr.h"

void
smlm_zephyr_pin_release(uint32_t pin)
{
	(void)pin;
	abort();
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
	abort();
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
	abort();
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	abort();
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
	abort();
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
	abort();
}

void
smlm_zephyr_doorbell_ring(void)
{
	abort();
}

void
smlm_pwm_release(uint32_t pad)
{
	(void)pad;
	abort();
}

void
smlm_pwm_level(uint32_t pad, bool high)
{
	(void)pad;
	(void)high;
	abort();
}

bool
smlm_pwm_wave(uint32_t pad, uint32_t period, uint32_t high)
{
	(void)pad;
	(void)period;
	(void)high;
	abort();
}

uint32_t
smlm_zephyr_analog_count(uint32_t input)
{
	(void)input;
	abort();
}
