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

#include "restart.h"

/* The firmware's identity line, a string. */
extern const char	smlm_ready_identity[];

/* Waits for that time, for the doorbell or for the watchdog's next feed. */
void	smlm_ready_idle(uint64_t until);

/* The firmware's own failure, which ends in the watchdog's reset. */
[[noreturn]] void	smlm_ready_fail(void);

/*
 * Runs the program of this start and reports on the slot's, for good.  number is
 * that of the command whose result this start says, or SMLM_SLOT_NO_NUMBER.
 */
[[noreturn]] void	smlm_ready_serve(const smlm_restart_t *restart,
			    uint32_t number);

/* The console's next bytes in that mode, wherever the console brings them. */
void	smlm_ready_serve_received(const uint8_t *bytes, size_t count);

#endif /* !SMLM_ZEPHYR_SERVE_H */
