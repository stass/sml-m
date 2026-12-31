/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * An Xtensa core's floating-point modes, its record of a fault, and the look at the
 * engine thread's stack, which this core does not limit.
 */

#include <xtensa_asm2_context.h>
#include <zephyr/kernel.h>

#include "zephyr_core.h"

/*
 * The causes for which the core writes the address that failed: an access that
 * is refused, misaligned or missed, of data or of an instruction.
 */
#define	SMLM_ZEPHYR_CAUSES_WITH_ADDRESS	\
	(BIT(2) | BIT(3) | BIT(9) | BIT_MASK(7) << 12 | BIT(20) |	\
	BIT_MASK(3) << 24 | BIT(28) | BIT(29))

/*
 * What the kernel saves of a thread on the thread's stack, at an interrupt and at a
 * switch: the area of a fixed size, the registers from the fourth on, and the
 * address of the first.
 */
#define	SMLM_ZEPHYR_STACK_CONTEXT	\
	(sizeof(_xtensa_irq_bsa_t) + 12 * sizeof(uint32_t) + sizeof(uint32_t))

/*
 * To nearest, with no exception of the FPU's taken, and none noted yet.  The
 * FPU has no mode that flushes a subnormal or replaces a NaN.
 */
void
smlm_zephyr_float_modes(void)
{
	/* For the bound of the engine thread's stack (thread_stack.rb). */
	GEN_ABSOLUTE_SYM(smlm_zephyr_stack_context, SMLM_ZEPHYR_STACK_CONTEXT);
	GEN_ABSOLUTE_SYM(smlm_zephyr_stack_guard, SMLM_ZEPHYR_STACK_HEADROOM);
	__asm__ volatile (
	    "wur.fcr %0\n\t"
	    "wur.fsr %0"
	    : : "r"(0));
}

/*
 * The frame that the kernel hands its hook begins with the address at which the
 * interrupted thread's registers are saved, on that thread's stack, so the stack
 * pointer was just above them.  For an error that code raised the kernel writes a
 * cause of its own there, above the core's, but not where the stack pointer had
 * left the thread's stack: such an error reads as an illegal instruction, and the
 * record's sp shows why.
 */
void
smlm_zephyr_fault_read(smlm_zephyr_fault_t *fault, const struct arch_esf *esf)
{
	const _xtensa_irq_bsa_t *saved;

	if (esf == NULL) {
		smlm_zephyr_fault_missing(fault, "fault frame");
		return;
	}
	saved = *(const _xtensa_irq_bsa_t *const *)esf;
	smlm_zephyr_fault_word(fault, "fault exccause", saved->exccause);
	if (saved->exccause < 32 &&
	    (BIT(saved->exccause) & SMLM_ZEPHYR_CAUSES_WITH_ADDRESS) != 0)
		smlm_zephyr_fault_word(fault, "fault excvaddr", saved->excvaddr);
	smlm_zephyr_fault_word(fault, "fault pc", saved->pc);
	smlm_zephyr_fault_word(fault, "fault a0", saved->a0);
	smlm_zephyr_fault_word(fault, "fault sp", (uint32_t)(saved + 1));
	smlm_zephyr_fault_word(fault, "fault ps", saved->ps);
}

/* The kernel filled the stack with this before the thread started. */
#define	SMLM_ZEPHYR_STACK_UNWRITTEN	0xaaaaaaaau

BUILD_ASSERT(IS_ENABLED(CONFIG_INIT_STACKS) &&
    !IS_ENABLED(CONFIG_STACK_SENTINEL),
    "the lowest bytes of a stack are filled, and are nothing else's");

void
smlm_zephyr_stack_check(void)
{
	extern const k_tid_t smlmicro;
	const uint32_t *const lowest = (const uint32_t *)smlmicro->stack_info.start;

	for (size_t i = 0; i < SMLM_ZEPHYR_STACK_HEADROOM / sizeof(*lowest); i++)
		if (lowest[i] != SMLM_ZEPHYR_STACK_UNWRITTEN)
			k_panic();
}
