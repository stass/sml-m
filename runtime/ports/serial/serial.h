/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A serial line on every port: the one driver of the kinds Stream.reader and
 * Stream.writer over a UART, whose two halves they are.  A port adds the
 * registers, as a smlm_serial_uart_t, and names them with the bytes of a room in the
 * state of each half's entry, a smlm_serial_half_t.  The entry's storage is
 * SMLM_SERIAL_STORAGE of the half, its struct below with the room behind it.
 *
 * A reader has one room, whose bytes are those that arrived and were not yet
 * taken, from its start on.  A byte is copied once, from the UART into the room,
 * and a take lends it there.  A take that leaves some behind moves them to the
 * room's start, so one that uses all that it was lent, with nothing come since,
 * moves none.
 *
 * A writer has one room too.  A send writes its bytes behind those accepted
 * before, and nothing copies them again before the UART takes them.  What is
 * accepted goes out as one transfer, once none is running, and the room is whole
 * again when all of it has left.  So a program is told of room once for all
 * that it sent, not for each byte.
 *
 * A line loses what finds no room, and it has no end and no failure of its
 * own: a wire that nobody drives is silent.  So neither half ever answers Closed or
 * Failed, and bytes that arrive damaged are lost bytes.
 */

#ifndef SMLM_SERIAL_H
#define	SMLM_SERIAL_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_kind_Stream_reader.h"
#include "smlm_kind_Stream_writer.h"
#include "smlmicro.h"

typedef struct smlm_serial_uart smlm_serial_uart_t;

/*
 * An entry's own state.  size is the bytes of the half's room: of a reader the
 * reassembly bound that Stream.room answers, of a writer the most that one send
 * writes.
 */
typedef struct smlm_serial_half {
	const smlm_serial_uart_t *uart;
	uint32_t	 size;
} smlm_serial_half_t;

