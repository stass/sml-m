/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial lines on the board: what the writer on GP0 sends comes back to the reader on
 * GP1, through the UART's own loop with nothing wired, or with SMLM_RP2_SERIAL_WIRE
 * over a wire between the two pads (port_test.h).
 *
 * At each speed a kilobyte and more is sent as fast as the driver takes it, and what
 * was lost on the way is said.  The time that a room of bytes takes shows the UART's
 * clock.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/structs/uart.h"
#include "hardware/sync.h"

#include "port_test.h"
#include "rp2.h"
#include "serial_pads.h"

#define	CASE	"board_serial_line"

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
	DROP_INPUT = SMLM_KINDS_END_Stream_reader_drop,
	QUEUE = 32,		/* the bytes of a queue of the UART */
	ROOMS = 5,		/* that are sent at each speed */
	PATTERN = 251,		/* bytes until what is sent is repeated */
	/* The speeds up to here have to lose nothing; of the others the loss is said. */
	LOSES_NOTHING = 921600,
	LEFT = 0xa5
};

extern const smlm_board_t smlm_board;

static struct {
	smlm_serial_reader_t	half;
	uint8_t			room[SMLM_RP2_SERIAL_ROOM];
} reader;
static struct {
	smlm_serial_writer_t	half;
	uint8_t			room[SMLM_RP2_SERIAL_ROOM];
} writer;
static const smlm_device_t *from, *to;

/* What has been sent and taken since the halves were configured. */
static uint32_t sent, taken, wrong, lost;

static const smlm_device_t *
entry(uint32_t kind, const char *name)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const d = &smlm_board.devices[i];

		if (d->kind == &smlm_kinds_table[kind] &&
		    __builtin_strcmp(d->name, name) == 0)
			return (d);
	}
	return (NULL);
}

/* The port quiet within the time that a room takes at the slowest speed here. */
static bool
falls_quiet(void)
{
	const uint64_t until = smlm_rp2_now_us() + 2 * SMLM_RP2_TICK_HZ;

	while (!smlm_rp2_quiet()) {
		smlm_rp2_feed();
		if (smlm_rp2_now_us() > until)
			return (false);
	}
	return (true);
}

/* Both halves for a new engine at this speed. */
static bool
configure(int64_t baud)
{
	smlm_port_test_quiesce();
	if (!falls_quiet())
		return (false);
	__builtin_memset(&reader, 0, sizeof(reader));
	__builtin_memset(&writer, 0, sizeof(writer));
	sent = taken = wrong = lost = 0;
	smlm_rp2_serial_reader_configure(to->state, to->ready, &reader, &baud, NULL, DROP_INPUT);
	smlm_rp2_serial_writer_configure(from->state, from->ready, &writer, &baud, NULL, DRAIN);
#ifndef SMLM_RP2_SERIAL_WIRE
	hw_set_bits(&uart0_hw->cr, UART_UARTCR_LBE_BITS);
#endif
	return (true);
}

/*
 * Fills the room that the writer has, up to most bytes: false where it has none.  It
 * and the next stand by themselves, since the stack's bound knows by their names what
 * they call.
 */
[[gnu::noinline]] static bool
serial_test_send(uint32_t most)
{
	const smlm_scope_t *const scope = &smlm_serial_writer_scopes[SEND];
	smlm_lent_t lent = { 0 };
	uint32_t count;

	if (scope->open(&writer, 0, 0, 0, &lent) != 0)
		return (false);
	count = lent.length < most ? lent.length : most;
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)(sent++ % PATTERN);
	scope->close(&writer, count);
	return (true);
}

/* Takes what has arrived: false where nothing has. */
[[gnu::noinline]] static bool
serial_test_take(void)
{
	const smlm_scope_t *const scope = &smlm_serial_reader_scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&reader, 0, 0, 0, &lent);

	if ((uint32_t)answer == LOST) {
		lost += (uint32_t)(answer >> 32);
		return (true);
	}
	if (answer != 0)
		return (false);
	for (uint32_t i = 0; i < lent.length; i++)
		wrong += lent.bytes[i] != (uint8_t)(taken++ % PATTERN);
	scope->close(&reader, lent.length);
	return (true);
}

/* Takes until nothing came for this long. */
static void
take_all(uint64_t silence_us)
{
	uint64_t last = smlm_rp2_now_us();

	while (smlm_rp2_now_us() - last < silence_us) {
		smlm_rp2_feed();
		if (serial_test_take())
			last = smlm_rp2_now_us();
	}
}

/* A silence that says that a line at this speed has nothing more. */
static uint64_t
silence(int64_t baud)
{
	return (2000 + (uint64_t)(100 * SMLM_RP2_TICK_HZ / baud));
}

/*
 * A new engine's line is silent until its writer sends: a pad that fell as the
 * halves were configured would be heard as a byte here, at a fast speed.
 */
static bool
stays_silent(int64_t baud)
{
	take_all(silence(baud));
	if (taken == 0 && lost == 0)
		return (true);
	smlm_port_test_value(CASE, "baud", (uint32_t)baud);
	return (smlm_port_test_fail(CASE, "heard before a byte was sent",
	    taken << 8 | lost));
}

