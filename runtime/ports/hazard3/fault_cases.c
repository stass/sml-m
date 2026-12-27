/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The provoked faults of a test firmware on a Hazard3 (../arm-m/fault_cases.h), one for
 * each build:
 *
 * undefined   an undefined instruction: cause 2.
 * unaligned   a load of a word off its alignment: cause 4.
 * own_stack   an overrun of a stack inside SRAM, whose lowest bytes a second locked
 *             region closes: cause 7, with the check words below it unchanged.  The
 *             seed SMLM_HAZARD3_SEED_UNLOCKED_GUARD leaves the region unlocked, and
 *             the check words change.
 * main_stack  an overrun of the main stack: cause 7, with the stack pointer 16 bytes
 *             below the stack's lowest address, where the first store there goes.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fault.h"
#include "fault_cases.h"
#include "guard.h"

#if defined(SMLM_FAULT_CASE_undefined)

void
smlm_fault_provoke(void)
{
	__asm__ volatile ("unimp");
}

#elif defined(SMLM_FAULT_CASE_unaligned)

void
smlm_fault_provoke(void)
{
	static const uint32_t words[2];
	uint32_t word;

	__asm__ volatile ("lw %0, 1(%1)" : "=r"(word) : "r"(words) : "memory");
	(void)word;
}

#elif defined(SMLM_FAULT_CASE_own_stack)

enum {
	CHECKED = 16,		/* words */
	CLOSED = 16,
	STACK = 64,
	CHECK = 0x5ac35ac3,
};

/* The region is a multiple of its size. */
static struct {
	uint32_t	checked[CHECKED];
	uint32_t	closed[CLOSED];
	uint32_t	stack[STACK];
} room __attribute__((aligned(sizeof(uint32_t) * CLOSED)));

void
smlm_fault_lines(void)
{
	bool whole = true;

	for (size_t i = 0; i < CHECKED; i++)
		whole &= room.checked[i] == CHECK;
	smlm_fault_say(whole ? "words below the stack unchanged" :
	    "words below the stack changed");
}

/* Lowers the stack 16 bytes at a time with a store at each step. */
void
smlm_fault_provoke(void)
{
	for (size_t i = 0; i < CHECKED; i++)
		room.checked[i] = CHECK;
	smlm_hazard3_close_second(room.closed, sizeof(room.closed));
	__asm__ volatile (
	    "mv	t0, sp\n"
	    "mv	sp, %[top]\n"
	    "1:\n"
	    "addi	sp, sp, -16\n"
	    "sw	%[top], 0(sp)\n"
	    "bne	sp, %[bottom], 1b\n"
	    "mv	sp, t0\n"
	    : : [top] "r"(room.stack + STACK), [bottom] "r"(room.checked)
	    : "t0", "memory");
	smlm_fault_lines();
}

#elif defined(SMLM_FAULT_CASE_main_stack)

/* The stores go on down until one faults. */
void
smlm_fault_provoke(void)
{
	__asm__ volatile (
	    "1:\n"
	    "addi	sp, sp, -16\n"
	    "sw	zero, 0(sp)\n"
	    "j	1b\n"
	    : : : "memory");
}

#else
#error "no SMLM_FAULT_CASE_ for this build"
#endif
