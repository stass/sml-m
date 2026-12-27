/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seeds of the stack bound's reading of this core's code
 * (hazard3/riscv_code.rb): a small firmware that is only read, never run.  It is
 * assembly, since each case is about the instructions that a compiler or an entry may
 * use.  As it stands (none) the bound accepts it, with 5,120 bytes for the main stack
 * and 48 for the exception's: the start calls worker, which takes its frame in two
 * parts, 16 bytes and 32, and far, which lies out of a call's reach, in the section
 * of the code that runs once, and takes 16 and 4,960; the interrupt's handler takes 64
 * and calls leaf; each frame but the handler's is recorded, and leaf's is 16.  The
 * exception's handler sets the stack pointer to a stack of its own, takes 32 bytes, which
 * the bound counts on both stacks, calls leaf with them held and goes on to halt.
 * SMLM_SEED_<fault> plants one of these:
 *
 *   far_recursion    far calls the start;
 *   short_record     the record of worker's frame says more than its code takes;
 *   variable_frame   worker takes a number of bytes that a register holds;
 *   held_in_data     a word of data holds the address of alone, which nothing names;
 *   made_high        worker makes the address of alone by lui and addi;
 *   made_near        worker makes it from the program counter;
 *   pointer_call     worker calls through a pointer;
 *   pointer_jump     deep ends in a jump through a pointer;
 *   held_pointer     leaf, its frame held, jumps through a pointer;
 *   held_jump        leaf, its frame held, jumps to alone;
 *   biased_table     leaf has a switch, and jumps to deep, which the target file names,
 *                    by a table whose index does not count from the table's start; the
 *                    word there is the switch's;
 *   far_field        leaf has a switch, and jumps to deep by a word at a large offset of
 *                    a structure;
 *   joined_pointer   worker calls an address that only one way there made;
 *   nested           leaf, which the handler calls, unmasks the interrupts;
 *   nested_register  leaf does so from a register;
 *   trap_return      leaf writes the place that a trap returns to;
 *   returns_elsewhere leaf returns to an address in another register;
 *   returns_stored   leaf returns to an address that it stored to the stack;
 *   returns_pushed   leaf pushes such an address and returns by the pop;
 *   returns_behind   leaf returns to the place behind its own call;
 *   returns_from_trap leaf, which the handler calls, returns as a handler does;
 *   returns_from_call the handler returns as a function does;
 *   returns_by_table the handler goes on to deep, which a table names;
 *   returns_on_own   the exception's handler goes on to alone from its own stack;
 *   leaves_by_table  the exception's handler goes on from its own stack to deep, which a
 *                    table names;
 *   returns_unsaved  leaf, which has a switch, jumps through a pointer, its return
 *                    address lost;
 *   called_handler   worker calls the handler;
 *   below_stack      leaf stores below what it took of the stack;
 *   other_link       worker calls leaf with the return address in t0;
 *   breakpoint       leaf calls deep behind a breakpoint;
 *   pops_more        leaf releases more of the stack than it took;
 *   growing          worker takes more of the stack each time round a loop;
 *   runs_on          the handler ends without a return;
 *   word_in_code     a word of data stands inside worker;
 *   wrong_stack      the exception's handler takes the top of another stack;
 *   no_stack         the exception's handler sets no stack pointer;
 *   one_way_stack    the exception's handler sets the stack pointer on one way alone;
 *   shared_stack     the exception's handler uses the stack that the exception came on;
 *   late_stack       the exception's handler stores to the stack before it sets it;
 *   inside           worker calls the middle of leaf;
 *   made_within      worker makes the address of a function of its own section, which
 *                    the assembler does alone;
 *   named_place      a word holds the address of a named place inside worker;
 *   stray_code       a jump stands behind leaf, in no function;
 *   short_table      the table of traps has no jump for the external interrupt;
 *   global_pointer   the link has a global pointer.
 */

