/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial lines of the port, the driver's side towards the chip's two UARTs
 * (serial_pads.h, uart_block.h) under the one driver of a line (serial.h).
 *
 * A UART is set up as an engine configures the first of its halves; the second finds
 * it at work, and from then on nothing is done to one half that the other could
 * notice.  So the receiver's queue is emptied by reading it, and a transfer is stopped
 * by handing on no more of it.
 *
 * All that runs here in an interrupt has the lowest priority, the UART's line and the
 * alarm that tells when to look for a transfer's end.
 */

#include "serial_pads.h"
#include "timer.h"
#include "uart_block.h"

/* The bits of a byte on the wire: its own, a start bit and a stop bit. */
enum { BITS_OF_BYTE = 10 };

/*
 * A UART.  reader is whom the bytes that arrive are for, from the reader's configuration
 * to the port's quiescing, and writer whose transfer is out; each is null without
 * one.  A transfer has left bytes from next on that the queue has not taken yet.
 */
static struct {
	smlm_rp2_user_t		 alarm;
	smlm_serial_reader_t	*reader;
	smlm_serial_writer_t	*writer;
	const uint8_t		*next;
	uint32_t		 left;
	uint32_t		 byte_us;	/* a byte's time, rounded up */
	bool			 set_up;	/* for the engine that runs */
	bool			 told;		/* an overrun, before its mark came */
} lines[SMLM_CHIP_UARTS];

smlm_ready_t smlm_rp2_serial_ready[SMLM_CHIP_UARTS * 2];

static void	uart_called(smlm_rp2_user_t *user, smlm_rp2_why_t why);

static uint32_t
number_of(const smlm_serial_uart_t *uart)
{
	return ((uint32_t)(uart - smlm_rp2_uarts));
}

/*
 * The first half of an engine sets the UART up, at the divider next to its speed;
 * the clock is divided by 16 beside it, and the divider counts in 64ths.
 */
static void
begin_with(uint32_t uart, uint32_t baud)
{
#ifndef SMLM_RP2_SEED_SECOND_HALF_RESETS
	/* Left out by a seeded fault: the second half undoes the first. */
	if (lines[uart].set_up)
		return;
#endif
	lines[uart].alarm.call = uart_called;
	smlm_rp2_shared_join(&lines[uart].alarm);
	lines[uart].set_up = true;
	lines[uart].told = false;
	lines[uart].byte_us = (BITS_OF_BYTE * 1000000 + baud - 1) / baud;
#ifndef SMLM_RP2_SEED_DIVIDER_CUT
	uart_block_begin(uart, (4 * UART_BLOCK_CLOCK_HZ + baud / 2) / baud);
#else
	/* Seeded fault: the divider without its fraction. */
	uart_block_begin(uart, UART_BLOCK_CLOCK_HZ / 16 / baud * 64);
#endif
}

/* The UART's line is on while a half could report. */
static void
rest(uint32_t uart)
{
	if (lines[uart].reader == NULL && lines[uart].writer == NULL)
		uart_block_line_off(uart);
}

/* ------------------------------------------------------------- receiving */

/*
 * Whether bytes were lost in front of the one that has these marks, and nobody was
 * told yet.  The queue tells of a loss once, by the byte behind it.
 */
static bool
lost_before(uint32_t uart, uint32_t taken)
{
	const bool told = lines[uart].told;

	if ((taken & UART_BLOCK_OVERRUN) == 0)
		return (false);
	uart_block_clear_overrun(uart);
	lines[uart].told = false;
#ifdef SMLM_RP2_SEED_TOLD_TWICE
	/* Seeded fault: a loss told at the queue's end is told by its mark too. */
	return (true);
#endif
	return (!told);
}

/*
 * Whether bytes were lost behind the last that the queue had, with none behind them
 * yet to say so.
 */
static bool
lost_behind(uint32_t uart)
{
	if (uart_block_arrived(uart) || !uart_block_overrun(uart))
		return (false);
	uart_block_clear_overrun(uart);
	lines[uart].told = true;
	return (true);
}

/* What the UART has is nobody's, and a loss that no byte has told of yet neither. */
static void
uart_discard(smlm_serial_reader_t *reader)
{
	const uint32_t uart = number_of(reader->uart);

#ifdef SMLM_RP2_SEED_DISCARD_RESETS
	/* Seeded fault: the queues are emptied together. */
	uart_block_begin(uart, 1);
#endif
	while (uart_block_arrived(uart))
		(void)lost_before(uart, uart_block_take(uart));
	(void)lost_behind(uart);
}

