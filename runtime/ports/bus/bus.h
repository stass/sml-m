/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A bus that several clients share, on every port: whose turn it is, what
 * each client has of its operation, the bound on its time, and the end of a
 * holder.  A bus driver adds a start, an abort and one report for each start.
 *
 * A client is a device that a process holds, or native code of the firmware.
 * It has one operation at a time: what it sends is written into the client's
 * own bytes, and what comes back is read there.  Accepting it is what puts it
 * in line for the bus, never the writing before, so a client that dawdles
 * over its bytes delays nobody.  Clients have their turns in the order of
 * acceptance, each waiting for at most one operation of every other.  An
 * accepted operation has one outcome within the bus's bounds, which is kept
 * until it is taken or the client is reset.  Nothing starts on the hardware
 * before it has reported the end of the operation before, also where that one
 * has been answered or its holder is gone.
 */

#ifndef SMLM_BUS_H
#define	SMLM_BUS_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"

typedef struct smlm_bus smlm_bus_t;
typedef struct smlm_bus_client smlm_bus_client_t;
typedef struct smlm_bus_driver smlm_bus_driver_t;

/*
 * What an opening answers: that it lent, or why not.  An error of an
 * operation is SMLM_BUS_TIMEOUT or one of the driver's own, which it numbers
 * from SMLM_BUS_DRIVER_ERRORS on.  SMLM_BUS_QUIET is told to native code
 * alone.
 */
enum {
	SMLM_BUS_LENT = 0,
	/* Bytes are lent, or the last operation is not taken or quiet. */
	SMLM_BUS_BUSY,
	/* More is wanted back than the client has bytes for. */
	SMLM_BUS_TOO_LONG,
	/* No outcome is there to take. */
	SMLM_BUS_EMPTY,
	/* No report came in time.  Whether the part acted is not known. */
	SMLM_BUS_TIMEOUT,
	/* The hardware has let go of an operation that timed out. */
	SMLM_BUS_QUIET,
	SMLM_BUS_DRIVER_ERRORS
};

/* What a client has of an operation. */
typedef enum smlm_bus_state {
	SMLM_BUS_IDLE,		/* nothing */
	SMLM_BUS_WAITING,	/* one that waits for its turn */
	SMLM_BUS_RUNNING,	/* one that the hardware works at */
	SMLM_BUS_REPLIED,	/* a reply to take */
	SMLM_BUS_FAILED,	/* an error to take */
	SMLM_BUS_TIMED_OUT,	/* a timeout to take, the hardware not quiet */
	SMLM_BUS_LEAVING,	/* nothing, the hardware not quiet */
	SMLM_BUS_STATES
} smlm_bus_state_t;

/*
 * A client.  A device's configuration states the first group in the storage of its
 * place, and native code that of its own client; part is the driver's, which says
 * where on the bus the client's operations go, and does not change while one
 * is accepted.  A driver reads the second group from a start to its report,
 * and the rest is the bus's alone, which looks at a client only in a call that
 * is handed it or while the client is in its queue.
 *
 * told is for native code, and null for a device: it is called with the
 * answer of each operation, SMLM_BUS_LENT with a reply of count bytes, which
 * stay until the next is written, and with SMLM_BUS_QUIET once a timeout is
 * no longer in the way of another start.  It is called in the driver's or the
 * timer's context, under the lock, and calls no function of the bus.  Native
 * code may call those from any other context that the lock excludes.
 */
struct smlm_bus_client {
	smlm_bus_t	*bus;
	uint8_t		*bytes;
	smlm_ready_t	*ready;		/* null for native code */
	void		(*told)(smlm_bus_client_t *client, uint32_t answer);
	uint32_t	 size;		/* of bytes */
	uint32_t	 part;

	uint32_t	 count;		/* bytes to send, then of the reply */
	uint32_t	 wanted;	/* bytes to receive, at most size */

	uint64_t	 deadline;
	smlm_bus_client_t *next;	/* the one behind it in the queue */
	uint32_t	 error;		/* of FAILED and TIMED_OUT */
	smlm_bus_state_t state;
	bool		 lent;
};

/*
 * A bus: its driver and two bounds in ticks, which a board states, and the
 * queue of the clients that wait or are at the hardware, linked by next in the
 * order of acceptance.  first is the one at the hardware.  Where the bus is
 * quiet it is null, and the bus knows no client.  Behind the bounds a board
 * leaves a bus cleared.
 *
 * turn_bound is the longest that an operation is at the hardware before it is
 * aborted, and answer_bound the longest from its acceptance to its answer,
 * the wait for the turn included.  With answer_bound at least as many times the
 * sum of turn_bound and the time from there to the report of the abort as the
 * bus has clients, every operation has its whole time at the hardware, whatever
 * the parts of the other clients do.
 */
struct smlm_bus {
	const smlm_bus_driver_t	*driver;
	uint32_t		 turn_bound;
	uint32_t		 answer_bound;
	smlm_bus_client_t	*first;
};