#if defined(SMLM_SEED_biased_table) || defined(SMLM_SEED_far_field) || \
    defined(SMLM_SEED_returns_unsaved) || defined(SMLM_SEED_returns_by_table) || \
    defined(SMLM_SEED_leaves_by_table)
#define	LEAF_HAS_SWITCH
#endif

	.option	norelax

/* A function in a section of its own. */
	.macro	function name, section=.text
	.section \section\().\name, "ax", @progbits
	.type	\name, @function
\name:
	.endm

	.macro	end name
	.size	\name, . - \name
	.endm

/* Notes a function's frame, as the compiler does. */
	.macro	recorded name, frame
	end	\name
	.section .stack_sizes, "", @progbits
	.word	\name
	.uleb128 \frame
	.endm

/* Goes on to a function that the table jumps names. */
	.macro	jump_by_table
	lui	a5, %hi(jumps)
	addi	a5, a5, %lo(jumps)
	sh2add	a5, a0, a5
	lw	a5, 0(a5)
	jr	a5
	.endm

	.globl	reset
	function reset
	la	sp, stack_top
	la	t0, traps
	csrw	mtvec, t0
	j	start
	end	reset

	function traps
	.option	push
	.option	norvc
	j	exception
#if defined(SMLM_SEED_short_table)
	.rept	7
#else
	.rept	11
#endif
	j	interrupt
	.endr
	.option	pop
	end	traps

	function exception
#if defined(SMLM_SEED_late_stack)
	sw	a0, 0(sp)
#endif
#if defined(SMLM_SEED_wrong_stack)
	la	sp, stack_top
#elif defined(SMLM_SEED_one_way_stack)
	bnez	a0, 1f
	la	sp, trap_stack_top
1:
#elif !defined(SMLM_SEED_no_stack) && !defined(SMLM_SEED_shared_stack)
	la	sp, trap_stack_top
#endif
	addi	sp, sp, -32
	jal	leaf
#if defined(SMLM_SEED_no_stack) || defined(SMLM_SEED_shared_stack)
	j	.
#elif defined(SMLM_SEED_leaves_by_table)
	jump_by_table
#elif defined(SMLM_SEED_returns_on_own)
	j	alone
#else
	j	halt
#endif
	end	exception

	function halt
	j	halt
	recorded halt, 0

	function interrupt
	addi	sp, sp, -64
	sw	ra, 60(sp)
	csrrci	s0, mstatus, 8
	jal	leaf
	andi	s0, s0, 8
	csrs	mstatus, s0
	lw	ra, 60(sp)
	addi	sp, sp, 64
#if defined(SMLM_SEED_returns_by_table)
	jump_by_table
#elif defined(SMLM_SEED_returns_from_call)
	ret
#elif !defined(SMLM_SEED_runs_on)
	mret
#endif
	end	interrupt

	function start
	cm.push	{ra}, -16
	jal	worker
	call	far
	cm.popret {ra}, 16
	recorded start, 16

	function worker
	cm.push	{ra, s0}, -16
	addi	sp, sp, -32
	jal	leaf
#if defined(SMLM_SEED_variable_frame)
	sub	sp, sp, a0
#elif defined(SMLM_SEED_made_high)
	lui	a5, %hi(alone)
	addi	a5, a5, %lo(alone)
#elif defined(SMLM_SEED_made_near)
	la	a5, alone
#elif defined(SMLM_SEED_called_handler)
	jal	interrupt
#elif defined(SMLM_SEED_other_link)
	jal	t0, leaf
#elif defined(SMLM_SEED_pointer_call)
	jalr	a5
#elif defined(SMLM_SEED_joined_pointer)
	beqz	a0, 1f
	lui	a5, 0x20000
1:	jalr	a5
#elif defined(SMLM_SEED_growing)
1:	addi	sp, sp, -16
	bnez	a0, 1b
#elif defined(SMLM_SEED_made_within)
	la	a5, within
#elif defined(SMLM_SEED_named_place)
place:
#elif defined(SMLM_SEED_word_in_code)
	j	1f
	.word	0x00008067