static void
uart_listen(smlm_serial_reader_t *reader, uint32_t baud)
{
	const uint32_t uart = number_of(reader->uart);

	begin_with(uart, baud);
	uart_block_receive(uart);
	uart_discard(reader);
	lines[uart].reader = reader;
	uart_block_listen(uart, true);
	uart_block_line_on(uart);
}

/*
 * Empties the receiver's queue into the reader's room, at most a queue of it: a line
 * that is as fast as this loop interrupts again.
 */
static void
receive(uint32_t uart)
{
	smlm_serial_reader_t *const reader = lines[uart].reader;
	uint8_t bytes[UART_BLOCK_DEPTH];
	uint32_t count = 0;

	for (uint32_t i = 0; i < UART_BLOCK_DEPTH && uart_block_arrived(uart); i++) {
		const uint32_t taken = uart_block_take(uart);
#ifndef SMLM_RP2_SEED_DAMAGED_KEPT
		const bool damaged = (taken & UART_BLOCK_DAMAGED) != 0;
#else
		/* Seeded fault: a damaged byte is handed over as it came. */
		const bool damaged = false;
#endif
		const uint32_t missing = (lost_before(uart, taken) ? 1 : 0) +
		    (damaged ? 1 : 0);

		if (missing > 0) {
			smlm_serial_arrived(reader, bytes, count);
			smlm_serial_missed(reader, missing);
			count = 0;
		}
		if (!damaged)
			bytes[count++] = (uint8_t)taken;
	}
	if (count > 0)
		smlm_serial_arrived(reader, bytes, count);
#ifndef SMLM_RP2_SEED_TAIL_UNTOLD
	/* Left out by a seeded fault: a loss that no byte follows. */
	if (lost_behind(uart))
		smlm_serial_missed(reader, 1);
#endif
}

/* --------------------------------------------------------------- sending */

/*
 * Hands on what the queue has room for.  With bytes left over the queue is full, so
 * the interrupt of its level will come.  Behind the last byte the driver looks for the
 * transfer's end, which no interrupt tells, once these can have left.
 */
static void
hand_on(uint32_t uart)
{
	uint32_t count = 0;

	while (lines[uart].left > 0 && uart_block_room(uart)) {
		uart_block_send(uart, *lines[uart].next++);
		lines[uart].left--;
		count++;
	}
	uart_block_ask_on(uart, lines[uart].left > 0);
	if (lines[uart].left == 0)
		smlm_rp2_shared_alarm(&lines[uart].alarm, smlm_rp2_now_us() +
		    (uint64_t)count * lines[uart].byte_us);
}

/*
 * The transmitter is at work before the pad is its own, so the wire goes to the idle
 * level and stays there.
 */
static void
uart_open(smlm_serial_writer_t *writer, uint32_t baud)
{
	const uint32_t uart = number_of(writer->uart);

	begin_with(uart, baud);
	uart_block_transmit(uart);
}

static void
uart_start(smlm_serial_writer_t *writer, const uint8_t *bytes, uint32_t count)
{
	const uint32_t uart = number_of(writer->uart);

	lines[uart].writer = writer;
	lines[uart].next = bytes;
	lines[uart].left = count;
	uart_block_line_on(uart);
	hand_on(uart);
}

/* What the queue has still goes out: it can only be emptied with the receiver's. */
static void
uart_stop(smlm_serial_writer_t *writer)
{
	const uint32_t uart = number_of(writer->uart);

#ifdef SMLM_RP2_SEED_STOP_RESETS
	/* Seeded fault: the whole UART is reset, with what it has received. */
	uart_block_begin(uart, 1);
	uart_block_receive(uart);
	uart_block_transmit(uart);
	uart_block_listen(uart, true);
#endif
	if (lines[uart].left == 0)
		return;
	lines[uart].left = 0;
	hand_on(uart);
}

/* The time has come to look whether the last byte is out. */
static void
look(uint32_t uart)
{
	smlm_serial_writer_t *const writer = lines[uart].writer;

#ifndef SMLM_RP2_SEED_REPORTS_QUEUED
	/* Left out by a seeded fault: a report while bytes still leave. */
	if (uart_block_busy(uart)) {
		smlm_rp2_shared_alarm(&lines[uart].alarm,
		    smlm_rp2_now_us() + lines[uart].byte_us);
		return;
	}
#endif
	lines[uart].writer = NULL;
	smlm_serial_sent(writer);
	rest(uart);
#ifndef SMLM_RP2_SEED_QUIET_UNRUNG
	/* Left out by a seeded fault: a host that waits for the quiet sleeps on. */
	smlm_rp2_doorbell_ring();
#endif
}