static bool
test_speed(int64_t baud)
{
	const uint32_t all = ROOMS * SMLM_RP2_SERIAL_ROOM;

	if (!configure(baud))
		return (smlm_port_test_fail(CASE, "not quiet before", (uint32_t)baud));
	if (!stays_silent(baud))
		return (false);
	while (sent < all) {
		smlm_rp2_feed();
		(void)serial_test_send(all - sent);
		(void)serial_test_take();
	}
	take_all(silence(baud));
	smlm_port_test_value(CASE, "baud", (uint32_t)baud);
	/* Seen only where fewer bytes were lost than nobody sent. */
	if (taken + lost > all)
		return (smlm_port_test_fail(CASE, "more bytes than were sent",
		    taken + lost - all));
	smlm_port_test_value(CASE, "bytes lost", all - taken);
	if (baud <= LOSES_NOTHING && (taken != all || wrong > 0))
		return (smlm_port_test_fail(CASE, "bytes lost or wrong", lost + wrong));
	return (true);
}

/* A room takes ten bits a byte, to within a hundredth, and is reported once it is out. */
static bool
test_clock(void)
{
	enum { BAUD = 115200, DUE_US = 22222 };
	uint64_t began;
	uint32_t us;

	if (!configure(BAUD))
		return (false);
	from->ready->signaled = 0;
	began = smlm_rp2_now_us();
	(void)serial_test_send(SMLM_RP2_SERIAL_ROOM);
	while (*(volatile typeof(from->ready->signaled) *)&from->ready->signaled == 0)
		smlm_rp2_feed();
	us = (uint32_t)(smlm_rp2_now_us() - began);
	smlm_port_test_value(CASE, "us of 256 bytes at 115200 baud", us);
	if ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		return (smlm_port_test_fail(CASE, "reported while busy", us));
	if (us < DUE_US - DUE_US / 100 || us > DUE_US + DUE_US / 100)
		return (smlm_port_test_fail(CASE, "another time of a room", us));
	return (true);
}

/* With the handlers out, the queue overruns: what it held is lent, then the loss. */
static bool
test_overrun(void)
{
	enum { BAUD = 1000000 };
	const uint32_t count = QUEUE + 1;
	uint32_t before;

	if (!configure(BAUD) || !stays_silent(BAUD))
		return (false);
	before = save_and_disable_interrupts();
	(void)serial_test_send(count);
	while ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		;
	restore_interrupts(before);
	take_all(silence(BAUD));
	if (taken != QUEUE || lost != 1 || wrong > 0)
		return (smlm_port_test_fail(CASE, "an overrun told otherwise",
		    taken << 8 | lost));
	/* The mark that the next byte bears tells of the same loss. */
	taken = sent;
	(void)serial_test_send(2);
	take_all(silence(BAUD));
	if (taken != sent || lost != 1 || wrong > 0)
		return (smlm_port_test_fail(CASE, "an overrun told twice", lost));
	return (true);
}

/* A writer's holder that ends and drops leaves the queue's bytes and one more. */
static bool
test_dropped(void)
{
	enum { BAUD = 9600 };

	if (!configure(BAUD))
		return (false);
	(void)serial_test_send(SMLM_RP2_SERIAL_ROOM);
	smlm_serial_writer_reset(&writer, DROP);
	take_all(silence(BAUD));
	smlm_port_test_value(CASE, "bytes behind a drop", taken);
	if (taken < QUEUE || taken > QUEUE + 1 || lost > 0 || wrong > 0)
		return (smlm_port_test_fail(CASE, "a drop leaves", taken));
	return (true);
}

/* A transfer goes on behind the port's quiescing, and then nothing writes a place. */
static bool
test_given_up(void)
{
	enum { BAUD = 115200 };
	const uint8_t *const place = (const uint8_t *)&reader;

	if (!configure(BAUD))
		return (false);
	(void)serial_test_send(SMLM_RP2_SERIAL_ROOM);
	smlm_port_test_quiesce();
	__builtin_memset(&reader, LEFT, sizeof(reader));
	if (smlm_rp2_quiet())
		return (smlm_port_test_fail(CASE, "quiet with a transfer", 0));
	if (!falls_quiet())
		return (smlm_port_test_fail(CASE, "never quiet", 0));
	if ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		return (smlm_port_test_fail(CASE, "quiet while busy", 0));
	for (uint32_t i = 0; i < sizeof(reader); i++)
		if (place[i] != LEFT)
			return (smlm_port_test_fail(CASE, "a place written at", i));
	return (true);
}

bool
smlm_port_test_run(void)
{
	static const int64_t speeds[] = { 9600, 115200, 460800, 921600, 2000000,
	    SMLM_KINDS_GREATEST_Stream_reader_baud };
	bool good;

	from = entry(SMLM_KINDS_KIND_Stream_writer, "GP0");
	to = entry(SMLM_KINDS_KIND_Stream_reader, "GP1");
	if (from == NULL || to == NULL)
		return (smlm_port_test_fail(CASE, "no entries", 0));
	good = test_clock() && test_overrun() && test_dropped() && test_given_up();
	for (uint32_t i = 0; good && i < sizeof(speeds) / sizeof(speeds[0]); i++)
		good = test_speed(speeds[i]);
	smlm_port_test_quiesce();
	return (smlm_port_test_report(CASE, good));
}

void
smlm_port_test_device_irq(void)
{
}
