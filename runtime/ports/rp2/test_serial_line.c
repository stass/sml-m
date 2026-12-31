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
 *
 * Then what goes wrong while a line is at work: a handler that comes a whole room late,
 * and at every step of a room's time a holder that ends with the next behind it, and an
 * engine that is given up, whose memory is another's from then on.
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

/* The pads, both of the first UART. */
#ifndef SMLM_RP2_SERIAL_WRITER
#define	SMLM_RP2_SERIAL_WRITER	0
#define	SMLM_RP2_SERIAL_READER	1
#endif

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
	DROP_INPUT = SMLM_KINDS_END_Stream_reader_drop,
	QUEUE = 32,		/* the bytes of a queue of the UART */
	ROOM = SMLM_RP2_SERIAL_ROOM,
	ROOMS = 5,		/* that are sent at each speed */
	ROOM_BAUD = 115200,	/* the speed at which a room takes ROOM_US */
	ROOM_US = 22222,
	STEPS_US = ROOM_US + 260,	/* and three bytes, past the report of its end */
	SLACK = 2,		/* bytes that a count by the clock may be off */
	DROP_US = 3125,		/* 36 bytes, for the 33 behind a drop and their report */
	RESTARTS = 1000,	/* of a holder in the middle of a room */
	GIVEN_UP = 100,		/* engines, with a transfer and without one */
	WAKE_US = 1000000,	/* until a sleep ends that nothing rang to end */
	AT_ONCE_US = 1000,	/* more than an idle takes that does not sleep */
	STRAY = 300,		/* bytes on the line of an engine that is gone */
	SIDE = 64,		/* the bytes watched on each side of a place */
	PATTERN = 251,		/* bytes until what is sent is repeated */
	/* The speeds up to here have to lose nothing; of the others the loss is said. */
	LOSES_NOTHING = 921600,
	LEFT = 0xa5
};

extern const smlm_board_t smlm_board;

/* The places of the two halves, each its room behind it, and what lies around them. */
static struct {
	uint8_t			before[SIDE];
	smlm_serial_reader_t	half;
	uint8_t			room[ROOM];
	uint8_t			after[SIDE];
} reader;
static struct {
	uint8_t			before[SIDE];
	smlm_serial_writer_t	half;
	uint8_t			room[ROOM];
	uint8_t			after[SIDE];
} writer;
static const smlm_device_t *from, *to;

/* What has been sent and taken since the halves were configured. */
static uint32_t sent, taken, wrong, lost;

/* The first bytes that were taken, for a turn that cannot say beforehand which come. */
static uint8_t heard[2 * ROOM];

static uint8_t
pattern(uint32_t at)
{
	return ((uint8_t)(at % PATTERN));
}

static const smlm_device_t *
entry(uint32_t kind, uint32_t pad)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const d = &smlm_board.devices[i];

		if (d->kind == &smlm_kinds_table[kind] &&
		    ((const smlm_rp2_serial_pad_t *)d->state)->pad == pad)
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

/* Both halves for a new engine at this speed, which says why where it cannot be. */
static bool
configure(int64_t baud)
{
	smlm_port_test_quiesce();
	if (!falls_quiet())
		return (smlm_port_test_fail(CASE, "not quiet before", (uint32_t)baud));
	__builtin_memset(&reader, 0, sizeof(reader));
	__builtin_memset(&writer, 0, sizeof(writer));
	sent = taken = wrong = lost = 0;
	smlm_rp2_serial_reader_configure(to->state, to->ready, &reader.half, &baud, NULL,
	    DROP_INPUT);
	smlm_rp2_serial_writer_configure(from->state, from->ready, &writer.half, &baud,
	    NULL, DRAIN);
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

	if (scope->open(&writer.half, 0, 0, 0, &lent) != 0)
		return (false);
	count = lent.length < most ? lent.length : most;
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = pattern(sent++);
	scope->close(&writer.half, count);
	return (true);
}

/* Takes what has arrived: false where nothing has. */
[[gnu::noinline]] static bool
serial_test_take(void)
{
	const smlm_scope_t *const scope = &smlm_serial_reader_scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&reader.half, 0, 0, 0, &lent);

	if ((uint32_t)answer == LOST) {
		lost += (uint32_t)(answer >> 32);
		return (true);
	}
	if (answer != 0)
		return (false);
	for (uint32_t i = 0; i < lent.length; i++) {
		if (taken < sizeof(heard))
			heard[taken] = lent.bytes[i];
		wrong += lent.bytes[i] != pattern(taken++);
	}
	scope->close(&reader.half, lent.length);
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
	const uint32_t all = ROOMS * ROOM;

	if (!configure(baud))
		return (false);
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
	uint64_t began;
	uint32_t us;

	if (!configure(ROOM_BAUD))
		return (false);
	from->ready->signaled = 0;
	began = smlm_rp2_now_us();
	(void)serial_test_send(ROOM);
	while (*(volatile typeof(from->ready->signaled) *)&from->ready->signaled == 0)
		smlm_rp2_feed();
	us = (uint32_t)(smlm_rp2_now_us() - began);
	smlm_port_test_value(CASE, "us of 256 bytes at 115200 baud", us);
	if ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		return (smlm_port_test_fail(CASE, "reported while busy", us));
	if (us < ROOM_US - ROOM_US / 100 || us > ROOM_US + ROOM_US / 100)
		return (smlm_port_test_fail(CASE, "another time of a room", us));
	return (true);
}

