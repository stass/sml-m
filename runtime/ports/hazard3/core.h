/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a port asks of its core (../cortex-m33/core.h has the same names), here the
 * Hazard3 of the RP2350: the interrupt lines, by the core's own controller, and what a
 * start sets in the core.  How the core enters the firmware is trap.S.
 */

#ifndef SMLM_CORE_H
#define SMLM_CORE_H

#include <stdint.h>

#include "hardware/platform_defs.h"
#include "hardware/regs/rvcsr.h"

#include "guard.h"

/* An access of a control register, which the instruction names by a constant. */
#define smlm_hazard3_read(csr) __extension__ ({				\
	uint32_t smlm_read;						\
	__asm__ volatile ("csrr %0, %1" : "=r"(smlm_read) : "i"(csr));	\
	smlm_read;							\
})
#define smlm_hazard3_write(csr, value)					\
	__asm__ volatile ("csrw %0, %1" : : "i"(csr), "r"(value) : "memory")
#define smlm_hazard3_set(csr, bits)					\
	__asm__ volatile ("csrs %0, %1" : : "i"(csr), "r"(bits) : "memory")
#define smlm_hazard3_clear(csr, bits)					\
	__asm__ volatile ("csrc %0, %1" : : "i"(csr), "r"(bits) : "memory")

/*
 * The controller's arrays, of a bit or of four for each line, are read and written
 * through a register that shows sixteen bits of one, in its upper half, and takes the
 * number of the sixteen in its lower with each access.
 */
#define smlm_hazard3_window(csr, number) __extension__ ({		\
	uint32_t smlm_shown;						\
	__asm__ volatile ("csrrs %0, %1, %2" : "=r"(smlm_shown) :	\
	    "i"(csr), "r"(number) : "memory");				\
	smlm_shown >> 16;						\
})
#define SMLM_HAZARD3_LINE(line)	(1u << (line) % 16u << 16 | (line) / 16u)

/*
 * The interrupt lines, each a number below SMLM_CORE_LINES, of which the core
 * has as many as its chip wires.  A set of them has the bit of each.  A line is
 * pending while its block asks, or once it was made pending here and until its
 * handler is called; one that is off keeps either.
 */
enum {
	SMLM_CORE_LINES = NUM_IRQS,
	SMLM_HAZARD3_WINDOWS = (SMLM_CORE_LINES + 15) / 16,
};
typedef uint64_t smlm_core_lines_t;
static_assert(SMLM_CORE_LINES <= 8 * sizeof(smlm_core_lines_t),
    "a set has a bit for each line");
#define SMLM_CORE_LINE_SET(line)	((smlm_core_lines_t)1 << (line))

static inline void
smlm_core_line_on(uint32_t line)
{
	smlm_hazard3_set(RVCSR_MEIEA_OFFSET, SMLM_HAZARD3_LINE(line));
}

static inline void
smlm_core_line_off(uint32_t line)
{
	smlm_hazard3_clear(RVCSR_MEIEA_OFFSET, SMLM_HAZARD3_LINE(line));
}

static inline void
smlm_core_line_pend(uint32_t line)
{
	smlm_hazard3_set(RVCSR_MEIFA_OFFSET, SMLM_HAZARD3_LINE(line));
}

/* What the line's block asks for ends in the block alone. */
static inline void
smlm_core_line_unpend(uint32_t line)
{
	smlm_hazard3_clear(RVCSR_MEIFA_OFFSET, SMLM_HAZARD3_LINE(line));
}

/* The sixteen bits of a set that one window has. */
static inline uint32_t
smlm_hazard3_lines_window(smlm_core_lines_t lines, uint32_t number)
{
	return ((uint32_t)(lines >> 16u * number) & 0xffffu);
}

static inline bool
smlm_core_line_is_on(uint32_t line)
{
	return ((smlm_hazard3_window(RVCSR_MEIEA_OFFSET, line / 16u) >>
	    line % 16u & 1u) != 0);
}

/* Turns off every line but those of the set. */
static inline void
smlm_core_lines_off_but(smlm_core_lines_t kept)
{
	for (uint32_t i = 0; i < SMLM_HAZARD3_WINDOWS; i++)
		smlm_hazard3_clear(RVCSR_MEIEA_OFFSET,
		    smlm_hazard3_lines_window(~kept, i) << 16 | i);
}

/* The same as a question; a line of the set may be on or off. */
static inline bool
smlm_core_lines_are_off_but(smlm_core_lines_t either)
{
	uint32_t on = 0;

	for (uint32_t i = 0; i < SMLM_HAZARD3_WINDOWS; i++)
		on |= smlm_hazard3_window(RVCSR_MEIEA_OFFSET, i) &
		    smlm_hazard3_lines_window(~either, i);
	return (on == 0);
}

