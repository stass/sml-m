/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a port asks of its core, here the Cortex-M0+: the interrupt lines, the
 * exceptions' entries of the vector table, and the guard below the stack.  Each
 * core that the port runs on has this header under the same names, so what
 * includes it names no core.  The registers are pico-sdk's definitions of them.
 */

#ifndef SMLM_CORE_H
#define SMLM_CORE_H

#include <stdint.h>

#include "hardware/structs/mpu.h"
#include "hardware/structs/nvic.h"

/*
 * The interrupt lines, each a number below SMLM_CORE_LINES; a set of them has the
 * bit of each.  A line that is off keeps what is pending.
 */
enum { SMLM_CORE_LINES = 32 };
typedef uint32_t smlm_core_lines_t;
#define SMLM_CORE_LINE_SET(line)	((smlm_core_lines_t)1 << (line))

static inline void
smlm_core_line_on(uint32_t line)
{
	nvic_hw->iser = 1u << line;
}

static inline void
smlm_core_line_off(uint32_t line)
{
	nvic_hw->icer = 1u << line;
}

static inline void
smlm_core_line_pend(uint32_t line)
{
	nvic_hw->ispr = 1u << line;
}

static inline void
smlm_core_line_unpend(uint32_t line)
{
	nvic_hw->icpr = 1u << line;
}

static inline bool
smlm_core_line_is_on(uint32_t line)
{
	return ((nvic_hw->iser & 1u << line) != 0);
}

/* Turns off every line but those of the set. */
static inline void
smlm_core_lines_off_but(smlm_core_lines_t kept)
{
	nvic_hw->icer = ~kept;
}

/* The same as a question; a line of the set may be on or off. */
static inline bool
smlm_core_lines_are_off_but(smlm_core_lines_t either)
{
	return ((nvic_hw->iser & ~either) == 0);
}

/* Whether a line of the set is pending. */
static inline bool
smlm_core_lines_pend(smlm_core_lines_t lines)
{
	return ((nvic_hw->ispr & lines) != 0);
}

/*
 * A line's priority, of which the core keeps the two highest bits of the eight;
 * the lowest number is served first.
 */
static inline uint32_t
smlm_core_line_priority(uint32_t line)
{
	return (nvic_hw->ipr[line / 4u] >> line % 4u * 8u & 0xffu);
}

/* Those of four lines from first on, a multiple of four, a byte each. */
static inline void
smlm_core_set_four_priorities(uint32_t first, uint32_t priorities)
{
	nvic_hw->ipr[first / 4u] = priorities;
}

/*
 * The entries of the vector table before the lines': the initial stack pointer,
 * reset, the exception that a firmware may have as its own, and one entry for
 * every fault and for each exception that nothing enables.
 */
typedef void (*smlm_core_vector_t)(void);
#define SMLM_CORE_VECTORS	gnu::section(".vectors"), gnu::used
enum { SMLM_CORE_EXCEPTIONS = 16 };
#define SMLM_CORE_EXCEPTION_VECTORS(stack_top, reset, own, fault)	\
	(smlm_core_vector_t)(uintptr_t)(stack_top), (reset),		\
	(fault), (fault), (fault), (fault), (fault), (fault),	/* 2 to 7 */ \
	(fault), (fault), (fault), (fault), (fault), (fault),	/* 8 to 13 */ \
	(own), (fault),						/* 14, 15 */

/*
 * A start's first act and what it does before the first code that may use a line:
 * nothing on this core.  The start's own code has set the vector table, every line
 * is off after a reset, and the guard goes up last (smlm_core_start_guard).
 */
[[gnu::always_inline]] static inline void
smlm_core_begin([[maybe_unused]] const void *lowest,
    [[maybe_unused]] const smlm_core_vector_t *vectors)
{
}

/* Between the copy of code to SRAM and the first jump there. */
[[gnu::always_inline]] static inline void
smlm_core_see_copied_code(void)
{
}

static inline void
smlm_core_prepare(void)
{
}

/* Armv6-M's attributes of a region: execute never; access bits 0, none. */
#define SMLM_CORE_NO_EXECUTE	(1u << 28)

/*
 * The guard below a stack whose lowest address is bottom, a multiple of the
 * region's 16 MB, as the start of SRAM is: region 0 makes the
 * 16 MB below it inaccessible, with HFNMIENA so that it holds while HardFault
 * runs, and the default memory map behind every other address.
 */
static inline void
smlm_core_start_guard(uintptr_t bottom)
{
	mpu_hw->ctrl = 0;
	mpu_hw->rnr = 0;
	mpu_hw->rbar = bottom - (1u << 24);
	mpu_hw->rasr = SMLM_CORE_NO_EXECUTE |
	    (24u - 1u) << M0PLUS_MPU_RASR_SIZE_LSB | M0PLUS_MPU_RASR_ENABLE_BITS;
#ifdef SMLM_RP2_SEED_GUARD_OFF
	/* The seed: the region set up, the MPU left disabled. */
	mpu_hw->ctrl = M0PLUS_MPU_CTRL_PRIVDEFENA_BITS |
	    M0PLUS_MPU_CTRL_HFNMIENA_BITS;
#else
	mpu_hw->ctrl = M0PLUS_MPU_CTRL_PRIVDEFENA_BITS |
	    M0PLUS_MPU_CTRL_HFNMIENA_BITS | M0PLUS_MPU_CTRL_ENABLE_BITS;
#endif
	__asm__ volatile ("dsb\n\tisb" : : : "memory");
}

/* Whether no interrupt is served, where the console is written then: never here. */
static inline bool
smlm_core_serves_none(void)
{
	return (false);
}

/*
 * For a test of the shared words' exchange alone (shared_words.c), whose build
 * calls it between the exchange's load and its store.
 */
void	smlm_core_in_exchange(void);

#endif
