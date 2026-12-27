/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The smallest program of the Bangle.js 2, without Zephyr: the board's first code,
 * one buzz, and a wait for the watchdog, which it never feeds.  Every path ends in a
 * reset, after which the maker's loader reads the button.
 *
 * SMLM_BANGLEJS2_SEED is a function of banglejs2_seeds.c that it calls behind the
 * first code, or before it with SMLM_BANGLEJS2_SEED_EARLY.
 */

#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

typedef void (*smlm_vector_t)(void);

typedef struct smlm_vectors smlm_vectors_t;

/* As the core and the chip have them. */
enum { SMLM_VECTORS = 14 + 48 };
struct smlm_vectors {
	uint32_t	*stack_top;
	smlm_vector_t	 start;
	smlm_vector_t	 others[SMLM_VECTORS];
};

/* About half a second, at three cycles of 64 MHz to a turn. */
enum { SIGN_TURNS = 64000000 / 3 / 2 };

/* The linker script's. */
extern uint32_t smlm_stack_top[];

#ifdef SMLM_BANGLEJS2_SEED
void		SMLM_BANGLEJS2_SEED(void);
#endif

extern const smlm_vectors_t smlm_vectors;

_Noreturn static void	start(void);
_Noreturn static void	fault(void);

__attribute__((section(".vectors"), used))
const smlm_vectors_t smlm_vectors = {
	.stack_top = smlm_stack_top,
	.start = start,
	.others = { [0 ... SMLM_VECTORS - 1] = fault },
};

_Noreturn static void
start(void)
{
	uint32_t turn;

#ifdef SMLM_BANGLEJS2_SEED_EARLY
	SMLM_BANGLEJS2_SEED();
#endif
	soc_early_reset_hook();
	SCB->VTOR = (uint32_t)&smlm_vectors;
	__DSB();
#ifdef SMLM_BANGLEJS2_SEED
	SMLM_BANGLEJS2_SEED();
#endif
	NRF_P0->OUTSET = 1u << SMLM_BANGLEJS2_MOTOR;
	for (turn = 0; turn < SIGN_TURNS; turn++)
		__NOP();
	NRF_P0->OUTCLR = 1u << SMLM_BANGLEJS2_MOTOR;
	for (;;)
		__WFE();
}

_Noreturn static void
fault(void)
{
	NVIC_SystemReset();
}