/* ------------------------------------------------------------- both halves */

static uint32_t
uart_lock(void)
{
	return (save_and_disable_interrupts());
}

static void
uart_unlock(uint32_t before)
{
	restore_interrupts(before);
}

static void
interrupted(uint32_t uart)
{
	if (lines[uart].reader != NULL)
		receive(uart);
	if (lines[uart].left > 0)
		hand_on(uart);
	smlm_rp2_doorbell_ring();
}

void
smlm_rp2_uart_0(void)
{
	interrupted(0);
}

void
smlm_rp2_uart_1(void)
{
	interrupted(1);
}

/*
 * The reception ends here, and a transfer that is out goes on to its end, which turns
 * the line off.
 */
static void
end(uint32_t uart)
{
	const uint32_t before = save_and_disable_interrupts();

	if (lines[uart].set_up) {
#ifndef SMLM_RP2_SEED_STILL_LISTENS
		/* Left out by a seeded fault: the arena of the reader is lost. */
		uart_block_listen(uart, false);
		lines[uart].reader = NULL;
#endif
		lines[uart].set_up = false;
		rest(uart);
	}
	restore_interrupts(before);
}

/* A UART as a user of the drivers' alarm. */
static void
uart_called(smlm_rp2_user_t *user, smlm_rp2_why_t why)
{
	const uint32_t uart = user == &lines[0].alarm ? 0 : 1;

	static_assert(SMLM_CHIP_UARTS == 2);
	if (why == SMLM_RP2_ENGINE_ENDS)
		end(uart);
	else
		look(uart);
}

#define	UART_FUNCTIONS							\
	{ .listen = uart_listen, .discard = uart_discard, .open = uart_open, \
	    .start = uart_start, .stop = uart_stop,			\
	    .lock = uart_lock, .unlock = uart_unlock }
const smlm_serial_uart_t smlm_rp2_uarts[SMLM_CHIP_UARTS] = { UART_FUNCTIONS,
	UART_FUNCTIONS };

/* The speeds of either half, all that the kinds have. */
const smlm_range_t smlm_rp2_serial_speeds[] = {
	{ SMLM_KINDS_LEAST_Stream_reader_baud,
	    SMLM_KINDS_GREATEST_Stream_reader_baud } };
static_assert(SMLM_KINDS_LEAST_Stream_reader_baud ==
    SMLM_KINDS_LEAST_Stream_writer_baud &&
    SMLM_KINDS_GREATEST_Stream_reader_baud ==
    SMLM_KINDS_GREATEST_Stream_writer_baud, "one line has one range of speeds");

/* The UART divides its clock by at least 16 and at most 16 * 65535. */
static_assert(UART_BLOCK_CLOCK_HZ / 16 >= SMLM_KINDS_GREATEST_Stream_reader_baud &&
    UART_BLOCK_CLOCK_HZ / 16 / 65535 < SMLM_KINDS_LEAST_Stream_reader_baud,
    "a divider for each speed");

/*
 * A silent line is high, and the far end takes a low of half a bit for a byte.
 * So a pad has its pull-up before the UART drives it, and keeps it behind the
 * UART: the line stays high while the pad goes from one engine to the next.
 */
static void
claim(uint32_t pad)
{
	uart_block_pull_up(pad);
	uart_block_give(pad);
}

/*
 * The first half of an engine takes the UART from the pads that one before had:
 * one that was left would hold the line high for the receiver, and send too.
 */
static void
free_pads(uint32_t uart)
{
	if (lines[uart].set_up)
		return;
#ifndef SMLM_RP2_SEED_PADS_KEPT
	/* Left out by a seeded fault: the UART hears its old pad, and sends there. */
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		if (SMLM_CHIP_HAS_UART(pad) && SMLM_RP2_UART_OF(pad) == uart &&
		    uart_block_given(pad))
			uart_block_let_go(pad);
#endif
}

/* A receiver is let in only behind its pad, whose pull-up holds a wire that rests. */
void
smlm_rp2_serial_reader_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_rp2_serial_pad_t *const pad = state;

	free_pads(SMLM_RP2_UART_OF(pad->pad));
	claim(pad->pad);
	smlm_serial_reader_configure(&pad->half, ready, storage, parameters, strings,
	    end);
}

void
smlm_rp2_serial_writer_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_rp2_serial_pad_t *const pad = state;

	free_pads(SMLM_RP2_UART_OF(pad->pad));
	smlm_serial_writer_configure(&pad->half, ready, storage, parameters, strings,
	    end);
	claim(pad->pad);
}
