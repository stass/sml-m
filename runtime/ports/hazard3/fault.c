/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test firmware on a Hazard3 says of an exception, in the place of the entry
 * that ends the firmware without a word (trap.S), over the port's part of the record
 * (../arm-m/fault.h): the cause, the place and the stack pointer there, and not the
 * address that a load or a store missed, which this core does not give.
 *
 * SMLM_PORT_STACK_TOP is the top of the main stack, which the entry takes again: what
 * was there is not returned to.  So a stack's overrun has room to be said, and an
 * exception while it is said begins again, until the watchdog ends it.
 */

#include <stddef.h>
#include <stdint.h>

#include "fault.h"

#define NAME(symbol)	NAME_OF(symbol)
#define NAME_OF(symbol)	#symbol

[[noreturn]] void	smlm_hazard3_fault(uint32_t cause, uint32_t pc,
			    uint32_t stack);

__asm__ (
"	.section .text.smlm_hazard3_said_exception, \"ax\", @progbits\n"
"	.option push\n"
"	.option norelax\n"
"	.globl	smlm_hazard3_exception\n"
"	.type	smlm_hazard3_exception, @function\n"
"smlm_hazard3_exception:\n"
"	mv	a2, sp\n"
"	la	sp, " NAME(SMLM_PORT_STACK_TOP) "\n"
"	csrr	a0, mcause\n"
"	csrr	a1, mepc\n"
"	tail	smlm_hazard3_fault\n"
"	.size	smlm_hazard3_exception, . - smlm_hazard3_exception\n"
"	.option pop\n"
"	.text\n");

static void
say_word(const char *name, uint32_t value)
{
	char text[32];
	size_t at = 0;

	while (*name != '\0' && at < sizeof(text) - 9)
		text[at++] = *name++;
	for (uint32_t shift = 32; shift > 0; shift -= 4)
		text[at++] = "0123456789abcdef"[value >> (shift - 4) & 0xfu];
	text[at] = '\0';
	smlm_fault_say(text);
}

void
smlm_hazard3_fault(uint32_t cause, uint32_t pc, uint32_t stack)
{
	/* The exceptions that a firmware can raise, by the numbers of the RISC-V. */
	static const char *const names[] = {
		[0] = "a jump off an instruction",
		[1] = "no code there",
		[2] = "no instruction",
		[3] = "a breakpoint",
		[4] = "a load off its alignment",
		[5] = "a load refused",
		[6] = "a store off its alignment",
		[7] = "a store refused",
	};

	smlm_fault_begin();
	say_word("fault: cause ", cause);
	if (cause < sizeof(names) / sizeof(names[0]))
		smlm_fault_say(names[cause]);
	say_word("fault: at ", pc);
	say_word("fault: stack ", stack);
	smlm_fault_lines();
	smlm_fault_end();
}

[[gnu::weak]] void
smlm_fault_lines(void)
{
}
