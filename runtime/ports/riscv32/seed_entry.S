/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seeds of the stack bound's reading of the interrupts' entry that lets a higher
 * priority in (hazard3/riscv_code.rb): the core's own reset, table and entries
 * (hazard3/trap.S) over a few handlers, which is only read here, never run.  As it
 * stands (none) the bound accepts it with 352 bytes for the main stack.  The entry
 * takes 80 bytes, and four lines have three handlers: soon, which takes 16 bytes and is
 * the first priority's alone; and late, 48, and later, 64, which share the last, later
 * for two lines.  So the entry stands there twice, with soon and with later behind it,
 * under the start's 112.  The exception's entry takes no stack.
 * SMLM_SEED_<fault> plants one of these:
 *
 *   apart            the handlers late and later have priorities of their own;
 *   shared           each line has a priority of its own, and all have later;
 *   left_open        the entry does not mask the interrupts again;
 *   line_untested    the entry does not ask whether there is a line to serve;
 *   undecoded        an instruction that the disassembler does not know stands in the
 *                    entry;
 *   entered          the start goes on to the entry;
 *   table_at_page    the table of handlers lies at a multiple of 4,096, whose low part the
 *                    entry adds as nothing: accepted as it stands;
 *   state_unread     the entry does not take what the next trap overwrites;
 *   other_table      the port names another table than the entry calls by;
 *   handler_unmasks  a handler masks the interrupts and lets them in again, which changes
 *                    nothing for the entry: accepted as it stands;
 *   exception_unmasks what ends the firmware after an exception lets an interrupt in;
 *   handler_lowers   a handler clears the controller's thresholds;
 *   handler_raises   a handler writes a priority;
 *   handler_returns  a handler clears bits of the place that a trap returns to;
 *   handler_missing  the table of handlers has a word that is no handler.
 */

#define	SMLM_PORT_STACK_TOP	stack_top
#define	SMLM_PORT_RESET		start
#define	SMLM_PORT_FAULT		halt
#define	SMLM_PORT_HANDLERS	handlers

/* An instruction that the entry then lacks. */
#if defined(SMLM_SEED_left_open)
	.macro	csrci register, bits
	.endm
#elif defined(SMLM_SEED_line_untested)
	.macro	bltz line, to
	.endm
#elif defined(SMLM_SEED_state_unread)
	.macro	csrr to, register
	.endm
#elif defined(SMLM_SEED_undecoded)
	.macro	bltz line, to
	.insn	r 0x0b, 0, 0, sp, a0, a0
	.endm
#endif

#include "../hazard3/trap.S"

/* A function in a section of its own, with the frame that a compiler would note. */
	.macro	function name
	.section .text.\name, "ax", @progbits
	.type	\name, @function
\name:
	.endm

	.macro	recorded name, frame
	.size	\name, . - \name
	.section .stack_sizes, "", @progbits
	.word	\name
	.uleb128 \frame
	.endm

	.macro	handler name, frame
	function \name
	addi	sp, sp, -\frame
	addi	sp, sp, \frame
	ret
	recorded \name, \frame
	.endm

	function start
	addi	sp, sp, -112
#if defined(SMLM_SEED_entered)
	addi	sp, sp, 112
	j	smlm_hazard3_interrupt
#endif
1:	j	1b
	recorded start, 112

	function halt
#if defined(SMLM_SEED_exception_unmasks)
	csrsi	mstatus, INTERRUPTS
#endif
1:	j	1b
	recorded halt, 0

	handler	soon, 16
	handler	late, 48

	function later
	addi	sp, sp, -64
#if defined(SMLM_SEED_handler_unmasks)
	csrci	mstatus, INTERRUPTS
	csrsi	mstatus, INTERRUPTS
#elif defined(SMLM_SEED_handler_lowers)
	csrc	meicontext, a0
#elif defined(SMLM_SEED_handler_raises)
	csrw	0xbe3, a0
#elif defined(SMLM_SEED_handler_returns)
	csrc	mepc, a0
#endif
	addi	sp, sp, 64
	ret
	recorded later, 64

	.section .rodata, "a", @progbits
#if defined(SMLM_SEED_table_at_page)
	.balign	4096
#else
	.balign	4
#endif
	.type	handlers, @object
handlers:
#if defined(SMLM_SEED_shared)
	.word	later, later, later, later
#elif defined(SMLM_SEED_handler_missing)
	.word	later, soon, 0, later
#else
	.word	later, soon, late, later
#endif
	.size	handlers, . - handlers

#if defined(SMLM_SEED_other_table)
	.type	others, @object
others:
	.word	later, soon, late, later
	.size	others, . - others
#endif

/* A byte for each line, the first priority the lowest. */
	.type	priorities, @object
priorities:
#if defined(SMLM_SEED_apart)
	.byte	0xc0, 0x00, 0x80, 0xc0
#elif defined(SMLM_SEED_shared)
	.byte	0xc0, 0x00, 0x80, 0x40
#else
	.byte	0xc0, 0x00, 0xc0, 0xc0
#endif
	.size	priorities, . - priorities
