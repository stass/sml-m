/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The registers of the PWM slices, as the driver (pwm.c) uses them; a test on a host
 * has a model in their place.  A slice's interrupt is that of its wrap, which only
 * the driver's asking lets through.
 */

#ifndef SMLM_RP2_PWM_BLOCK_H
#define	SMLM_RP2_PWM_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pwm.h"

#include "chip_registers.h"
#include "core.h"
#include "pwm_wave.h"

/* Gives the pad to its slice, or to the processor. */
static inline void
pwm_block_give_pad(uint32_t pad, bool to_slice)
{
	io_bank0_hw->io[pad].ctrl = (to_slice ?
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0 :
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0) <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

/* Whether the pad carries its slice. */
static inline bool
pwm_block_given(uint32_t pad)
{
	return ((io_bank0_hw->io[pad].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB ==
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0);
}

/* The level of the pad's output, which a slice that runs takes when it wraps. */
static inline void
pwm_block_level(uint32_t number, uint32_t pad, uint32_t level)
{
	pwm_hw->slice[number].cc = level <<
	    (pad % 2 == 0 ? PWM_CH0_CC_A_LSB : PWM_CH0_CC_B_LSB);
}

/*
 * The wave from the next count on.  The slice's level is 0, or no pad has it.
 *
 * A stopped slice goes by a new last count at once: the RP2040's board shows it, and
 * the datasheet does not say it.  A new level it takes when that is written, by what
 * pico-sdk says, and when it wraps, by what that board shows.  The load is right by
 * either: the level is written with the counter at the last count, which a full level
 * alone is above, so the output stays low until the slice runs.  A full level has no
 * pulse, and may come some cycles early.
 *
 * Each write names its register from the block on, since a test that follows a load
 * looks at the registers there, between one write and the next.
 */
static inline void
pwm_block_load(uint32_t number, uint32_t pad, const smlm_rp2_wave_t *wave)
{
#ifndef SMLM_RP2_SEED_SLICE_RUNS_ON
	/* Left out by a seeded fault: a new last count waits for the old wrap. */
	pwm_hw->slice[number].csr = 0;
#endif
	pwm_hw->slice[number].div = (uint32_t)wave->divider << PWM_CH0_DIV_INT_LSB;
	pwm_hw->slice[number].top = wave->counts - 1u;
#ifdef SMLM_RP2_SEED_LEVEL_FIRST
	/* Seeded fault: a slice that takes the level at once makes a pulse of it. */
	pwm_block_level(number, pad, wave->level);
#endif
	pwm_hw->slice[number].ctr = wave->counts - 1u;
#ifndef SMLM_RP2_SEED_LEVEL_FIRST
	pwm_block_level(number, pad, wave->level);
#endif
	pwm_hw->slice[number].csr = PWM_CH0_CSR_EN_BITS;
}

/* The slices whose interrupt is asked for and has come, a bit for each. */
static inline uint32_t
pwm_block_come(void)
{
	return (pwm_hw->ints);
}

/* A wrap that has been is none that comes. */
static inline void
pwm_block_forget_wrap(uint32_t number)
{
	pwm_hw->intr = 1u << number;
}

static inline bool
pwm_block_asked(uint32_t number)
{
	return ((pwm_hw->inte >> number & 1u) != 0);
}

static inline void
pwm_block_ask(uint32_t number)
{
	hw_set_bits(&pwm_hw->inte, 1u << number);
}

static inline void
pwm_block_withdraw(uint32_t number)
{
	hw_clear_bits(&pwm_hw->inte, 1u << number);
}

/* Lets the processor take the interrupts. */
static inline void
pwm_block_listen(void)
{
	smlm_core_line_on(SMLM_CHIP_PWM_LINE);
}

#endif /* !SMLM_RP2_PWM_BLOCK_H */