#define	SMLM_SERIAL_STORAGE(half, size)					\
	{ .fixed = sizeof(smlm_serial_##half##_t) + (size) }

/* A line's reader, whose configuration writes the first group. */
typedef struct smlm_serial_reader {
	const smlm_serial_uart_t *uart;
	uint8_t		*bytes;
	smlm_ready_t	*ready;
	uint32_t	 size;

	uint32_t	 have;		/* bytes that the room holds */
	uint32_t	 run;		/* those of them in front of a loss */
	uint32_t	 lost;		/* the count of the loss, or 0 */
	uint32_t	 lent;		/* bytes that a take was lent, or 0 */
} smlm_serial_reader_t;

/* A line's writer, by the same terms. */
typedef struct smlm_serial_writer {
	const smlm_serial_uart_t *uart;
	uint8_t		*bytes;
	smlm_ready_t	*ready;
	uint32_t	 size;

	uint32_t	 accepted;	/* bytes since the room was last whole */
	uint32_t	 gone;		/* those of them that have left */
	uint32_t	 running;	/* those behind them, which the UART has */
	bool		 lent;
	bool		 ended;		/* a holder, whose bytes still go out */
} smlm_serial_writer_t;

/*
 * The port's side: the functions of one UART.  None of them calls a function
 * below or waits, and discard, start and stop are called under the lock.
 *
 * listen begins the reception at baud bits a second, and is called as an engine
 * configures the reader.  From then on, until the port ends the reception, every byte
 * that arrives is handed to smlm_serial_arrived, or counted by smlm_serial_missed, and
 * promptly: a line falls silent behind a frame, so bytes too few for the interrupt of
 * a queue or in a room of a controller that is only partly full are handed over all
 * the same.
 *
 * discard drops what has arrived and was not handed over, as in the UART's queue
 * or in a room that its controller writes.  It is called as a holder of the reader
 * ends: what arrived for one is never handed to the next.
 *
 * open readies the transmitter at baud bits a second, and its line rests at its
 * idle level until the first start.  It is called as an engine configures the writer,
 * and what an engine before left at the transmitter is forgotten.
 *
 * start sends count bytes, at least one, which stay as they are until the UART
 * reports by smlm_serial_sent, once for each start, that they have left it: that the
 * last bit is on the wire and not in a queue, as far as the UART can tell.
 *
 * stop asks a UART that has a transfer to send no more of it than what it can no
 * longer give back.  Its report, which may be on its way already, comes when that
 * has left.
 *
 * The halves of one UART are configured one behind the other, with one baud between
 * them, and before a process of the engine runs.  From then on what is done to one
 * half leaves the other as it is: a byte that arrives while a transfer is stopped is
 * handed over, and a transfer goes on while a reader's holder ends.  So discard and
 * stop reset no part of the UART that both halves have.
 *
 * lock keeps every other context from running a function of the UART's halves
 * until unlock, whichever context it is called in.  Where the engine and the
 * handlers share one core, masking the handlers is enough.  before is what lock
 * answered.  It is held while bytes are moved that arrived as a callback ran, and
 * while bytes that arrive are copied: a port that hands over long blocks, and must not
 * keep others out as long, hands them over in parts.
 *
 * The UART is quiet, and knows no struct of a half, once the port has ended the
 * reception and smlm_serial_sent has returned with no start made in it.  A port
 * whose reports come from another thread or core says so only then, since the
 * report still touches the writer.
 */
struct smlm_serial_uart {
	void		(*listen)(smlm_serial_reader_t *reader, uint32_t baud);
	void		(*discard)(smlm_serial_reader_t *reader);
	void		(*open)(smlm_serial_writer_t *writer, uint32_t baud);
	void		(*start)(smlm_serial_writer_t *writer,
			    const uint8_t *bytes, uint32_t count);
	void		(*stop)(smlm_serial_writer_t *writer);
	uint32_t	(*lock)(void);
	void		(*unlock)(uint32_t before);
};

/*
 * The UART's reports, from its handler or thread, which rings the port's
 * doorbell afterwards.
 *
 * smlm_serial_arrived copies count bytes that follow each other on the wire.
 * They are the caller's, which keeps them as they are until it returns: a
 * controller that writes memory by itself hands over none that it can still
 * write.
 *
 * smlm_serial_missed says that count bytes are missing behind those handed over
 * before: overrun in the UART, or damaged on the wire.  Of a UART that says only
 * that some were overrun the count is the least that there were.
 *
 * smlm_serial_sent is the report of a start.  The next may have been made when it
 * returns, so the driver has done with its interrupt before it calls.
 */
void	smlm_serial_arrived(smlm_serial_reader_t *reader, const uint8_t *bytes,
	    uint32_t count);
void	smlm_serial_missed(smlm_serial_reader_t *reader, uint32_t count);
void	smlm_serial_sent(smlm_serial_writer_t *writer);

/* What the entry of a half has for the functions of its kind, and for its ends. */
extern smlm_device_call_t *const
    smlm_serial_reader_calls[SMLM_KINDS_OPERATIONS_Stream_reader];
extern const smlm_scope_t
    smlm_serial_reader_scopes[SMLM_KINDS_OPERATIONS_Stream_reader];
extern const uint8_t smlm_serial_reader_ends[SMLM_KINDS_ENDS_Stream_reader];
smlm_device_configure_t	smlm_serial_reader_configure;
smlm_device_reset_t	smlm_serial_reader_reset;

extern smlm_device_call_t *const
    smlm_serial_writer_calls[SMLM_KINDS_OPERATIONS_Stream_writer];
extern const smlm_scope_t
    smlm_serial_writer_scopes[SMLM_KINDS_OPERATIONS_Stream_writer];
extern const uint8_t smlm_serial_writer_ends[SMLM_KINDS_ENDS_Stream_writer];
smlm_device_configure_t	smlm_serial_writer_configure;
smlm_device_reset_t	smlm_serial_writer_reset;

#endif /* !SMLM_SERIAL_H */
