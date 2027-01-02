/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a port gives the code that keeps a board's side of Bluetooth: one lock
 * among the engine's thread, the radio stack's contexts and the driver's
 * thread, a wake of the last, and the engine's doorbell.  None but the lock
 * waits.
 */

#ifndef SMLM_BLUETOOTH_PORT_H
#define	SMLM_BLUETOOTH_PORT_H

/*
 * Keeps every other context from running a function of that code until unlock.
 * In between is at most a copy of one value or of the data, or a look for a few
 * numbers among the few that are remembered, and no call of the port.  Where all these contexts are threads of one core,
 * it is enough to keep the scheduler from switching.
 */
void	smlm_bluetooth_lock(void);
void	smlm_bluetooth_unlock(void);

/*
 * Has the driver's thread look for work, if it already runs then once more
 * after that.
 */
void	smlm_bluetooth_wake(void);

/* Rings the engine's doorbell; it may come when no engine runs. */
void	smlm_bluetooth_ring(void);

#endif /* !SMLM_BLUETOOTH_PORT_H */
