/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the two modes of the ready-made firmware share, and the normal one, which
 * reaches nothing that writes the slot.
 */

#ifndef SMLM_ZEPHYR_SERVE_H
#define	SMLM_ZEPHYR_SERVE_H

#include <stddef.h>
#include <stdint.h>

#include "report.h"
#include "restart.h"
#include "smlm_zephyr.h"
#include "start.h"

/* The firmware's identity line, a string. */
extern const char	smlm_ready_identity[];

/* So many milliseconds in ticks of the kernel's, not fewer. */
enum { SMLM_READY_MS_PER_S = 1000 };

static inline uint64_t
smlm_ready_ticks(uint64_t ms)
{
	return ((ms * smlm_zephyr_tick_hz + SMLM_READY_MS_PER_S - 1) /
	    SMLM_READY_MS_PER_S);
}

/* The first of two times. */
static inline uint64_t
smlm_ready_earlier(uint64_t a, uint64_t b)
{
	return (a < b ? a : b);
}

/* Waits for that time, for the doorbell or for the watchdog's next feed. */
void	smlm_ready_idle(uint64_t until);

/* The firmware's own failure, which ends in the watchdog's reset. */
[[noreturn]] void	smlm_ready_fail(void);

/*
 * Runs the program of this start and reports on the slot's, for good.  number is
 * that of the command whose result this start says, or SMLM_SLOT_NO_NUMBER.  Where the
 * loader is in the chip's ROM there is neither, and restart is null.
 */
[[noreturn]] void	smlm_ready_serve(const smlm_restart_t *restart,
			    uint32_t number);

/*
 * The console's next bytes in that mode, on a board whose slot is in flash, wherever the
 * console brings them.
 */
void	smlm_ready_serve_received(const uint8_t *bytes, size_t count);

#ifdef SMLM_ZEPHYR_ROM_LOADER
/*
 * What this start found in the slot, of which it has not read anything before, and in
 * *why, zero before, what keeps it from a program.
 */
smlm_ready_start_t	smlm_ready_rom_start(smlm_ready_withheld_t *why);
#endif

#endif /* !SMLM_ZEPHYR_SERVE_H */
