/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a port asks of its core (../cortex-m0plus/core.h has the same names),
 * here the Cortex-M33 with an FPU: the interrupt lines, the exceptions'
 * entries of the vector table, and what a start sets in the core.  The
 * registers are pico-sdk's definitions of them.
 */

#ifndef SMLM_CORE_H
#define SMLM_CORE_H

#include <stdint.h>

#include "hardware/platform_defs.h"
#include "hardware/structs/m33.h"
#include "hardware/structs/nvic.h"

#include "mainline.h"

/*
 * The interrupt lines, each a number below SMLM_CORE_LINES, of which the core
 * has as many as its chip wires; a register has the bits of 32.  A set of
 * them has the bit of each of the first 32, and none of the lines past them
 * is ever in one.  A line that is off keeps what is pending.
 */
enum {
	SMLM_CORE_LINES = NUM_IRQS,
	SMLM_CORE_LINE_WORDS = (SMLM_CORE_LINES + 31) / 32,
};
static_assert(SMLM_CORE_LINE_WORDS == sizeof(nvic_hw->iser) / sizeof(uint32_t),
    "the registers of the lines");

static inline void
smlm_core_line_on(uint32_t line)
{
	nvic_hw->iser[line / 32u] = 1u << line % 32u;
}

static inline void
smlm_core_line_off(uint32_t line)
{
	nvic_hw->icer[line / 32u] = 1u << line % 32u;
}

static inline void
smlm_core_line_pend(uint32_t line)
{
	nvic_hw->ispr[line / 32u] = 1u << line % 32u;
}

static inline void
smlm_core_line_unpend(uint32_t line)
{
	nvic_hw->icpr[line / 32u] = 1u << line % 32u;
}

static inline bool
smlm_core_line_is_on(uint32_t line)
{
	return ((nvic_hw->iser[line / 32u] & 1u << line % 32u) != 0);
}

/* Turns off every line but those of the set, the lines past its bits too. */
static inline void
smlm_core_lines_off_but(uint32_t kept)
{
	nvic_hw->icer[0] = ~kept;
	for (uint32_t i = 1; i < SMLM_CORE_LINE_WORDS; i++)
		nvic_hw->icer[i] = UINT32_MAX;
}

/* The same as a question; a line of the set may be on or off. */
static inline bool
smlm_core_lines_are_off_but(uint32_t either)
{
	uint32_t on = nvic_hw->iser[0] & ~either;

	for (uint32_t i = 1; i < SMLM_CORE_LINE_WORDS; i++)
		on |= nvic_hw->iser[i];
	return (on == 0);
}

/* Whether a line of the set is pending. */
static inline bool
smlm_core_lines_pend(uint32_t lines)
{
	return ((nvic_hw->ispr[0] & lines) != 0);
}

/*
 * A line's priority, of which the chip's core keeps the four highest bits of
 * the eight; the lowest number is served first.
 */
static inline void
smlm_core_set_line_priority(uint32_t line, uint32_t priority)
{
	const uint32_t shift = 8u * (line % 4u);

	nvic_hw->ipr[line / 4u] =
	    (nvic_hw->ipr[line / 4u] & ~(0xffu << shift)) | priority << shift;
}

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
enum { SMLM_CORE_EXCEPTIONS = 16 };
#define SMLM_CORE_EXCEPTION_VECTORS(stack_top, reset, own, fault)	\
	(smlm_core_vector_t)(uintptr_t)(stack_top), (reset),		\
	(fault), (fault), (fault), (fault), (fault), (fault),	/* 2 to 7 */ \
	(fault), (fault), (fault), (fault), (fault), (fault),	/* 8 to 13 */ \
	(own), (fault)						/* 14, 15 */

/* Access to the FPU, coprocessors 10 and 11, and to no other. */
#define SMLM_CORE_FPU_ALONE	(0xfu << M33_CPACR_CP10_LSB)

/*
 * A start's first act: interrupts masked, since what ran before may have left
 * lines on; the guard below the stack, whose lowest address the limit
 * register takes, so that a push past it faults before it writes; and the
 * firmware's vector table.
 */
[[gnu::always_inline]] static inline void
smlm_core_begin(const void *lowest, const smlm_core_vector_t *vectors)
{
	__asm__ volatile ("cpsid i");
#ifndef SMLM_RP2040_SEED_GUARD_OFF
	smlm_arm_m_limit_main_stack(lowest);
#else
	/* The seed: no limit, as the core has it after its reset. */
	(void)lowest;
	smlm_arm_m_limit_main_stack(NULL);
#endif
	m33_hw->vtor = (uint32_t)(uintptr_t)vectors;
}

/*
 * Before the first code that may use the FPU or a line, once no call into the
 * boot ROM follows, whose code uses a coprocessor of the chip's: the FPU on,
 * in the runtime's modes, and every other coprocessor off, so that an
 * instruction of one faults; no line on or pending; and interrupts on.
 */
static inline void
smlm_core_prepare(void)
{
	m33_hw->cpacr = SMLM_CORE_FPU_ALONE;
	__asm__ volatile ("dsb\n\tisb" : : : "memory");
	smlm_arm_m_set_float_modes();
	for (uint32_t i = 0; i < SMLM_CORE_LINE_WORDS; i++) {
		nvic_hw->icer[i] = UINT32_MAX;
		nvic_hw->icpr[i] = UINT32_MAX;
	}
	__asm__ volatile ("dsb\n\tisb\n\tcpsie i" : : : "memory");
}

/* The guard below the stack: the limit register, set at a start's first act. */
static inline void
smlm_core_start_guard([[maybe_unused]] uintptr_t bottom)
{
}

/* Whether no interrupt is served: masked, or a fault's handler runs. */
static inline bool
smlm_core_serves_none(void)
{
	enum { HARD_FAULT = 3 };
	uint32_t masked, exception;

	__asm__ volatile ("mrs %0, primask\n\tmrs %1, ipsr" :
	    "=r"(masked), "=r"(exception));
	return (masked != 0 || exception == HARD_FAULT);
}

#endif