/* A byte that the driver does not know of: it waits for room in the queue alone. */
static void
put(uint8_t byte)
{
	while ((uart0_hw->fr & UART_UARTFR_TXFF_BITS) != 0)
		;
	uart0_hw->dr = byte;
}

static void
let_out(void)
{
	while ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		;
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
	let_out();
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

/*
 * The handlers out for a whole room, eight times what the queue holds.  The driver hands
 * on no more than a queue then, so the test puts the other bytes behind it.
 */
static bool
test_lap(void)
{
	enum { BAUD = 1000000, AFTERWARDS = 64 };
	uint32_t before, told;

	if (!configure(BAUD) || !stays_silent(BAUD))
		return (false);
	before = save_and_disable_interrupts();
	(void)serial_test_send(QUEUE);
	while (sent < ROOM)
		put(pattern(sent++));
	let_out();
	restore_interrupts(before);
	take_all(silence(BAUD));
	smlm_port_test_value(CASE, "bytes taken of a room with the handlers out", taken);
	smlm_port_test_value(CASE, "told as lost of it", lost);
	if (wrong > 0 || taken != QUEUE || lost == 0)
		return (smlm_port_test_fail(CASE, "a lap told otherwise",
		    taken << 8 | lost));
	taken = sent;
	told = lost;
	(void)serial_test_send(AFTERWARDS);
	take_all(silence(BAUD));
	if (taken != sent || lost != told || wrong > 0)
		return (smlm_port_test_fail(CASE, "bytes missing behind a lap",
		    sent - taken));
	return (true);
}

/* A writer's holder that ends and drops leaves the queue's bytes and one more. */
static bool
test_dropped(void)
{
	enum { BAUD = 9600 };

	if (!configure(BAUD))
		return (false);
	(void)serial_test_send(ROOM);
	smlm_serial_writer_reset(&writer.half, DROP);
	take_all(silence(BAUD));
	smlm_port_test_value(CASE, "bytes behind a drop", taken);
	if (taken < QUEUE || taken > QUEUE + 1 || lost > 0 || wrong > 0)
		return (smlm_port_test_fail(CASE, "a drop leaves", taken));
	return (true);
}

/* Read as it is, whatever the compiler knows of what the test wrote there. */
static bool
is_left(const volatile void *place, uint32_t size)
{
	const volatile uint8_t *const bytes = place;

	for (uint32_t i = 0; i < size; i++)
		if (bytes[i] != LEFT)
			return (false);
	return (true);
}

/* A transfer goes on behind the port's quiescing, and then nothing writes a place. */
static bool
test_given_up(void)
{
	enum { BAUD = 115200 };
	if (!configure(BAUD))
		return (false);
	(void)serial_test_send(ROOM);
	smlm_port_test_quiesce();
	__builtin_memset(&reader, LEFT, sizeof(reader));
	if (smlm_rp2_quiet())
		return (smlm_port_test_fail(CASE, "quiet with a transfer", 0));
	if (!falls_quiet())
		return (smlm_port_test_fail(CASE, "never quiet", 0));
	if ((uart0_hw->fr & UART_UARTFR_BUSY_BITS) != 0)
		return (smlm_port_test_fail(CASE, "quiet while busy", 0));
	if (!is_left(&reader, sizeof(reader)))
		return (smlm_port_test_fail(CASE, "a place written", 0));
	return (true);
}

/*
 * Until this time, with bytes that are nobody's transfer on the line all the while
 * where strays is set.
 */
static void
pass_time(uint64_t until, bool strays)
{
	while (smlm_rp2_now_us() < until) {
		smlm_rp2_feed();
		if (strays && (uart0_hw->fr & UART_UARTFR_TXFF_BITS) == 0)
			uart0_hw->dr = pattern(0);
	}
}

/* What the turns of a test came to at most. */
typedef struct {
	uint32_t	us;
	uint32_t	tail;
} most_t;

/* A room that the writer takes whole, as it does where nothing of another is left. */
static bool
send_room(void)
{
	const uint32_t before = sent;

	return (serial_test_send(ROOM) && sent - before == ROOM);
}

static uint32_t
greater(uint32_t a, uint32_t b)
{
	return (a > b ? a : b);
}

/*
 * Whether what was heard is the end of the holder's room before, tail bytes that follow
 * each other, and then the whole room from the byte numbered own on.  Of a room that
 * was drained the tail is its last bytes.
 */
static bool
heard_in_order(uint32_t tail, uint32_t own, uint32_t end)
{
	const uint32_t first = end == DRAIN ? own - tail : heard[0];

	for (uint32_t i = 0; i < tail; i++)
		if (heard[i] != pattern(first + i))
			return (false);
	for (uint32_t i = 0; i < ROOM; i++)
		if (heard[tail + i] != pattern(own + i))
			return (false);
	return (true);
}

/*
 * Whether the tail is as long as it has to be, by the bytes that the first holder still
 * had to send as it ended: a longer one has bytes that arrived for that holder, and a
 * shorter one lost some.  Under drop it is what the UART's queue held: the handler fills
 * it again each time that the receiver's is a quarter full.
 */
static bool
is_due(uint32_t tail, uint32_t unsent, uint32_t end)
{
	const uint32_t kept = QUEUE + 1;
	uint32_t least = unsent, most = unsent + SLACK;

	if (end == DROP && least > kept - QUEUE / 4)
		least = kept - QUEUE / 4;
	if (end == DROP && most > kept)
		most = kept;
	return (tail + SLACK >= least && tail <= most);
}

/*
 * Holders of both halves that end so long into a room, and the next that send at once.
 * The bytes are numbered on from one to the next, so no two rooms are alike.  The writer
 * ends first, so what is heard under drop is what the UART had of it.
 */
static bool
restart(uint32_t after_us, uint32_t end, most_t *most)
{
	const uint32_t longest = end == DROP ? DROP_US : ROOM_US + ROOM_US / 100;
	uint64_t began;
	uint32_t own, tail, unsent, us;

	if (!send_room())
		return (smlm_port_test_fail(CASE, "no room for the first", 0));
	began = smlm_rp2_now_us();
	pass_time(began + after_us, false);
	us = (uint32_t)(smlm_rp2_now_us() - began);
	unsent = us < ROOM_US ? ROOM - us * ROOM / ROOM_US : 0;
	began = smlm_rp2_now_us();
	smlm_serial_writer_reset(&writer.half, end);
	smlm_serial_reader_reset(&reader.half, DROP_INPUT);
	taken = lost = 0;
	own = sent;
	do {
		smlm_rp2_feed();
		(void)serial_test_take();
		us = (uint32_t)(smlm_rp2_now_us() - began);
		if (us > longest)
			return (smlm_port_test_fail(CASE, "busy for too long, us", us));
	} while (!serial_test_send(ROOM));
	take_all(silence(ROOM_BAUD));
	if (sent != own + ROOM)
		return (smlm_port_test_fail(CASE, "no whole room", sent - own));
	if (lost > 0)
		return (smlm_port_test_fail(CASE, "a loss told to the next", lost));
	if (taken < ROOM || taken > sizeof(heard))
		return (smlm_port_test_fail(CASE, "heard by the next", taken));
	tail = taken - ROOM;
	if (!is_due(tail, unsent, end))
		return (smlm_port_test_fail(CASE, "a tail and what was unsent",
		    tail << 16 | unsent));
	if (!heard_in_order(tail, own, end))
		return (smlm_port_test_fail(CASE, "heard out of order", tail));
	most->us = greater(most->us, us);
	most->tail = greater(most->tail, tail);
	return (true);
}

static bool
test_restarts(void)
{
	most_t drained = { 0 }, dropped = { 0 };

	if (!configure(ROOM_BAUD))
		return (false);
	for (uint32_t i = 0; i < RESTARTS; i++) {
		/* Each step twice, once for either end. */
		const uint32_t after = i / 2 * STEPS_US / (RESTARTS / 2 - 1);
		const bool drops = i % 2 != 0;

		if (!restart(after, drops ? DROP : DRAIN, drops ? &dropped : &drained)) {
			smlm_port_test_value(CASE, "us into its room", after);
			return (false);
		}
	}
	smlm_port_test_value(CASE, "holders restarted", RESTARTS);
	smlm_port_test_value(CASE, "us busy behind a drain, at most", drained.us);
	smlm_port_test_value(CASE, "us busy behind a drop, at most", dropped.us);
	smlm_port_test_value(CASE, "bytes behind a drain, at most", drained.tail);
	smlm_port_test_value(CASE, "bytes behind a drop, at most", dropped.tail);
	return (true);
}

/*
 * Sleeps until the port is quiet, as a host does that gives an engine up: false where
 * nothing rang for the quiet.  The interrupt that brings the quiet ends the idle by
 * itself, so a second one asks whether the doorbell was rung too: it does not sleep then.
 */
static bool
sleeps_until_quiet(void)
{
	const uint64_t wake = smlm_rp2_now_us() + WAKE_US;
	uint64_t woken;

	for (;;) {
		smlm_rp2_doorbell_clear();
		if (smlm_rp2_quiet())
			return (true);
		smlm_rp2_idle_until(wake);
		woken = smlm_rp2_now_us();
		if (woken >= wake)
			return (false);
		if (smlm_rp2_quiet()) {
			smlm_rp2_idle_until(wake);
			return (smlm_rp2_now_us() - woken < AT_ONCE_US);
		}
	}
}

/*
 * An engine given up so long into a room, or with no transfer of its own while bytes
 * arrive.  Behind the quiet its memory is another's, and the line goes on.
 */
static bool
give_up(uint32_t after_us, uint32_t end, bool transfer, most_t *most)
{
	uint64_t began;

	if (!configure(ROOM_BAUD))
		return (false);
	if (transfer && !send_room())
		return (smlm_port_test_fail(CASE, "no room for a transfer", 0));
	pass_time(smlm_rp2_now_us() + after_us, !transfer);
	began = smlm_rp2_now_us();
	smlm_serial_writer_reset(&writer.half, end);
	smlm_serial_reader_reset(&reader.half, DROP_INPUT);
	smlm_port_test_quiesce();
	if (!sleeps_until_quiet())
		return (smlm_port_test_fail(CASE, "no doorbell for the quiet", end));
	most->us = greater(most->us, (uint32_t)(smlm_rp2_now_us() - began));
	__builtin_memset(&reader, LEFT, sizeof(reader));
	__builtin_memset(&writer, LEFT, sizeof(writer));
	/* What arrived before goes, so that what the queue has then came behind the quiet. */
	let_out();
	while ((uart0_hw->fr & UART_UARTFR_RXFE_BITS) == 0)
		(void)uart0_hw->dr;
	for (uint32_t i = 0; i < STRAY; i++)
		put(pattern(i));
	let_out();
	if ((uart0_hw->fr & UART_UARTFR_RXFE_BITS) != 0)
		return (smlm_port_test_fail(CASE, "a line that nobody hears", 0));
	if (!is_left(&reader, sizeof(reader)))
		return (smlm_port_test_fail(CASE, "the reader's place written", 0));
	if (!is_left(&writer, sizeof(writer)))
		return (smlm_port_test_fail(CASE, "the writer's place written", 0));
	if (!smlm_rp2_quiet())
		return (smlm_port_test_fail(CASE, "quiet no more", 0));
	return (true);
}

static bool
test_given_up_anywhere(void)
{
	most_t most = { 0 };

	for (uint32_t i = 0; i < 2 * GIVEN_UP; i++) {
		const uint32_t after = i / 2 * STEPS_US / (GIVEN_UP - 1);
		const bool transfer = i % 2 == 0;

		if (!give_up(after, i / 2 % 2 == 0 ? DRAIN : DROP, transfer, &most)) {
			smlm_port_test_value(CASE, "with a transfer", transfer);
			smlm_port_test_value(CASE, "us into its room", after);
			return (false);
		}
	}
	smlm_port_test_value(CASE, "engines given up", 2 * GIVEN_UP);
	smlm_port_test_value(CASE, "us until the quiet, at most", most.us);
	return (true);
}

bool
smlm_port_test_run(void)
{
	static const int64_t speeds[] = { 9600, 115200, 460800, 921600, 2000000,
	    SMLM_KINDS_GREATEST_Stream_reader_baud };
	bool good;

	from = entry(SMLM_KINDS_KIND_Stream_writer, SMLM_RP2_SERIAL_WRITER);
	to = entry(SMLM_KINDS_KIND_Stream_reader, SMLM_RP2_SERIAL_READER);
	if (from == NULL || to == NULL)
		return (smlm_port_test_fail(CASE, "no entries", 0));
	good = test_clock() && test_overrun() && test_lap() && test_dropped() &&
	    test_given_up();
	for (uint32_t i = 0; good && i < sizeof(speeds) / sizeof(speeds[0]); i++)
		good = test_speed(speeds[i]);
	good = good && test_restarts() && test_given_up_anywhere();
	smlm_port_test_quiesce();
	return (smlm_port_test_report(CASE, good));
}

void
smlm_port_test_device_irq(void)
{
}
