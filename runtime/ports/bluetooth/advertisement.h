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
 * wanted, whole and from a copy that nothing else writes, one update at a
 * time.  An update is outstanding until the stack has taken one with what is
 * wanted now, so the end of an update settles nothing that changed while it was under way.  A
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
 * The data of the advertisement's device, which a board has where a binding states
 * one.  Its parts are stated once; the engine thread's; and those of every context,
 * under the port's lock.
 */
typedef struct smlm_advertisement {
	uint32_t	most;		/* bytes of the data */

	bool		lent;
	uint8_t		room[SMLM_BLUETOOTH_DATA_BYTES];

	smlm_advertisement_data_t wanted;
	smlm_advertisement_data_t handed;	/* by the last update */
} smlm_advertisement_t;

/*
 * The advertising of a board, with a device or without one.  A board without
 * advertises too, and no data is ever wanted of it.
 */
typedef struct smlm_advertising {
	smlm_advertisement_t *advertisement;	/* null without a device */
	bool		taken;		/* the last update, by the radio's stack */
	uint64_t	not_before;	/* the next one, in milliseconds */
} smlm_advertising_t;

/*
 * The device begins with no data wanted, the most that it may have being at most
 * SMLM_BLUETOOTH_DATA_BYTES.  The advertising begins with an update outstanding, the
 * one with which the board starts to advertise.  No other context uses either yet.
 */
void	smlm_advertisement_begin(smlm_advertisement_t *advertisement,
	    uint32_t most);
void	smlm_advertising_begin(smlm_advertising_t *advertising,
	    smlm_advertisement_t *advertisement);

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
 * smlm_advertising_take answers the data of an update that is due, a copy that
 * stays as it is until the next is taken.  The thread hands the packets with it to
 * the radio's stack, which can wait, and reports once by smlm_advertising_ended
 * whether the stack took all of them; then it takes again.  With no update due
 * the answer is null, and the thread waits to be woken, or until *again, which
 * is SMLM_NEVER unless a refused update is to be tried again.
 *
 * smlm_advertising_stopped says, between two updates, that the board no longer
 * advertises: whatever the stack took before, an update is outstanding.
 */
const smlm_advertisement_data_t	*smlm_advertising_take(
				    smlm_advertising_t *advertising,
				    uint64_t now, uint64_t *again);
void	smlm_advertising_ended(smlm_advertising_t *advertising, bool taken,
	    uint64_t now);
void	smlm_advertising_stopped(smlm_advertising_t *advertising);

/* Whether an update is outstanding, for a report, in any context. */
bool	smlm_advertising_outstanding(smlm_advertising_t *advertising);

#endif /* !SMLM_ADVERTISEMENT_H */