/*
 * The driver's and the port's side.  None of these calls a function of the
 * bus, but for the unlock of a driver without interrupts, which may make the
 * transfer that was started and report it; and none but lock waits.  The first three are called under the lock.
 *
 * start begins the client's operation: count of its bytes go to its part, and
 * then wanted bytes come back into the same place.  The driver reports its
 * end once, from its handler or thread, by smlm_bus_report, also where it
 * fails at once or is aborted.  When it reports, nothing can touch the
 * client's bytes any more.
 *
 * abort asks the driver to end the operation that it is at, whose report may
 * be on its way already.  It is called at most once for a start.  A driver
 * whose every transfer ends by itself may do nothing there, and the transfer
 * runs to its report.  Where, besides, no operation can last as long as the
 * bus's bounds, its wait for the turn included, alarm may do nothing too.
 *
 * alarm sets the timer of the bus, in place of what it was set to: once the
 * clock reaches at, which may be past, the port calls smlm_bus_expired with
 * the time from the timer's handler or thread.  With SMLM_NEVER it calls
 * nothing, though a handler that is already due may still run.
 *
 * lock keeps every other context from running a function of this bus until
 * unlock, whichever context it is called in: the engine's thread, native
 * code, a handler or a thread that reports or expires.  Where all of them run
 * on one core and handlers alone interrupt, masking those is enough; between
 * threads or cores it is a lock.  before is what lock answered.
 */
struct smlm_bus_driver {
	void		(*start)(smlm_bus_t *bus,
			    const smlm_bus_client_t *client);
	void		(*abort)(smlm_bus_t *bus);
	void		(*alarm)(smlm_bus_t *bus, uint64_t at);
	uint32_t	(*lock)(smlm_bus_t *bus);
	void		(*unlock)(smlm_bus_t *bus, uint32_t before);
};

/*
 * The client's side: the functions of a kind's operations over the client
 * that is the state of a device, and those by which native code starts its
 * own.
 *
 * smlm_bus_lend_room lends all of the client's bytes to write an operation
 * that has wanted bytes come back.  smlm_bus_accept takes the first count of
 * them as the operation, now being the time; it follows a room that was lent,
 * and so does smlm_bus_discard, which starts nothing.
 *
 * smlm_bus_lend_reply lends a reply to read, which smlm_bus_taken takes
 * whole.  An error is answered, and taken, by the opening itself.  No native
 * code calls the two.
 *
 * smlm_bus_reset ends all that the holder of a device has there: what it is
 * lent, an outcome and an operation that waits.  For one that runs it asks for
 * the abort, and the client is busy until the report.
 */
uint32_t		smlm_bus_lend_room(smlm_bus_client_t *client,
			    uint32_t wanted, smlm_lent_t *lent);
void			smlm_bus_accept(smlm_bus_client_t *client,
			    uint32_t count, uint64_t now);
smlm_scope_discard_t	smlm_bus_discard;
uint32_t		smlm_bus_lend_reply(smlm_bus_client_t *client,
			    smlm_lent_t *lent);
smlm_scope_close_t	smlm_bus_taken;
smlm_device_reset_t	smlm_bus_reset;

/*
 * The one report of a start, at the time now: the operation ended with error,
 * or with 0 and count bytes received.  The count is of bytes that arrived,
 * never of those asked for, and at most wanted: a program reads as many, and
 * behind them can lie what an earlier holder left.  The context that calls
 * it, or smlm_bus_expired, rings the port's doorbell afterwards.  The next
 * operation may have been started when it returns, so the driver has done
 * with its interrupt before it calls.  A report without a start is the driver's
 * fault, which the bus does not check for.
 */
void	smlm_bus_report(smlm_bus_t *bus, uint32_t error, uint32_t count,
	    uint64_t now);

/* The time is now: answers every operation whose time has passed. */
void	smlm_bus_expired(smlm_bus_t *bus, uint64_t now);

/*
 * Whether no client has an operation that waits or is at the hardware.  A
 * host that gives an engine up waits for this, for the end of a handler or
 * thread of the driver and the timer that is running, and for a timer's
 * interrupt that is due.
 */
bool	smlm_bus_quiet(smlm_bus_t *bus);

/*
 * The abort and the alarm of a driver whose every operation ends by itself, soon and
 * whatever the parts do: neither does anything.  The unit of such a driver has bounds that
 * no operation reaches, for which the driver of its kind tells one time at every call.
 */
void	smlm_bus_no_abort(smlm_bus_t *bus);
void	smlm_bus_no_alarm(smlm_bus_t *bus, uint64_t at);

#define	SMLM_BUS_UNTIMED(does)						\
	{ .driver = (does), .turn_bound = UINT32_MAX,			\
	    .answer_bound = UINT32_MAX }

#endif /* !SMLM_BUS_H */
