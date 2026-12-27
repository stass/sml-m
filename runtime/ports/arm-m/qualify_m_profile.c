/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 */

/*
 * The firmware that qualifies the floating-point helpers on a QEMU machine of the
 * M profile.  It reports over semihosting and ends the run with status 0 when
 * every row matched, 1 when one did not, and 2 on a fault.  It has no writable
 * static data, so reset initializes nothing.
 */

#include <stddef.h>
#include <stdint.h>

#include "qualify_float_helpers.h"
#include "semihost.h"

/* What the linker script places. */
extern uint32_t smlm_qualify_stack_top[];

void
smlm_qualify_write(const char *text)
{
	smlm_semihost_write(text);
}

/*
 * On a core with an FPU, which reset leaves disabled, full access to it
 * for the privileged code this firmware runs as: the coprocessor access
 * control register's fields for CP10 and CP11, then the barriers after
 * which the next instruction may use the FPU.  A build whose run-time
 * library was compiled for that FPU may use it inside a helper.
 */
static void
enable_fpu(void)
{
#if defined(__ARM_FP)
	volatile uint32_t *const cpacr = (volatile uint32_t *)0xE000ED88u;

	*cpacr |= UINT32_C(0xF) << 20;
	__asm__ volatile ("dsb\n\tisb" ::: "memory");
#endif
}

[[noreturn]] void smlm_qualify_reset(void);
[[noreturn]] void smlm_qualify_fault(void);

[[noreturn]] void
smlm_qualify_reset(void)
{
	enable_fpu();
#ifdef SMLM_QUALIFY_SEED_FAULT
	/* The seed: a fault where a helper runs, which must end with status 2. */
	__asm__ volatile ("udf #0");
#endif
	smlm_semihost_finish(smlm_qualify_helpers() ? 0 : 1);
}

/* Any other exception: a fault in a helper or here. */
[[noreturn]] void
smlm_qualify_fault(void)
{
	smlm_semihost_write("fault\n");
	smlm_semihost_finish(2);
}

typedef void (*vector_t)(void);

/*
 * The vector table: the initial stack pointer, reset, and the system
 * exceptions of Armv6-M, NMI and HardFault.  A core of a later architecture
 * (Armv7-M, Armv8-M) escalates its configurable faults, which reset leaves disabled, to
 * HardFault; the core takes no interrupt, since none is enabled.
 */
[[gnu::section(".vectors"), gnu::used]]
static const vector_t smlm_qualify_vectors[16] = {
	[0] = (vector_t)(uintptr_t)smlm_qualify_stack_top,
	[1] = smlm_qualify_reset,
	[2] = smlm_qualify_fault,
	[3] = smlm_qualify_fault,
	[11] = smlm_qualify_fault,		/* SVCall */
	[14] = smlm_qualify_fault,		/* PendSV */
	[15] = smlm_qualify_fault,		/* SysTick */
};
