/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How a Hazard3 enters a firmware: its reset, its table of traps, an exception and an
 * interrupt.  This is all of the assembly in the RISC-V mode, and what C cannot say:
 * reset gives the stack pointer its value, the table is code, and an entry begins with
 * every register the interrupted code's.
 *
 * The port that compiles this file defines the names of what it has a hand in:
 *
 *   SMLM_PORT_STACK_TOP  the top of the main stack;
 *   SMLM_PORT_RESET      the C code of the reset, which never returns;
 *   SMLM_PORT_FAULT      what ends the firmware after an exception, in registers alone;
 *   SMLM_PORT_HANDLERS   the constant table of the interrupt lines' handlers, a word
 *                        for each line, each a C function that returns.
 */

/*
 * The registers of the core's interrupt controller, which the assembler knows by number
 * alone.  A read of meinext gives the next line to serve times four, or a negative
 * number; with 1 written by the same instruction it also sets the threshold in
 * meicontext to above that line's priority.
 */
#define	meinext		0xbe4
#define	meicontext	0xbe5

/* The bit of mstatus that lets the core take an interrupt. */
#define	INTERRUPTS	8

	/* Every address by a relocation, and no code shorter than it is written. */
	.option	norelax

/* The words that the interrupt's entry stores: in its push, and below. */
#define	PUSHED		16
#ifndef SMLM_HAZARD3_SEED_LARGE_ENTRY
#define	HELD		64
#else
/* The seed: an entry with a larger frame. */
#define	HELD		512
#endif

	.macro	registers how
	\how	t0, 0(sp)
	\how	t1, 4(sp)
	\how	t2, 8(sp)
	\how	a0, 12(sp)
	\how	a1, 16(sp)
	\how	a2, 20(sp)
	\how	a3, 24(sp)
	\how	a4, 28(sp)
	\how	a5, 32(sp)
	\how	a6, 36(sp)
	\how	a7, 40(sp)
	\how	t3, 44(sp)
	\how	t4, 48(sp)
	\how	t5, 52(sp)
	\how	t6, 56(sp)
	.endm

/*
 * Reset, the first bytes of the image, where the boot ROM enters it.  The ROM leaves
 * no stack.  Until the firmware's own table of traps is in place every trap ends the
 * firmware.
 */
	.section .vectors, "ax", @progbits
	.globl	smlm_hazard3_reset
	.type	smlm_hazard3_reset, @function
smlm_hazard3_reset:
	csrci	mstatus, INTERRUPTS
	la	sp, SMLM_PORT_STACK_TOP
	la	t0, smlm_hazard3_early_trap
	csrw	mtvec, t0
	tail	SMLM_PORT_RESET
	.size	smlm_hazard3_reset, . - smlm_hazard3_reset

/*
 * Beside the start's other code, which runs from where the image is stored.  The core
 * takes this address in multiples of four bytes.
 */
	.section .boot.smlm_hazard3_early_trap, "ax", @progbits
	.balign	4
	.type	smlm_hazard3_early_trap, @function
smlm_hazard3_early_trap:
	tail	SMLM_PORT_FAULT
	.size	smlm_hazard3_early_trap, . - smlm_hazard3_early_trap

/*
 * The table of traps, a jump for each: an exception's, and then an interrupt's of each
 * number.  The chip's lines all come as number 11, and nothing enables another.  The
 * core takes the table's address in multiples of its size, rounded up to a power of
 * two.
 */
	.section .text.smlm_hazard3_traps, "ax", @progbits
	.option	push
	.option	norvc
	.balign	64
	.globl	smlm_hazard3_traps
	.type	smlm_hazard3_traps, @function
smlm_hazard3_traps:
	.rept	11
	j	smlm_hazard3_exception
	.endr
	j	smlm_hazard3_interrupt
	.size	smlm_hazard3_traps, . - smlm_hazard3_traps
	.option	pop

/*
 * An exception never returns, and uses no stack, whose end may be what raised it.  A
 * test firmware has an entry of its own in this one's place, which says what happened.
 */
	.section .text.smlm_hazard3_exception, "ax", @progbits
	.weak	smlm_hazard3_exception
	.type	smlm_hazard3_exception, @function
smlm_hazard3_exception:
	tail	SMLM_PORT_FAULT
	.size	smlm_hazard3_exception, . - smlm_hazard3_exception

/*
 * The interrupt of any line, with interrupts masked by the core.  A trap overwrites
 * the place to return to, mstatus and the controller's context, so the entry keeps the
 * three in registers that a handler leaves as they were, and only then lets a higher
 * priority in.  It serves line after line in one frame, from the highest priority down,
 * and none that a frame below may be serving, which the controller's context says.
 */
	.section .text.smlm_hazard3_interrupt, "ax", @progbits
	.type	smlm_hazard3_interrupt, @function
smlm_hazard3_interrupt:
	cm.push	{ra, s0-s2}, -PUSHED
	addi	sp, sp, -HELD
	registers sw
	csrr	s0, mepc
	csrr	s1, mstatus
	csrr	s2, meicontext
	csrrsi	a0, meinext, 1
	bltz	a0, 2f
1:
	csrsi	mstatus, INTERRUPTS
	lui	a1, %hi(SMLM_PORT_HANDLERS)
	addi	a1, a1, %lo(SMLM_PORT_HANDLERS)
	add	a0, a0, a1
	lw	a0, 0(a0)
	jalr	a0
	csrci	mstatus, INTERRUPTS
	csrrsi	a0, meinext, 1
	bgez	a0, 1b
2:
	csrw	meicontext, s2
	csrw	mstatus, s1
	csrw	mepc, s0
	registers lw
	addi	sp, sp, HELD
	cm.pop	{ra, s0-s2}, PUSHED
	mret
	.size	smlm_hazard3_interrupt, . - smlm_hazard3_interrupt
