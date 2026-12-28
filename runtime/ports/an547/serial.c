/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of the AN547, UART1, and the board's table, which lists it.
 *
 * The UART has room for one byte each way and an interrupt line for each: one that
 * says that a byte has arrived, and one that says that the byte to send has left the
 * buffer.  So the handlers move a byte at a time.  The UART does not say when the
 * last bit of a byte has left the wire, only when the next can be written, and a
 * transfer is reported then.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "an547.h"
#include "serial.h"
#include "smlm_kinds.h"

/* The transfer that the UART has: writer is null without one. */
static struct {
	smlm_serial_writer_t	*writer;
	const uint8_t		*next;
	uint32_t		 left;
} transfer;

/*
 * Whom the bytes that arrive are for, from the reader's configuration on.  Once the
 * port's quiesce has shut the receiver off nothing follows it, and the next
 * configuration writes it before it lets the receiver's interrupt in.
 */
static smlm_serial_reader_t *listener;

/* Lets the interrupt of a line in at the core, or keeps it out. */
static void
let_in(uint32_t line, bool enabled)
{
	volatile uint32_t *const words = enabled ? smlm_an547_nvic_iser :
	    smlm_an547_nvic_icer;

	words[line / 32] = 1u << line % 32;
	__builtin_arm_dsb(0xf);
	__builtin_arm_isb(0xf);
}

/* Both halves have the one speed, so each configures it for both. */
static void
set_speed(uint32_t baud)
{
#ifdef SMLM_AN547_SEED_SPEED_KEPT
	/* Seeded fault: the speed of the first engine stays. */
	static bool set;

	if (set)
		return;
	set = true;
#endif
	smlm_an547_uart1->bauddiv = (SMLM_AN547_UART_CLOCK_HZ + baud / 2) / baud;
}

/*
 * What the UART has received is nobody's.  The interrupt is cleared first: one
 * that comes behind the read is of a byte that arrived since.
 */
static void
line_discard(smlm_serial_reader_t *reader)
{
	(void)reader;
	smlm_an547_uart1->intstatus = SMLM_AN547_UART_INT_RX;
	(void)smlm_an547_uart1->data;
	smlm_an547_uart1->state = SMLM_AN547_UART_STATE_RX_OVERRUN;
#ifdef SMLM_AN547_SEED_DISCARD_RESETS
	/* Seeded fault: the whole UART is reset, and the reader's half readied. */
	smlm_an547_uart1->ctrl = SMLM_AN547_UART_CTRL_RX_EN |
	    SMLM_AN547_UART_CTRL_RX_INTEN;
#endif
}

/*
 * What is there from before is discarded last, once every byte that arrives raises
 * the interrupt.  A byte that arrived without one would stay in the UART for ever
 * and let no other in.
 */
static void
line_listen(smlm_serial_reader_t *reader, uint32_t baud)
{
	listener = reader;
	set_speed(baud);
	smlm_an547_uart1->ctrl |= SMLM_AN547_UART_CTRL_RX_EN |
	    SMLM_AN547_UART_CTRL_RX_INTEN;
	line_discard(reader);
	let_in(SMLM_AN547_IRQ_SERIAL_RX, true);
}

/* The transmitter's line is let in by each transfer. */
static void
line_open(smlm_serial_writer_t *writer, uint32_t baud)
{
	(void)writer;
	transfer.writer = NULL;
	transfer.left = 0;
	set_speed(baud);
	smlm_an547_uart1->ctrl |= SMLM_AN547_UART_CTRL_TX_EN |
	    SMLM_AN547_UART_CTRL_TX_INTEN;
	smlm_an547_uart1->intstatus = SMLM_AN547_UART_INT_TX;
}

static void
send_next(void)
{
	transfer.left--;
	smlm_an547_uart1->data = *transfer.next++;
}

static void
line_start(smlm_serial_writer_t *writer, const uint8_t *bytes, uint32_t count)
{
	transfer.writer = writer;
	transfer.next = bytes;
	transfer.left = count;
	send_next();
	let_in(SMLM_AN547_IRQ_SERIAL_TX, true);
}

/* The byte that the UART has is the last, and its interrupt is still to come. */
static void
line_stop(smlm_serial_writer_t *writer)
{
	(void)writer;
#ifndef SMLM_AN547_SEED_NEVER_STOPS
	/* Left out by a seeded fault: what the holder's end drops is sent. */
	transfer.left = 0;
#endif
#ifdef SMLM_AN547_SEED_STOP_RESETS
	/* Seeded fault: the whole UART is reset, and both halves readied again. */
	smlm_an547_uart1->ctrl = 0;
	smlm_an547_uart1->intstatus = SMLM_AN547_UART_INT_RX;
	(void)smlm_an547_uart1->data;
	smlm_an547_uart1->ctrl = SMLM_AN547_UART_CTRL_RX_EN |
	    SMLM_AN547_UART_CTRL_RX_INTEN | SMLM_AN547_UART_CTRL_TX_EN |
	    SMLM_AN547_UART_CTRL_TX_INTEN;
#endif
}

