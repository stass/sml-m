/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seeds of the bound of the engine thread's stack on this core
 * (zephyr/thread_stack.rb): a small firmware that is only read, never run.  It is
 * assembly, since each case is about the instructions that a compiler may choose.
 * As it stands (none) the thread's entry calls worker, which keeps the address of
 * leaf in its frame, reads it back in a loop and calls it, and leaf calls a routine
 * of the chip's ROM; every word that they load lies more than 128 KB before the
 * code.  SMLM_SEED_<fault> plants one of these:
 *
 *   switches          worker calls the kernel's switch instead, which is accepted;
 *   large_frame       leaf has a frame larger than the stack;
 *   recursion         leaf calls worker;
 *   loaded_pointer    leaf calls through a variable;
 *   held_in_data      a variable holds the address of leaf;
 *   called_and_stored worker stores the address that it calls;
 *   argument          worker hands the address to a function that it calls;
 *   returned          a function that does not call leaf returns its address;
 *   open_frame        worker tells the kernel where in its frame the address lies;
 *   end_of_object     a function of the kernel's compiler hands on the end of an array
 *                     whose first entry it then calls;
 *   far_label         a switch of leaf goes to a label of a part put apart from it,
 *                     which calls through a variable;
 *   rom_pointer       leaf calls a routine of the ROM that calls through a pointer;
 *   no_entry          leaf does not begin with an entry instruction;
 *   moved_stack       leaf moves its stack pointer by a register;
 *   goto_anywhere     leaf jumps to an address that came from a variable.
 */

/* A function with its frame, noted as the runtime's compiler notes it. */
	.macro	function name, frame
	.section .text.\name, "ax", @progbits
	.align	4
	.globl	\name
	.type	\name, @function
\name:
	entry	a1, \frame
	.endm

	.macro	recorded name, frame
	.size	\name, . - \name
	.section .stack_sizes, "", @progbits
	.long	\name
	.uleb128 \frame
	.endm

#ifdef SMLM_SEED_large_frame
#define	LEAF_FRAME	4096
#else
#define	LEAF_FRAME	160
#endif

	.section .text.words, "ax", @progbits
	.literal .Lworker, worker
#ifndef SMLM_SEED_switches
	.literal .Lleaf, leaf
#endif
	.literal .Lkernel, kernel
	.literal .Lswitch, xtensa_switch
	.literal .Lvariable, variable
#ifdef SMLM_SEED_rom_pointer
	.literal .Lrom, 0x400005d0	/* esp_rom_printf */
#else
	.literal .Lrom, 0x400011f4	/* memcpy */
#endif

	function z_thread_entry, 32
	callx8	a2
	retw
	.size	z_thread_entry, . - z_thread_entry

	function engine_thread, 32
	l32r	a8, .Lworker
	callx8	a8
#ifdef SMLM_SEED_returned
	call8	gives_leaf
#endif
	retw
	recorded engine_thread, 32

	function worker, 64
	movi	a3, 4
#ifdef SMLM_SEED_switches
	l32r	a8, .Lswitch
	callx8	a8
#else
	l32r	a2, .Lleaf
	s32i	a2, a1, 16
	mov	a10, a3
#ifdef SMLM_SEED_argument
	mov	a10, a2
#endif
#ifdef SMLM_SEED_open_frame
	addi	a10, a1, 16
#endif
	l32r	a8, .Lkernel
	callx8	a8
#ifdef SMLM_SEED_called_and_stored
	l32r	a8, .Lvariable
	s32i	a2, a8, 0
#endif
.Lagain:
	l32i	a8, a1, 16
	callx8	a8
	addi	a3, a3, -1
	bnez	a3, .Lagain
#endif
	retw
	recorded worker, 64

/* The bound of none and of switches: 32 + 32 + 64, then 160 + 16 or 16 + 208, and 208. */
	function leaf, LEAF_FRAME
	l32r	a8, .Lrom
#ifdef SMLM_SEED_recursion
	l32r	a8, .Lworker
#endif
#ifdef SMLM_SEED_loaded_pointer
	l32r	a8, .Lvariable
	l32i	a8, a8, 0
#endif
#ifdef SMLM_SEED_no_entry
	call8	enters_nothing
#endif
#ifdef SMLM_SEED_moved_stack
	sub	a9, a1, a2
	movsp	a1, a9
#endif
#ifdef SMLM_SEED_far_label
	l32r	a9, .Lvariable
	l32i	a9, a9, 4
	jx	a9
.Lnear:
#endif
#ifdef SMLM_SEED_goto_anywhere
	l32r	a9, .Lvariable
	l32i	a9, a9, 0
	jx	a9
#endif
	callx8	a8
	retw
	recorded leaf, LEAF_FRAME

	function kernel, 32
#ifdef SMLM_SEED_end_of_object
	l32r	a8, .Lleaf
	s32i	a8, a1, 0
	addi	a10, a1, 4
	call8	fills
	l32i	a8, a1, 0
	callx8	a8
#endif
	retw
	.size	kernel, . - kernel

/* What the port's bound reads of the kernel's: a frame and a save of the registers. */
	function xtensa_switch, 16
	l32i	a1, a2, 0
	retw

#ifdef SMLM_SEED_end_of_object
	function fills, 32
	retw
	.size	fills, . - fills
#endif

#ifdef SMLM_SEED_far_label
	.section .text.leaf.cold, "ax", @progbits
	.align	4
	.type	leaf.cold, @function
leaf.cold:
	nop
.Lfar:
	l32r	a8, .Lvariable
	l32i	a8, a8, 0
	callx8	a8
	retw
	.size	leaf.cold, . - leaf.cold
#endif

#ifdef SMLM_SEED_returned
	function gives_leaf, 32
	l32r	a2, .Lleaf
	retw
	recorded gives_leaf, 32
#endif

#ifdef SMLM_SEED_no_entry
	.align	4
	.globl	enters_nothing
	.type	enters_nothing, @function
enters_nothing:
	movi	a2, 0
	ret
	.size	enters_nothing, . - enters_nothing
#endif

	.section .data, "aw", @progbits
	.align	4
variable:
#ifdef SMLM_SEED_held_in_data
	.long	leaf
#else
	.long	0
#endif
#ifdef SMLM_SEED_far_label
	.long	.Lnear, .Lfar
#endif

	.section .bss, "aw", @nobits
	.align	16
	.globl	_k_thread_stack_smlmicro
	.type	_k_thread_stack_smlmicro, @object
_k_thread_stack_smlmicro:
	.space	2048
	.size	_k_thread_stack_smlmicro, 2048

	.globl	smlm_zephyr_stack_context
	.set	smlm_zephyr_stack_context, 208
