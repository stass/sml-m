/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The nRF54L15's generator of random numbers, in its unit CRACEN, for the start of
 * chance (../chance.c).
 *
 * Zephyr's driver of it is not asked: that one waits for the generator and for the
 * unit's cipher with no bound.  Here the generator fills its store and nobody waits.
 * The driver, where a radio links it, resets the generator before each use of its own,
 * and none comes while the start is asked for.
 */

#include <errno.h>
#include <string.h>

#include <hal/nrf_cracen.h>
#include <hal/nrf_cracen_rng.h>

#include "smlm_zephyr.h"

/* The clocks that the noise has to settle in, and the blocks that make one: the driver's. */
enum { SETTLING_CLOCKS = 512, BLOCKS = 4 };

void
smlm_zephyr_generator_start(void)
{
	static const nrf_cracen_rng_control_t reset = { .soft_reset = true };
	static const nrf_cracen_rng_control_t run = { .enable = true,
	    .number_128_blocks = BLOCKS };

	nrf_cracen_module_enable(NRF_CRACEN, NRF_CRACEN_MODULE_RNG_MASK);
	nrf_cracen_rng_control_set(NRF_CRACENCORE, &reset);
	nrf_cracen_rng_clk_div_set(NRF_CRACENCORE, TRNG_CLK_DIV);
	nrf_cracen_rng_init_wait_val_set(NRF_CRACENCORE, SETTLING_CLOCKS);
	nrf_cracen_rng_control_set(NRF_CRACENCORE, &run);
}

int
smlm_zephyr_generator_read(uint8_t *to, uint16_t room)
{
	uint32_t word;

	if (nrf_cracen_rng_fsm_state_get(NRF_CRACENCORE) ==
	    NRF_CRACEN_RNG_FSM_STATE_ERROR)
		return (-EIO);
	if (nrf_cracen_rng_fifo_level_get(NRF_CRACENCORE) == 0)
		return (0);
	word = nrf_cracen_rng_fifo_get(NRF_CRACENCORE);
	if (room > sizeof(word))
		room = sizeof(word);
	memcpy(to, &word, room);
	return (room);
}

void
smlm_zephyr_generator_stop(void)
{
	nrf_cracen_module_disable(NRF_CRACEN, NRF_CRACEN_MODULE_RNG_MASK);
}