/*
 * The interrupt is cleared before the byte is read, which is what lets the next
 * one in.  An overrun says that bytes were lost in front of the one that was read,
 * not how many; it is looked for behind the read, since the byte can be overrun
 * until then.
 */
void
smlm_an547_serial_received(void)
{
	uint32_t count = 0;
	uint8_t byte;

	smlm_an547_uart1->intstatus = SMLM_AN547_UART_INT_RX;
	if ((smlm_an547_uart1->state & SMLM_AN547_UART_STATE_RX_FULL) != 0) {
		byte = (uint8_t)smlm_an547_uart1->data;
		count = 1;
	}
	if ((smlm_an547_uart1->state & SMLM_AN547_UART_STATE_RX_OVERRUN) != 0) {
		smlm_an547_uart1->state = SMLM_AN547_UART_STATE_RX_OVERRUN;
		smlm_serial_missed(listener, 1);
	}
	if (count > 0)
		smlm_serial_arrived(listener, &byte, count);
	smlm_an547_doorbell_ring();
	__builtin_arm_dsb(0xf);
}

void
smlm_an547_serial_transmitted(void)
{
	smlm_serial_writer_t *const writer = transfer.writer;

	smlm_an547_uart1->intstatus = SMLM_AN547_UART_INT_TX;
	if (transfer.left > 0) {
		send_next();
	} else {
		transfer.writer = NULL;
		if (writer != NULL)
			smlm_serial_sent(writer);
		/* The report may have started the next. */
		if (transfer.writer == NULL)
			let_in(SMLM_AN547_IRQ_SERIAL_TX, false);
		smlm_an547_doorbell_ring();
	}
	__builtin_arm_dsb(0xf);
}

/* The handler reports and is done before the thread that asks goes on. */
bool
smlm_an547_serial_quiet(void)
{
	smlm_serial_writer_t *volatile const *const writer = &transfer.writer;

	return (*writer == NULL);
}

static const smlm_serial_uart_t uart1 = { .listen = line_listen,
	.discard = line_discard, .open = line_open,
	.start = line_start, .stop = line_stop,
	.lock = smlm_an547_mask, .unlock = smlm_an547_unmask };

static smlm_ready_t ready[SMLM_AN547_ENTRIES];
static const smlm_serial_half_t half = { .uart = &uart1,
	.size = SMLM_AN547_SERIAL_ROOM };

/* The speeds of either half. */
static const smlm_range_t speeds[] = {
	{ SMLM_KINDS_LEAST_Stream_reader_baud, SMLM_AN547_SERIAL_BAUD_MAX } };
static_assert(SMLM_KINDS_LEAST_Stream_reader_baud ==
    SMLM_KINDS_LEAST_Stream_writer_baud);

static const smlm_device_t entries[SMLM_AN547_ENTRIES] = {
	[SMLM_AN547_SERIAL_READER] = {
	    .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Stream_reader],
	    .calls = smlm_serial_reader_calls, .scopes = smlm_serial_reader_scopes,
	    .reset = smlm_serial_reader_reset,
	    .configure = smlm_serial_reader_configure,
	    .state = (void *)(uintptr_t)&half,
	    .storage = SMLM_SERIAL_STORAGE(reader, SMLM_AN547_SERIAL_ROOM),
	    .ready = &ready[SMLM_AN547_SERIAL_READER], .name = "UART1",
	    .admits = speeds, .unit = SMLM_AN547_SERIAL_READER,
	    .ends = smlm_serial_reader_ends,
	    .end_count = SMLM_KINDS_ENDS_Stream_reader, .places = 1 },
	[SMLM_AN547_SERIAL_WRITER] = {
	    .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Stream_writer],
	    .calls = smlm_serial_writer_calls, .scopes = smlm_serial_writer_scopes,
	    .reset = smlm_serial_writer_reset,
	    .configure = smlm_serial_writer_configure,
	    .state = (void *)(uintptr_t)&half,
	    .storage = SMLM_SERIAL_STORAGE(writer, SMLM_AN547_SERIAL_ROOM),
	    .ready = &ready[SMLM_AN547_SERIAL_WRITER], .name = "UART1",
	    .admits = speeds, .unit = SMLM_AN547_SERIAL_WRITER,
	    .ends = smlm_serial_writer_ends,
	    .end_count = SMLM_KINDS_ENDS_Stream_writer, .places = 1 } };

/*
 * Each half by itself, under the place of its entry, and the UART of which both are
 * parts.  The line's pads reach no other use on this machine, so a unit names none.
 */
enum { UART1_WHOLE = 1 };
static const smlm_unit_t units[SMLM_AN547_ENTRIES] = {
	[SMLM_AN547_SERIAL_READER] = { .whole = UART1_WHOLE },
	[SMLM_AN547_SERIAL_WRITER] = { .whole = UART1_WHOLE } };

const smlm_board_t smlm_an547_board = { .devices = entries, .units = units,
	.device_count = SMLM_AN547_ENTRIES, .unit_count = SMLM_AN547_ENTRIES };
