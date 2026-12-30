/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a serial line: serial.h.
 *
 * The UART's contexts append to a reader's room and never touch the bytes that a
 * take was lent, which are the first of it: a loss drops only what came behind
 * the one before it.  So a close moves what a callback left of them without the
 * lock, and only what arrived meanwhile under it.
 */

#include <stddef.h>

#include "serial.h"

enum {
	ROOM = SMLM_KINDS_OPERATION_Stream_reader_room,
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	EMPTY = SMLM_KINDS_ERROR_Stream_reader_take_Empty,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	BUSY = SMLM_KINDS_ERROR_Stream_writer_send_Busy,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
};

/* The faults that a test's build may plant, one at a time. */
enum {
	SEED_TAIL_LEFT = 1,		/* what arrived while a callback ran */
	SEED_LOSS_CLOSES_UP,		/* a loss told where no byte is missing */
	SEED_MISSED_UNCOUNTED,		/* what the UART itself lost */
	SEED_COUNT_WRAPS,
	SEED_WHOLE_WHILE_LENT,		/* a writer's room */
	SEED_STOP_IGNORED,		/* at a holder's end */
	SEED_START_OVER_START,
	SEED_UART_KEPT,			/* what waits there at a holder's end */
	SEED_SPEED_IGNORED,
	SEED_LOSS_ENDS_NO_RUN,		/* the oldest dropped, and counted */
	SEED_LENT_OVERWRITTEN,		/* by what finds no room */
};
#ifndef SMLM_SERIAL_SEED
#define	SMLM_SERIAL_SEED	0
#endif

/* The speed at the place at among the values of a half. */
static uint32_t
baud_of(const int64_t parameters[], uint32_t at)
{
	return (SMLM_SERIAL_SEED != SEED_SPEED_IGNORED ?
	    (uint32_t)parameters[at] : SMLM_KINDS_DEFAULT_Stream_reader_baud);
}

/* ------------------------------------------------------------- a reader */

static void
lose(smlm_serial_reader_t *r, uint32_t count)
{
	const bool fits = count <= UINT32_MAX - r->lost ||
	    SMLM_SERIAL_SEED == SEED_COUNT_WRAPS;

	r->lost = fits ? r->lost + count : UINT32_MAX;
}

/*
 * Bytes are missing behind those that the room holds.  A reader keeps one loss:
 * where one is not yet told, what stands between the two joins it.
 */
static void
lose_behind(smlm_serial_reader_t *r, uint32_t count)
{
	if (r->lost != 0) {
		lose(r, r->have - r->run);
		r->have = r->run;
	}
	lose(r, count);
}

static void
append(smlm_serial_reader_t *r, uint8_t byte)
{
	if (SMLM_SERIAL_SEED == SEED_LOSS_ENDS_NO_RUN && r->have == r->size) {
		__builtin_memmove(r->bytes, r->bytes + 1, --r->have);
		lose(r, 1);
	}
	if (SMLM_SERIAL_SEED == SEED_LENT_OVERWRITTEN && r->have == r->size)
		r->bytes[r->have - 1] = byte;
	if (r->have == r->size) {
		lose_behind(r, 1);
		return;
	}
	r->bytes[r->have++] = byte;
	if (r->lost == 0 || SMLM_SERIAL_SEED == SEED_LOSS_CLOSES_UP ||
	    SMLM_SERIAL_SEED == SEED_LOSS_ENDS_NO_RUN)
		r->run = r->have;
}

void
smlm_serial_arrived(smlm_serial_reader_t *r, const uint8_t *bytes,
    uint32_t count)
{
	const uint32_t before = r->uart->lock();

	for (uint32_t i = 0; i < count; i++)
		append(r, bytes[i]);
	smlm_device_ready(r->ready);
	r->uart->unlock(before);
}

void
smlm_serial_missed(smlm_serial_reader_t *r, uint32_t count)
{
	const uint32_t before = r->uart->lock();

	if (SMLM_SERIAL_SEED == SEED_LOSS_ENDS_NO_RUN)
		lose(r, count);
	else if (SMLM_SERIAL_SEED != SEED_MISSED_UNCOUNTED)
		lose_behind(r, count);
	smlm_device_ready(r->ready);
	r->uart->unlock(before);
}

static uint64_t
answer_room(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	const smlm_serial_reader_t *r = state;

	(void)first;
	(void)second;
	(void)third;
	return (r->size);
}

/* Lends the bytes in front of a loss, and tells the loss once there are none. */
static uint64_t
open_take(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_serial_reader_t *r = state;
	const uint32_t before = r->uart->lock();
	uint64_t answer = EMPTY;

	(void)first;
	(void)second;
	(void)third;
	if (r->lent == 0 && r->run > 0) {
		r->lent = r->run;
		*lent = (smlm_lent_t){ .bytes = r->bytes, .length = r->run };
		answer = 0;
	} else if (r->lent == 0 && r->lost > 0) {
		answer = (uint64_t)r->lost << 32 | LOST;
		r->lost = 0;
		r->run = r->have;
		if (r->have > 0)
			smlm_device_ready(r->ready);
	}
	r->uart->unlock(before);
	return (answer);
}

/*
 * The first count of the lent bytes are taken.  No later byte completes a frame
 * that a loss cuts, so of a callback that was lent all in front of one and used
 * none, those bytes join the loss.
 */
