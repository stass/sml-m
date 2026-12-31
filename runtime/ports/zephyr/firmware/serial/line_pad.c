/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The chip's side of the serial line's test (test_line_pad.h). */

#include <hal/nrf_gpio.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "test_line_pad.h"

static void
drive(uint32_t pad)
{
	nrf_gpio_pin_set(pad);
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
	    NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_H0H1, NRF_GPIO_PIN_NOSENSE);
}

void
smlm_test_line_join(uint32_t pad)
{
	drive(pad);
}

static void
listen(uint32_t pad, uint32_t pull)
{
	nrf_gpio_cfg(pad, NRF_GPIO_PIN_DIR_INPUT, NRF_GPIO_PIN_INPUT_CONNECT, pull,
	    NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE);
}

/*
 * The level of a bit.  A pad that an enabled receiver has takes its direction from it and
 * not from here, and its resistors from here all the same: they move a wire that nobody
 * else drives.
 */
static void
put_bit(uint32_t pad, bool by_resistor, bool high)
{
	if (by_resistor)
		listen(pad, high ? NRF_GPIO_PIN_PULLUP : NRF_GPIO_PIN_PULLDOWN);
	else
		nrf_gpio_pin_write(pad, high);
}

/*
 * The ten bits of a frame, its start first.  Answers the level of the receiver's pad in
 * the middle of the start.
 */
static uint32_t
send_bits(uint32_t pad, bool by_resistor, uint32_t heard, uint32_t bits, uint32_t bit_us)
{
	uint32_t level = 1;

	for (uint32_t i = 0; i < 10; i++) {
		put_bit(pad, by_resistor, (bits >> i & 1) != 0);
		k_busy_wait(bit_us / 2);
		if (i == 0)
			level = nrf_gpio_pin_read(heard);
		k_busy_wait(bit_us - bit_us / 2);
	}
	return (level);
}

/* The time of a bit in whole microseconds. */
static uint32_t
bit_time(uint32_t baud)
{
	return ((1000000 + baud / 2) / baud);
}

uint32_t
smlm_test_line_damage(uint32_t pad, uint32_t heard, uint32_t baud)
{
	const uint32_t bit_us = bit_time(baud);
	const bool by_resistor = pad == heard;
	uint32_t before, level;

	if (!by_resistor)
		drive(pad);
	k_busy_wait(20 * bit_us);
	before = irq_lock();
	level = send_bits(pad, by_resistor, heard, 1u << 9 | 'a' << 1, bit_us);
	(void)send_bits(pad, by_resistor, heard, 1u << 9 | 'b' << 1, bit_us);
	(void)send_bits(pad, by_resistor, heard, 'c' << 1, bit_us);
	put_bit(pad, by_resistor, true);
	irq_unlock(before);
	k_busy_wait(20 * bit_us);
	listen(pad, NRF_GPIO_PIN_PULLUP);
	return (level);
}

/* The receiver's pad is let go by the controller with its input off. */
uint32_t
smlm_test_line_strays(uint32_t pad, uint32_t heard, uint32_t count, uint32_t baud)
{
	const uint32_t bit_us = bit_time(baud);
	uint32_t level = 0;

	listen(heard, NRF_GPIO_PIN_PULLUP);
	drive(pad);
	for (uint32_t i = 0; i < count; i++)
		level |= send_bits(pad, false, heard, 1u << 9 | (i & 0xff) << 1, bit_us);
	listen(pad, NRF_GPIO_PIN_PULLUP);
	return (level);
}
