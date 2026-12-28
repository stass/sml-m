/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of a board under Zephyr (serial_line.c) and its entries in the board's
 * table.  The chip has one controller for it and gives either half any pad, so a board
 * has two entries for each contact that is an output and an input, a Stream.reader and a
 * Stream.writer under the contact's name.
 *
 * A half on a pad is a unit, which has the pad and its half of the controller, so two
 * readers are never bound at once; and it names the controller as its whole, so the two
 * halves have one speed.  A half has one ready flag, whichever pad it is on.  The board's
 * board.h says where the numbers of the two halves begin among its pins,
 * SMLM_ZEPHYR_FIRST_HALF.  Only a firmware with the line's driver, SMLM_ZEPHYR_SERIAL,
 * has the entries.
 */

#ifndef SMLM_ZEPHYR_SERIAL_PADS_H
#define	SMLM_ZEPHYR_SERIAL_PADS_H

enum { SMLM_ZEPHYR_HALVES = 2 };

#ifdef SMLM_ZEPHYR_SERIAL

#include "board.h"
#include "serial.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"

/* The bytes of a half's room, and the one controller's number as a whole. */
enum { SMLM_ZEPHYR_SERIAL_ROOM = 256, SMLM_ZEPHYR_SERIAL_WHOLE = 1 };

/* An entry's own state: what the driver of every port has of a half, and its pad. */
typedef struct smlm_zephyr_serial_pad {
	smlm_serial_half_t	half;
	uint32_t		pad;
} smlm_zephyr_serial_pad_t;

extern const smlm_serial_uart_t	smlm_zephyr_serial_uart;
extern smlm_ready_t		smlm_zephyr_serial_ready[SMLM_ZEPHYR_HALVES];
extern const smlm_range_t	smlm_zephyr_serial_speeds[];
extern const uint8_t		smlm_zephyr_serial_speed_counts[];
smlm_device_configure_t		smlm_zephyr_serial_reader_configure;
smlm_device_configure_t		smlm_zephyr_serial_writer_configure;

/* The reception ends here, and a transfer that is out goes on to its end. */
void	smlm_zephyr_serial_quiesce(void);

/*
 * What makes of a list of a board's contacts the units' numbers, units and entries.  A
 * reader's storage has the controller's ring behind the room.
 */
#define	SMLM_ZEPHYR_SERIAL_NUMBER(id, printed, pad)			\
	SMLM_READER_UNIT_##id, SMLM_WRITER_UNIT_##id,
#define	SMLM_ZEPHYR_HALF_UNIT(number, pad, which)			\
	[number] = {							\
	    .pins = (const uint16_t[]){ (pad), SMLM_ZEPHYR_FIRST_HALF + (which) }, \
	    .pin_count = 2, .whole = SMLM_ZEPHYR_SERIAL_WHOLE },
#define	SMLM_ZEPHYR_SERIAL_UNIT(id, printed, pad)			\
	SMLM_ZEPHYR_HALF_UNIT(SMLM_READER_UNIT_##id, pad, 0)		\
	SMLM_ZEPHYR_HALF_UNIT(SMLM_WRITER_UNIT_##id, pad, 1)

#define	SMLM_ZEPHYR_HALF_ENTRY(number, printed, gpio, stream, way, which, ring) \
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_##stream],		\
	    .calls = smlm_serial_##way##_calls,				\
	    .scopes = smlm_serial_##way##_scopes,			\
	    .reset = smlm_serial_##way##_reset,				\
	    .configure = smlm_zephyr_serial_##way##_configure,		\
	    .state = (void *)(uintptr_t)&(const smlm_zephyr_serial_pad_t){ \
		.half = { .uart = &smlm_zephyr_serial_uart,		\
		    .size = SMLM_ZEPHYR_SERIAL_ROOM }, .pad = (gpio) },	\
	    .storage = SMLM_SERIAL_STORAGE(way,				\
		SMLM_ZEPHYR_SERIAL_ROOM + (ring)),			\
	    .ready = &smlm_zephyr_serial_ready[which],			\
	    .name = (printed), .admits = smlm_zephyr_serial_speeds,	\
	    .range_counts = smlm_zephyr_serial_speed_counts,		\
	    .ends = smlm_serial_##way##_ends,				\
	    .end_count = SMLM_KINDS_ENDS_##stream,			\
	    .unit = (number), .places = 1 },
#define	SMLM_ZEPHYR_SERIAL_ENTRY(id, printed, pad)			\
	SMLM_ZEPHYR_HALF_ENTRY(SMLM_READER_UNIT_##id, printed, pad,	\
	    Stream_reader, reader, 0, SMLM_ZEPHYR_LINE_RING)		\
	SMLM_ZEPHYR_HALF_ENTRY(SMLM_WRITER_UNIT_##id, printed, pad,	\
	    Stream_writer, writer, 1, 0)

#else

#define	SMLM_ZEPHYR_SERIAL_NUMBER(id, printed, pad)
#define	SMLM_ZEPHYR_SERIAL_UNIT(id, printed, pad)
#define	SMLM_ZEPHYR_SERIAL_ENTRY(id, printed, pad)

#endif

#endif /* !SMLM_ZEPHYR_SERIAL_PADS_H */
