/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses of the board that a page draws, with what is on its lines:
 * a DHT11 or a DHT22 (dht.h), or nothing, and then the wire stays high but for the pulse.
 * It is the recorder that the rows of the board's own table name (ports/rp2/recorder.h),
 * under the kind's driver (pulse.h).
 *
 * Nothing interrupts a run.  A turn ends on the caller's clock when it would on the
 * board's, and the program is told of it by the first smlm_page_pulses_serve() behind
 * that.  No pad shows the pulse.
 */

#ifndef SMLM_PAGE_PULSES_H
#define	SMLM_PAGE_PULSES_H

#include <stdint.h>

#include "dht.h"

/*
 * Puts the sensor on the line at the GPIO pin, below SMLM_PINS, which reads what a hand
 * has not moved yet (spec/page); it stays there until smlm_page_pulses_end().
 */
void		smlm_page_pulses_put(uint32_t pin, smlm_dht_t sensor);

/* A hand has set what, a member of smlm_page_takes_t, of the sensor at the pin. */
void		smlm_page_pulses_set(uint32_t pin, uint32_t what, int32_t value);

/* When the turn that is under way ends, or SMLM_NEVER without one. */
uint64_t	smlm_page_pulses_due(void);

/* Reports the turn that is over now, behind which the next begins. */
void		smlm_page_pulses_serve(uint64_t now);

/*
 * The program is at its end and its devices are reset: ends the turn that is still
 * under way, behind which nothing here leads into the program's memory, and takes the
 * sensors off.
 */
void		smlm_page_pulses_end(void);

#endif /* !SMLM_PAGE_PULSES_H */
