/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board advertises, and the updates by which its radio comes to send
 * it, on every port.
 *
 * What is wanted is the lines that the bindings state and the latest data of
 * the process that holds the device, or no data.  A process and its reset
 * change it at once.  The driver's thread hands the radio's stack what is
 * wanted, whole and from a copy of its own, one update at a time.  An update
 * is outstanding until the stack has taken one with what is wanted now, so the
 * end of an update settles nothing that changed while it was under way.  A
 * refused update can have changed part of what is on the air, so nothing is
 * known of that until a later one is taken.
 */

#ifndef SMLM_ADVERTISEMENT_H
#define	SMLM_ADVERTISEMENT_H

#include <stdbool.h>
#include <stdint.h>

#include "packets.h"
#include "smlmicro.h"

/*
 * The advertisement, of which a board has one.  Its parts are the engine
 * thread's; those of every context, under the port's lock; and the driver's
 * thread's.
 */
typedef struct smlm_advertisement {
	const smlm_advertisement_lines_t *lines;

	bool		lent;
	uint8_t		room[SMLM_BLUETOOTH_DATA_BYTES];

	smlm_advertisement_data_t wanted;
	smlm_advertisement_data_t handed;	/* by the last update */
	bool		taken;		/* that update, by the radio's stack */

	uint64_t	not_before;	/* the next update, in milliseconds */
	smlm_advertisement_packets_t packets;	/* of the last update */
} smlm_advertisement_t;

/*
 * Begins with no data wanted and an update outstanding, the one with which the
 * board starts to advertise.  No other context uses the advertisement yet.
 * The lines are those that a check admitted.  The engine's side reads the most
 * bytes of the data there, which are stated by now, and smlm_advertisement_take
 * alone the rest, which is complete before its first call.  They and what they
 * point to stay as they are from then on.
 */
void	smlm_advertisement_begin(smlm_advertisement_t *advertisement,
	    const smlm_advertisement_lines_t *lines);

/*
 * The engine's side: the functions of the kind's fill and the reset.
 *
 * smlm_advertisement_lend_room lends as much room as the data may have, or
 * answers false and lends nothing while room is lent already.
 * smlm_advertisement_accept follows it and makes the first count bytes the
 * data, whole; smlm_advertisement_discard follows it and changes nothing.
 * smlm_advertisement_reset withdraws the data, and the room that is lent.
 */
bool			smlm_advertisement_lend_room(
			    smlm_advertisement_t *advertisement,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_advertisement_accept;
smlm_scope_discard_t	smlm_advertisement_discard;
smlm_device_reset_t	smlm_advertisement_reset;

/*
 * The thread's side, now being a time in milliseconds that never goes back.
 *
 * smlm_advertisement_take answers the packets of an update that is due, which
 * stay as they are until the next is taken.  The thread hands them to the
 * radio's stack, which can wait, and reports once by smlm_advertisement_ended
 * whether the stack took all of them; then it takes again.  With no update due
 * the answer is null, and the thread waits to be woken, or until *again, which
 * is SMLM_NEVER unless a refused update is to be tried again.
 *
 * smlm_advertisement_stopped says, between two updates, that the board no longer
 * advertises: whatever the stack took before, an update is outstanding.
 */
const smlm_advertisement_packets_t	*smlm_advertisement_take(
				    smlm_advertisement_t *advertisement,
				    uint64_t now, uint64_t *again);
void	smlm_advertisement_ended(smlm_advertisement_t *advertisement,
	    bool taken, uint64_t now);
void	smlm_advertisement_stopped(smlm_advertisement_t *advertisement);

/* Whether an update is outstanding, for a report, in any context. */
bool	smlm_advertisement_outstanding(smlm_advertisement_t *advertisement);

#endif /* !SMLM_ADVERTISEMENT_H */
