/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The doorbell and the idle of a board's own test on a host, whose sleep passes by looks at
 * the clock of the test's model.
 */

#ifndef SMLM_BOARD_IDLE_H
#define	SMLM_BOARD_IDLE_H

/* The driver rings the doorbell. */
void	board_idle_rung(void);

#endif /* !SMLM_BOARD_IDLE_H */
