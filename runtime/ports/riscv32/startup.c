/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Reset, traps, the console and the end of a run.
 *
 * The assembly here is what C cannot say: reset gives the stack pointer its
 * value, the trap vector is a table of jumps, and an exception takes a stack of
 * its own before anything is stored, so one raised by the main stack's end
 * cannot fault again on that stack.  An interrupt's entry is the compiler's, on
 * the stack of what it interrupts, and no interrupt nests.
 *
 * Reset first closes the range below the stack: a region of the memory
 * protection unit with no permission, locked, which is what applies it to
 * machine mode, where all of the firmware runs.  A frame that crosses the end
 * of the stack faults at its first store instead of writing below it.
 *
 * Every exception, and an interrupt that the port does not enable, writes what
 * happened to the console and ends the run with SMLM_VIRT_EXIT_FAULT.
 */

#include <stddef.h>
#include <stdint.h>

#include "virt.h"

extern uint8_t smlm_virt_guard_start[];
extern uint32_t smlm_virt_data_load[];
extern uint32_t smlm_virt_data_start[];
extern uint32_t smlm_virt_data_end[];
extern uint32_t smlm_virt_bss_start[];
extern uint32_t smlm_virt_bss_end[];
extern uint8_t smlm_virt_fast_start[];
extern uint8_t smlm_virt_fast_end[];
extern uint8_t smlm_virt_normal_start[];
extern uint8_t smlm_virt_normal_end[];

/* The machine's serial port: data, and line status with its empty bit. */
#define	smlm_virt_uart_data	((volatile uint8_t *)0x10000000u)
#define	smlm_virt_uart_status	((volatile uint8_t *)0x10000005u)
/* A word written here ends the machine: a status in its high half. */
#define	smlm_virt_finisher	((volatile uint32_t *)0x00100000u)

enum {
	UART_STATUS_EMPTY = 1u << 5,
	FINISHER_PASS = 0x5555,
	FINISHER_FAIL = 0x3333,
	GUARD_BYTES = 1u << 20,		/* virt.ld leaves as much */
	PMP_NAPOT = 3u << 3,
	PMP_LOCK = 1u << 7,
};

[[noreturn]] void	smlm_virt_start(void);
[[noreturn]] void	smlm_virt_fault(uint32_t cause, uint32_t pc,
			    uint32_t value);

/*
 * The vector: an exception enters at its first jump, the interrupt of a number
 * at the jump of that number, and the machine timer's is number 7.
 */
__asm__ (
"	.section .text.smlm_virt_vector, \"ax\", @progbits\n"
"	.option push\n"
"	.option norvc\n"
"	.option norelax\n"
"	.balign 64\n"
"smlm_virt_vector:\n"
"	.rept 7\n"
"	j	smlm_virt_exception\n"
"	.endr\n"
"	j	smlm_virt_timer_irq\n"
"	.rept 8\n"
"	j	smlm_virt_exception\n"
"	.endr\n"
"	.option pop\n"
"smlm_virt_exception:\n"
"	la	sp, smlm_virt_trap_stack_top\n"
"	csrr	a0, mcause\n"
"	csrr	a1, mepc\n"
"	csrr	a2, mtval\n"
"	j	smlm_virt_fault\n"
"	.section .text.smlm_virt_reset, \"ax\", @progbits\n"
"	.globl	smlm_virt_reset\n"
"smlm_virt_reset:\n"
"	csrw	mie, zero\n"
"	la	sp, smlm_virt_stack_top\n"
"	la	t0, smlm_virt_vector\n"
"	ori	t0, t0, 1\n"
"	csrw	mtvec, t0\n"
"	j	smlm_virt_start\n"
"	.text\n");

/*
 * The seed SMLM_VIRT_SEED_UNLOCKED_GUARD leaves the region to the modes that
 * the firmware never runs in.
 */
static void
close_guard(void)
{
	uint32_t region = (uint32_t)(uintptr_t)smlm_virt_guard_start >> 2 |
	    (GUARD_BYTES / 8 - 1);
	uint32_t closed = PMP_NAPOT | PMP_LOCK;

#ifdef SMLM_VIRT_SEED_UNLOCKED_GUARD
	closed = PMP_NAPOT;
#endif
	__asm__ volatile ("csrw pmpaddr0, %0" : : "r"(region));
	__asm__ volatile ("csrw pmpcfg0, %0" : : "r"(closed));
}

void
smlm_virt_start(void)
{
	close_guard();
	for (uint32_t *from = smlm_virt_data_load, *to = smlm_virt_data_start;
	    to < smlm_virt_data_end; )
		*to++ = *from++;
	for (uint32_t *to = smlm_virt_bss_start; to < smlm_virt_bss_end; )
		*to++ = 0;
	smlm_virt_quiesce();
	smlm_virt_unmask(UINT32_MAX);
	smlm_virt_exit(smlm_virt_main());
}

void
smlm_virt_exit(int status)
{
	*smlm_virt_finisher = status == 0 ? FINISHER_PASS :
	    (uint32_t)status << 16 | FINISHER_FAIL;
	for (;;)
		__asm__ volatile ("wfi");
}

void
smlm_virt_fault(uint32_t cause, uint32_t pc, uint32_t value)
{
	smlm_virt_puts("fault: cause ");
	smlm_virt_put_hex(cause);
	smlm_virt_puts(" at ");
	smlm_virt_put_hex(pc);
	smlm_virt_puts(" value ");
	smlm_virt_put_hex(value);
	smlm_virt_puts("\n");
	smlm_virt_exit(SMLM_VIRT_EXIT_FAULT);
}

void
smlm_virt_write(const char *text, size_t length)
{
	for (size_t i = 0; i < length; i++) {
		while ((*smlm_virt_uart_status & UART_STATUS_EMPTY) == 0)
			;
		*smlm_virt_uart_data = (uint8_t)text[i];
	}
}

void
smlm_virt_puts(const char *text)
{
	size_t length = 0;

	while (text[length] != '\0')
		length++;
	smlm_virt_write(text, length);
}

void
smlm_virt_put_hex(uint32_t value)
{
	for (uint32_t shift = 32; shift > 0; shift -= 4)
		smlm_virt_write(&"0123456789abcdef"[value >> (shift - 4) & 0xf],
		    1);
}

smlm_virt_arena_t
smlm_virt_arenas(void)
{
	return ((smlm_virt_arena_t){
		.fast = smlm_virt_fast_start,
		.fast_bytes = (size_t)(smlm_virt_fast_end -
		    smlm_virt_fast_start),
		.normal = smlm_virt_normal_start,
		.normal_bytes = (size_t)(smlm_virt_normal_end -
		    smlm_virt_normal_start),
	});
}
