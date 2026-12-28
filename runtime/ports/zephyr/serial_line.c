/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of a board's programs (serial_pads.h): the one driver of a line
 * (serial.h) over the chip's controller, which the glue knows (smlm_zephyr.h).
 */

#include <stddef.h>

#include "serial_pads.h"

/*
 * Whom the bytes that arrive are for, from the reader's configuration to the port's
 * quiescing, and whose transfer is out; each is null without one.
 */
static smlm_serial_reader_t *reader;
static smlm_serial_writer_t *writer;

smlm_ready_t smlm_zephyr_serial_ready[SMLM_ZEPHYR_HALVES];

#define	SPEED(baud)	{ (baud), (baud) },
const smlm_range_t smlm_zephyr_serial_speeds[] = {
	SMLM_ZEPHYR_LINE_SPEEDS(SPEED)
};
const uint8_t smlm_zephyr_serial_speed_counts[] = {
	sizeof(smlm_zephyr_serial_speeds) / sizeof(smlm_zephyr_serial_speeds[0])
};
static_assert(SMLM_KINDS_PARAMETERS_Stream_reader == 1 &&
    SMLM_KINDS_PARAMETERS_Stream_writer == 1, "the speed alone has a list");

/* ---- what the driver of a line calls ---- */

static void
line_listen(smlm_serial_reader_t *listens, uint32_t baud)
{
	reader = listens;
	smlm_zephyr_line_receive(listens->bytes + listens->size, baud);
}

static void
line_discard(smlm_serial_reader_t *ends)
{
	(void)ends;
	smlm_zephyr_line_drop();
}

static void
line_open(smlm_serial_writer_t *opens, uint32_t baud)
{
	(void)opens;
	smlm_zephyr_line_transmit(baud);
}

static void
line_start(smlm_serial_writer_t *sends, const uint8_t *bytes, uint32_t count)
{
	writer = sends;
	smlm_zephyr_line_send(bytes, count);
}

static void
line_stop(smlm_serial_writer_t *ends)
{
	(void)ends;
	smlm_zephyr_line_stop();
}

const smlm_serial_uart_t smlm_zephyr_serial_uart = {
	.listen = line_listen, .discard = line_discard, .open = line_open,
	.start = line_start, .stop = line_stop,
	.lock = smlm_zephyr_line_lock, .unlock = smlm_zephyr_line_unlock };

/* ---- what the glue calls ---- */

void
smlm_zephyr_line_arrived(const uint8_t *bytes, uint32_t count)
{
	smlm_serial_arrived(reader, bytes, count);
	smlm_zephyr_doorbell_ring();
}

void
smlm_zephyr_line_missed(uint32_t count)
{
	smlm_serial_missed(reader, count);
	smlm_zephyr_doorbell_ring();
}

void
smlm_zephyr_line_sent(void)
{
	smlm_serial_writer_t *const sent = writer;

	writer = NULL;
	smlm_serial_sent(sent);
	smlm_zephyr_doorbell_ring();
}

/* ---- the entries ---- */

void
smlm_zephyr_serial_reader_configure(void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[], const uint8_t strings[],
    uint32_t end)
{
	smlm_zephyr_serial_pad_t *const pad = state;

	smlm_zephyr_line_claim(pad->pad, true);
	smlm_serial_reader_configure(&pad->half, ready, storage, parameters, strings,
	    end);
}

void
smlm_zephyr_serial_writer_configure(void *state, smlm_ready_t *ready,
    void *storage, const int64_t parameters[], const uint8_t strings[],
    uint32_t end)
{
	smlm_zephyr_serial_pad_t *const pad = state;

	smlm_zephyr_line_claim(pad->pad, false);
	smlm_serial_writer_configure(&pad->half, ready, storage, parameters, strings,
	    end);
}

void
smlm_zephyr_serial_quiesce(void)
{
	smlm_zephyr_line_end();
	reader = NULL;
}
