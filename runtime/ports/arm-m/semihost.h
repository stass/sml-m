/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test on a QEMU machine of the M profile asks of it: a line of text,
 * and the end of the run with a status.
 */

#ifndef SMLM_SEMIHOST_H
#define	SMLM_SEMIHOST_H

#include <stdint.h>

/* Semihosting's operations, by the M-profile trap BKPT 0xAB. */
enum {
	SMLM_SYS_WRITE0 = 0x04,
	SMLM_SYS_EXIT_EXTENDED = 0x20,
	SMLM_ADP_APPLICATION_EXIT = 0x20026,
};

static inline void
smlm_semihost(uint32_t operation, const void *argument)
{
	register uint32_t op __asm__("r0") = operation;
	register const void *arg __asm__("r1") = argument;

	__asm__ volatile ("bkpt 0xab" : "+r"(op) : "r"(arg) : "memory");
}

/* Ends the run with status, of which 0 is a pass. */
[[noreturn]] static inline void
smlm_semihost_finish(uint32_t status)
{
	const uint32_t block[2] = { SMLM_ADP_APPLICATION_EXIT, status };

	smlm_semihost(SMLM_SYS_EXIT_EXTENDED, block);
	for (;;)
		;
}

/* Writes a text that ends in a zero byte. */
static inline void
smlm_semihost_write(const char *text)
{
	smlm_semihost(SMLM_SYS_WRITE0, text);
}

#endif /* !SMLM_SEMIHOST_H */