/* Whether a line of the set is pending. */
static inline bool
smlm_core_lines_pend(smlm_core_lines_t lines)
{
	uint32_t pending = 0;

	for (uint32_t i = 0; i < SMLM_HAZARD3_WINDOWS; i++)
		pending |= smlm_hazard3_window(RVCSR_MEIPA_OFFSET, i) &
		    smlm_hazard3_lines_window(lines, i);
	return (pending != 0);
}

/*
 * A line's priority as the port states it, in the four highest bits of eight with the
 * lowest number served first.  The core has four bits for each line and serves the
 * highest first.
 */
static inline uint32_t
smlm_core_line_priority(uint32_t line)
{
	return ((15u - (smlm_hazard3_window(RVCSR_MEIPRA_OFFSET, line / 4u) >>
	    line % 4u * 4u & 0xfu)) << 4);
}

/* Those of four lines from first on, a multiple of four, a byte each. */
static inline void
smlm_core_set_four_priorities(uint32_t first, uint32_t priorities)
{
	uint32_t four = 0;

	for (uint32_t i = 0; i < 4; i++)
		four |= (15u - (priorities >> (8u * i + 4u) & 0xfu)) << 4u * i;
	smlm_hazard3_write(RVCSR_MEIPRA_OFFSET, four << 16 | first / 4u);
}

/*
 * The table of the lines' handlers, which the interrupt's entry calls: SRAM holds it
 * with the entry, and it has no place for the core's exceptions.
 */
typedef void (*smlm_core_vector_t)(void);
#define SMLM_CORE_VECTORS	gnu::section(".rodata.smlm_core_vectors")
enum { SMLM_CORE_EXCEPTIONS = 0 };
#define SMLM_CORE_EXCEPTION_VECTORS(stack_top, reset, own, fault)

/* The table of traps, in trap.S. */
void	smlm_hazard3_traps(void);

/*
 * How code on this core asks the chip's boot ROM for one of its functions: the address
 * that holds the address of the lookup, and the caller's kind.
 */
#define SMLM_CORE_ROM_LOOKUP	0x7dfau
#define SMLM_CORE_ROM_CALLER	0x1u

[[gnu::always_inline]] static inline void
smlm_core_mask(void)
{
	smlm_hazard3_clear(RVCSR_MSTATUS_OFFSET, RVCSR_MSTATUS_MIE_BITS);
}

[[gnu::always_inline]] static inline void
smlm_core_unmask(void)
{
	smlm_hazard3_set(RVCSR_MSTATUS_OFFSET, RVCSR_MSTATUS_MIE_BITS);
}

/*
 * The bytes below the stack that no access reaches: more than a frame that the build
 * admits, and all of them the addresses of the flash's other views, which nothing here
 * uses.
 */
#define SMLM_CORE_GUARD_BYTES	(64u << 20)

/*
 * A start's first act, behind the reset's entry, which has masked the interrupts: none
 * of any kind on, and the guard below the stack, whose lowest address is lowest.
 */
[[gnu::always_inline]] static inline void
smlm_core_begin([[maybe_unused]] const void *lowest,
    [[maybe_unused]] const smlm_core_vector_t *vectors)
{
	smlm_hazard3_write(RVCSR_MIE_OFFSET, 0u);
#ifndef SMLM_RP2_SEED_GUARD_OFF
	smlm_hazard3_close((const void *)((uintptr_t)lowest -
	    SMLM_CORE_GUARD_BYTES), SMLM_CORE_GUARD_BYTES);
#endif
}

/* Between the copy of code to SRAM and the first jump there. */
[[gnu::always_inline]] static inline void
smlm_core_see_copied_code(void)
{
	__asm__ volatile ("fence.i" : : : "memory");
}

/*
 * Before the first code that may use a line: the firmware's table of traps; no line on
 * or pending; the counts of cycles and instructions, which stand after a reset; and
 * interrupts on, of the lines alone.
 */
static inline void
smlm_core_prepare(void)
{
	enum { VECTORED = 1 };

	smlm_hazard3_write(RVCSR_MTVEC_OFFSET,
	    (uint32_t)(uintptr_t)smlm_hazard3_traps | VECTORED);
	for (uint32_t i = 0; i < SMLM_HAZARD3_WINDOWS; i++) {
		smlm_hazard3_write(RVCSR_MEIEA_OFFSET, i);
		smlm_hazard3_write(RVCSR_MEIFA_OFFSET, i);
	}
	smlm_hazard3_write(RVCSR_MCOUNTINHIBIT_OFFSET, 0u);
	smlm_hazard3_write(RVCSR_MIE_OFFSET, RVCSR_MIE_MEIE_BITS);
	smlm_core_unmask();
}

/* The guard below the stack: the locked region, closed at a start's first act. */
static inline void
smlm_core_start_guard([[maybe_unused]] uintptr_t bottom)
{
}

/* Whether no interrupt is served: masked, as an exception's entry is too. */
static inline bool
smlm_core_serves_none(void)
{
	return ((smlm_hazard3_read(RVCSR_MSTATUS_OFFSET) &
	    RVCSR_MSTATUS_MIE_BITS) == 0);
}

#endif