static void
close_take(void *state, uint32_t count)
{
	smlm_serial_reader_t *r = state;
	const uint32_t lent = r->lent;
	uint32_t before;

	if (count > 0)
		__builtin_memmove(r->bytes, r->bytes + count, lent - count);
	before = r->uart->lock();
	if (count == 0 && r->lost > 0 && r->run == lent) {
		count = lent;
		lose(r, lent);
	}
	r->lent = 0;
	if (count > 0) {
		if (SMLM_SERIAL_SEED != SEED_TAIL_LEFT)
			__builtin_memmove(r->bytes + lent - count, r->bytes + lent,
			    r->have - lent);
		r->have -= count;
		r->run -= count;
		if (r->have > 0 || r->lost > 0)
			smlm_device_ready(r->ready);
	}
	r->uart->unlock(before);
}

void
smlm_serial_reader_reset(void *state, uint32_t end)
{
	smlm_serial_reader_t *r = state;
	const uint32_t before = r->uart->lock();

	(void)end;
	r->have = r->run = r->lost = r->lent = 0;
	if (SMLM_SERIAL_SEED != SEED_UART_KEPT)
		r->uart->discard(r);
	smlm_device_ready(r->ready);
	r->uart->unlock(before);
}

/* The storage is zero, so the room is empty. */
void
smlm_serial_reader_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_serial_half_t *half = state;
	smlm_serial_reader_t *r = storage;

	(void)strings;
	(void)end;
	r->uart = half->uart;
	r->bytes = (uint8_t *)&r[1];
	r->ready = ready;
	r->size = half->size;
	r->uart->listen(r, baud_of(parameters,
	    SMLM_KINDS_PARAMETER_Stream_reader_baud));
}

smlm_device_call_t *const
    smlm_serial_reader_calls[SMLM_KINDS_OPERATIONS_Stream_reader] = {
	[ROOM] = answer_room };
const smlm_scope_t
    smlm_serial_reader_scopes[SMLM_KINDS_OPERATIONS_Stream_reader] = {
	[TAKE] = { .open = open_take, .close = close_take } };
const uint8_t smlm_serial_reader_ends[SMLM_KINDS_ENDS_Stream_reader] = {
	SMLM_KINDS_END_Stream_reader_drop };

/* ------------------------------------------------------------- a writer */

/*
 * Starts what waits, once nothing runs.  Where nothing waits either, the room is
 * whole again, but not under a callback, whose bytes have their place already.
 */
static void
go_on(smlm_serial_writer_t *w)
{
	if (w->running > 0 && SMLM_SERIAL_SEED != SEED_START_OVER_START)
		return;
	if (w->gone < w->accepted) {
		w->running = w->accepted - w->gone;
		w->uart->start(w, w->bytes + w->gone, w->running);
	} else if (!w->lent || SMLM_SERIAL_SEED == SEED_WHOLE_WHILE_LENT) {
		w->accepted = w->gone = 0;
	}
}

void
smlm_serial_sent(smlm_serial_writer_t *w)
{
	const uint32_t before = w->uart->lock();

	w->gone += w->running;
	w->running = 0;
	if (w->gone == w->accepted) {
		w->ended = false;
		smlm_device_ready(w->ready);
	}
	go_on(w);
	w->uart->unlock(before);
}

static uint64_t
open_send(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_serial_writer_t *w = state;
	const uint32_t before = w->uart->lock();
	const uint32_t room = w->size - w->accepted;
	uint64_t answer = BUSY;

	(void)first;
	(void)second;
	(void)third;
	if (!w->lent && !w->ended && room > 0) {
		w->lent = true;
		*lent = (smlm_lent_t){ .room = w->bytes + w->accepted,
		    .length = room };
		answer = 0;
	}
	w->uart->unlock(before);
	return (answer);
}

static void
close_send(void *state, uint32_t count)
{
	smlm_serial_writer_t *w = state;
	const uint32_t before = w->uart->lock();

	w->lent = false;
	w->accepted += count;
	go_on(w);
	w->uart->unlock(before);
}

static void
discard_send(void *state)
{
	close_send(state, 0);
}

/*
 * The writer is busy from here until the accepted bytes, or under drop those that
 * the UART cannot give back, have left.  A second end finds the first one's
 * work under way and adds none.
 */
void
smlm_serial_writer_reset(void *state, uint32_t end)
{
	smlm_serial_writer_t *w = state;
	const uint32_t before = w->uart->lock();

	w->lent = false;
	if (end == DROP && w->running > 0 && !w->ended) {
		w->accepted = w->gone + w->running;
		if (SMLM_SERIAL_SEED != SEED_STOP_IGNORED)
			w->uart->stop(w);
	}
	w->ended = w->running > 0;
	if (!w->ended)
		smlm_device_ready(w->ready);
	go_on(w);
	w->uart->unlock(before);
}

/* The storage is zero, so nothing is accepted and nothing runs. */
void
smlm_serial_writer_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_serial_half_t *half = state;
	smlm_serial_writer_t *w = storage;

	(void)strings;
	(void)end;
	w->uart = half->uart;
	w->bytes = (uint8_t *)&w[1];
	w->ready = ready;
	w->size = half->size;
	w->uart->open(w, baud_of(parameters,
	    SMLM_KINDS_PARAMETER_Stream_writer_baud));
}

smlm_device_call_t *const
    smlm_serial_writer_calls[SMLM_KINDS_OPERATIONS_Stream_writer] = {
	[SEND] = NULL };
const smlm_scope_t
    smlm_serial_writer_scopes[SMLM_KINDS_OPERATIONS_Stream_writer] = {
	[SEND] = { open_send, close_send, discard_send } };
const uint8_t smlm_serial_writer_ends[SMLM_KINDS_ENDS_Stream_writer] = {
	SMLM_KINDS_END_Stream_writer_drain, SMLM_KINDS_END_Stream_writer_drop };
