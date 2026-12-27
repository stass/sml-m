/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The case of closed flash: a write and an erase, in a page of each half, end in a bus
 * fault and leave the page as it was.
 *
 * The seed leaves the lower half open.  That is the half without the Dongle's own
 * loader and its settings, which stay closed; there the write and the erase go through.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "cases.h"
#include "flash_writer.h"

/* The letters. */
enum {
	WRITE_LOWER = 'a',
	ERASE_LOWER,
	WRITE_UPPER,
	ERASE_UPPER,
};

const char smlm_case_name[] = "flash";

void
smlm_case_begin(uint32_t step)
{
	switch (step) {
	case WRITE_LOWER:
		smlm_rehearsal_write_lower();
		break;
	case ERASE_LOWER:
		smlm_rehearsal_erase_lower();
		break;
	case WRITE_UPPER:
		smlm_rehearsal_write_upper();
		break;
	case ERASE_UPPER:
		smlm_rehearsal_erase_upper();
		break;
	default:
		return;
	}
	smlm_rehearsal_end();
}

void
smlm_case_turn(uint32_t step)
{
	ARG_UNUSED(step);
}

smlm_clock_left_t
smlm_case_clock(uint32_t step)
{
	ARG_UNUSED(step);
	return (SMLM_CLOCK_BY_WATCHDOG);
}

void
smlm_case_say(char *text, size_t bytes)
{
	(void)snprintk(text, bytes, " lower=%x upper=%x",
	    *(const volatile uint32_t *)SMLM_REHEARSAL_LOWER_PAGE,
	    *(const volatile uint32_t *)SMLM_REHEARSAL_UPPER_PAGE);
}
