/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Why the program that carries smlm's lines to the watch over Bluetooth ended: its
 * exit status, for that program, which gives it, and for smlm, which has the words.
 */

#ifndef SMLM_WATCH_END_H
#define SMLM_WATCH_END_H

typedef enum watch_end {
	WATCH_END_CLOSED = 0,	/* smlm closed it */
	WATCH_END_FAILED = 1,	/* and any other status */
	WATCH_END_REFUSED = 10,	/* the system does not let it use Bluetooth */
	WATCH_END_OFF = 11,	/* Bluetooth is switched off, or there is none */
	WATCH_END_NONE = 12,	/* no watch waited for a program */
	WATCH_END_SEVERAL = 13,	/* more than one did */
	WATCH_END_GONE = 14,	/* the watch did not come back */
} watch_end_t;

#endif /* !SMLM_WATCH_END_H */