1:
#elif defined(SMLM_SEED_inside)
	jal	leaf + 2
#endif
	addi	sp, sp, 32
	cm.popret {ra, s0}, 16
#if defined(SMLM_SEED_short_record)
	recorded worker, 64
#else
	recorded worker, 48
#endif
#if defined(SMLM_SEED_made_within)
	.section .text.worker
	.type	within, @function
within:
	ret
	end	within
#endif

	function far, .once
	cm.push	{ra}, -16
	li	a0, -620
	sh3add	sp, a0, sp
	call	leaf
#if defined(SMLM_SEED_far_recursion)
	call	start
#endif
	lui	a0, 1
	addi	a0, a0, 864
	add	sp, sp, a0
	cm.popret {ra}, 16
	recorded far, 4976

	function leaf
#if defined(LEAF_HAS_SWITCH)
	bnez	a0, 2f
	lui	a5, %hi(.LJTI0_0)
	addi	a5, a5, %lo(.LJTI0_0)
	sh2add	a5, a0, a5
	lw	a5, 0(a5)
	jr	a5
.Lcase:
	ret
2:
#endif
#if defined(SMLM_SEED_biased_table)
	beqz	a1, 3f
	lui	a5, %hi(jumps)
	addi	a5, a5, %lo(jumps)
	sh2add	a5, a0, a5
	lw	a5, -8(a5)
	jr	a5
#elif defined(SMLM_SEED_far_field)
	beqz	a1, 3f
	lui	a5, 1
	add	a5, a5, a0
	lw	a5, 0(a5)
	jr	a5
#elif defined(SMLM_SEED_returns_unsaved)
	beqz	a1, 3f
	jal	alone
	lw	a5, 0(a0)
	jr	a5
#elif defined(SMLM_SEED_returns_pushed)
	mv	ra, a0
#endif
3:	cm.push	{ra}, -16
#if defined(SMLM_SEED_nested)
	csrsi	mstatus, 8
#elif defined(SMLM_SEED_nested_register)
	csrs	mstatus, a0
#elif defined(SMLM_SEED_trap_return)
	csrw	mepc, a0
#elif defined(SMLM_SEED_held_pointer)
	jr	a5
#elif defined(SMLM_SEED_breakpoint)
	ebreak
	jal	deep
#elif defined(SMLM_SEED_below_stack)
	sw	a0, -2000(sp)
#elif defined(SMLM_SEED_held_jump)
	j	alone
#elif defined(SMLM_SEED_returns_stored)
	sw	a0, 12(sp)
#elif defined(SMLM_SEED_returns_behind)
	jal	alone
	addi	sp, sp, 16
	ret
#elif defined(SMLM_SEED_returns_from_trap)
	cm.pop	{ra}, 16
	mret
#elif defined(SMLM_SEED_returns_elsewhere)
	cm.pop	{ra}, 16
	mv	ra, a0
	ret
#elif defined(SMLM_SEED_pops_more)
	addi	sp, sp, 16
#endif
	cm.popret {ra}, 16
	recorded leaf, 16
#if defined(SMLM_SEED_stray_code)
	.section .text.leaf
	j	alone
#endif

	function deep
	addi	sp, sp, -2048
	addi	sp, sp, 2032
	addi	sp, sp, 16
#if defined(SMLM_SEED_pointer_jump)
	jr	a5
#endif
	ret
	recorded deep, 2048

	function alone
	ret
	recorded alone, 0

#if defined(LEAF_HAS_SWITCH)
	.section .rodata, "a", @progbits
	.balign	4
.LJTI0_0:
	.word	.Lcase
	.type	jumps, @object
jumps:
	.word	deep
	.size	jumps, . - jumps
#endif

	.data
	.word	0
#if defined(SMLM_SEED_held_in_data)
	.word	alone
#elif defined(SMLM_SEED_named_place)
	.word	place
#endif

#if defined(SMLM_SEED_global_pointer)
	.globl	__global_pointer$
	.set	__global_pointer$, 0x80100800
#endif
