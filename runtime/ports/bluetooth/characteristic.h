/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A Bluetooth characteristic on every port: a value of a few bytes that a phone
 * and a program both read and write, the count of the phone's writes, and the
 * debt of telling a phone that asked to be told.
 *
 * Three contexts meet here: the engine's thread, in the functions of a program's
 * operations and the reset; the radio stack's, in the callbacks that serve the
 * phone; and the driver's thread, which tells the phone.  Each function has one
 * effect on the state as a whole, before or after that of every other, and none
 * waits for a program or for the radio.
 *
 * The latest value stands, whoever wrote it.  A change that a program makes owes
 * the phone that listens then one attempt to tell it.  Debts merge.  The driver's
 * thread takes a debt together with a copy of the value, and sends from the copy
 * for as long as the radio stack keeps it waiting: nothing that happens here
 * meanwhile changes the copy, and the end of a sending is no event here, so it
 * settles nothing newer.
 */

#ifndef SMLM_CHARACTERISTIC_H
#define	SMLM_CHARACTERISTIC_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_bluetooth.h"
#include "smlmicro.h"

typedef struct smlm_characteristic_value {
	uint32_t	length;
	uint8_t		bytes[SMLM_BLUETOOTH_VALUE_BYTES];
} smlm_characteristic_value_t;

/*
 * A characteristic.  The driver states the first group before the first reset,
 * which brings the rest to its start, and does not change it afterwards.  The
 * second is every context's, under the lock.  The third is the engine thread's:
 * the span that is lent, which is never the value itself.
 */
typedef struct smlm_characteristic {
	uint32_t	most;		/* bytes of a value, 1 to VALUE_BYTES */
	bool		phone_reads;	/* what a phone may do */
	bool		phone_writes;
	bool		phone_listens;
	smlm_characteristic_value_t first;	/* of at most most bytes */
	smlm_ready_t	ready;

	smlm_characteristic_value_t value;
	uint32_t	writes;		/* the phone's, not yet counted */
	uint32_t	listener;	/* the link that is to be told, or 0 */
	bool		owed;

	bool		lent;
	uint8_t		span[SMLM_BLUETOOTH_VALUE_BYTES];
} smlm_characteristic_t;

/*
 * The port's side.  None but the lock waits.
 *
 * lock keeps every other context from running a function of a characteristic until
 * unlock.  In between is at most a comparison and a copy of one value, and no call
 * of the port.  Where all three contexts are threads of one core, it is enough to
 * keep the scheduler from switching.
 *
 * wake has the driver's thread look for debts, if it already runs then once more
 * after that.  ring rings the engine's doorbell, and may come when no engine runs.
 */
void	smlm_bluetooth_lock(void);
void	smlm_bluetooth_unlock(void);
void	smlm_bluetooth_wake(void);
void	smlm_bluetooth_ring(void);

/*
 * The program's side, which the functions of the kind's operations call.
 *
 * smlm_characteristic_lend_value lends a copy of the value as it stands, and
 * smlm_characteristic_returned takes it back.  smlm_characteristic_lend_room lends
 * room for the greatest value; the first count bytes written there become the
 * value by smlm_characteristic_replace, and nothing changes by
 * smlm_characteristic_discard.  A characteristic lends one span at a time: while it
 * does, both openings answer false and lend nothing.
 *
 * smlm_characteristic_count answers the phone's writes since the last count or
 * reset, SMLM_BLUETOOTH_COUNT_MOST for as many or more, and starts anew.
 *
 * smlm_characteristic_reset ends all that a holder has here: the span it is lent,
 * the value, which is the first one again, the count and the debt.  A phone's link
 * and its wish to be told stay.
 */
bool			smlm_characteristic_lend_value(
			    smlm_characteristic_t *characteristic,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_characteristic_returned;
bool			smlm_characteristic_lend_room(
			    smlm_characteristic_t *characteristic,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_characteristic_replace;
smlm_scope_discard_t	smlm_characteristic_discard;
uint32_t		smlm_characteristic_count(
			    smlm_characteristic_t *characteristic);
smlm_device_reset_t	smlm_characteristic_reset;

/* A phone's write as the radio stack hands it over.  bytes is never null. */
typedef struct smlm_characteristic_write {
	const uint8_t	*bytes;
	uint32_t	 count;
	uint32_t	 offset;
	bool		 asks;		/* for an answer */
	bool		 part;		/* of a write in parts */
} smlm_characteristic_write_t;

/*
 * The phone's side, which the radio stack's callbacks call, for any request that
 * a peer can make.  Each answers what the phone is answered.
 *
 * smlm_characteristic_phone_read puts the value from offset on into bytes, as much
 * as there is and room holds, and their number into *count; it touches neither
 * unless it answers that it served.
 *
 * smlm_characteristic_phone_write stores the one form of a write that is served,
 * whole, counts it and signals the program.  It cancels a debt: the value is then
 * the phone's own.  Any other write leaves no trace.
 *
 * smlm_characteristic_phone_listens says who is to be told from now on: a link,
 * by a number that the driver gives each connection anew, or 0 for nobody, as when
 * the subscription or the connection has ended, which the driver says before
 * another link listens.  A debt to another ends with it.
 * A phone that may not listen never does.
 */
smlm_bluetooth_answer_t	smlm_characteristic_phone_read(
			    smlm_characteristic_t *characteristic,
			    uint32_t offset, uint8_t *bytes, uint32_t room,
			    uint32_t *count);
smlm_bluetooth_answer_t	smlm_characteristic_phone_write(
			    smlm_characteristic_t *characteristic,
			    const smlm_characteristic_write_t *write);
void			smlm_characteristic_phone_listens(
			    smlm_characteristic_t *characteristic,
			    uint32_t link);

/* What the driver's thread sends, and the link that it was owed to. */
typedef struct smlm_characteristic_sending {
	smlm_characteristic_value_t	value;
	uint32_t			listener;
} smlm_characteristic_sending_t;

/*
 * The side of the driver's thread: takes the debt with a copy of the value and the
 * link into *sending, or answers false where nothing is owed.  The link may have
 * ended by the time that the copy goes out, and then it goes to nobody.
 */
bool	smlm_characteristic_take_debt(smlm_characteristic_t *characteristic,
	    smlm_characteristic_sending_t *sending);

#endif /* !SMLM_CHARACTERISTIC_H */
