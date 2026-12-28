/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial lines of a board of the port (uart.c) and their entries in the board's
 * table.  The chip gives each pad to one half of one UART, so a board has an entry
 * for each pad of its edge that has one, a Stream.reader or a Stream.writer under the
 * pad's name.
 *
 * A half on a pad is a unit, which has the pad and its half of the UART, so two
 * readers of one UART are never bound at once; and it names the UART as its whole, so
 * the two halves of one have one speed.  A half has one ready flag, whichever pad it is
 * on.
 */

#ifndef SMLM_RP2_SERIAL_PADS_H
#define	SMLM_RP2_SERIAL_PADS_H

#include "chip.h"
#include "serial.h"
#include "smlm_kinds.h"

/* The bytes of a half's room. */
enum { SMLM_RP2_SERIAL_ROOM = 256 };

/* An entry's own state: what the driver of every port has of a half, and its pad. */
typedef struct smlm_rp2_serial_pad {
	smlm_serial_half_t	half;
	uint32_t		pad;
} smlm_rp2_serial_pad_t;

/* The UART of a pad, and the number of its half: a writer's is even. */
#define	SMLM_RP2_UART_OF(pad)	(((pad) + 4) / 8 % SMLM_CHIP_UARTS)
#define	SMLM_RP2_HALF_OF(pad)	(SMLM_RP2_UART_OF(pad) * 2 + (pad) % 2)

extern const smlm_serial_uart_t	smlm_rp2_uarts[SMLM_CHIP_UARTS];
extern smlm_ready_t		smlm_rp2_serial_ready[SMLM_CHIP_UARTS * 2];
extern const smlm_range_t	smlm_rp2_serial_speeds[];
smlm_device_configure_t		smlm_rp2_serial_reader_configure;
smlm_device_configure_t		smlm_rp2_serial_writer_configure;

/* A pad of a list of one half, which is refused where the chip gives it another role. */
#define	SMLM_RP2_SERIAL_PAD(pad, odd)					\
	((pad) + 0 * sizeof(struct {					\
	    static_assert((pad) % 2 == (odd) && SMLM_CHIP_HAS_UART(pad),	\
		"the half that the chip gives the pad");		\
	    char some; }))

/* What makes of a list of a board's pads the units' numbers, units and entries. */
#define	SMLM_RP2_SERIAL_NUMBER(id, printed, pad)	SMLM_SERIAL_UNIT_##id,
#define	SMLM_RP2_SERIAL_UNIT(id, pad, odd)				\
	[SMLM_SERIAL_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ SMLM_RP2_SERIAL_PAD(pad, odd),	\
		SMLM_RP2_FIRST_HALF + SMLM_RP2_HALF_OF(pad) },		\
	    .pin_count = 2, .whole = 1 + SMLM_RP2_UART_OF(pad) },
#define	SMLM_RP2_READER_UNIT(id, printed, pad)				\
	SMLM_RP2_SERIAL_UNIT(id, pad, 1)
#define	SMLM_RP2_WRITER_UNIT(id, printed, pad)				\
	SMLM_RP2_SERIAL_UNIT(id, pad, 0)

#define	SMLM_RP2_SERIAL_ENTRY(id, printed, gpio, stream, way)		\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_##stream],		\
	    .calls = smlm_serial_##way##_calls,				\
	    .scopes = smlm_serial_##way##_scopes,			\
	    .reset = smlm_serial_##way##_reset,				\
	    .configure = smlm_rp2_serial_##way##_configure,		\
	    .state = (void *)(uintptr_t)&(const smlm_rp2_serial_pad_t){	\
		.half = { .uart = &smlm_rp2_uarts[SMLM_RP2_UART_OF(gpio)], \
		    .size = SMLM_RP2_SERIAL_ROOM }, .pad = (gpio) },	\
	    .storage = SMLM_SERIAL_STORAGE(way, SMLM_RP2_SERIAL_ROOM),	\
	    .ready = &smlm_rp2_serial_ready[SMLM_RP2_HALF_OF(gpio)],	\
	    .name = (printed), .admits = smlm_rp2_serial_speeds,	\
	    .ends = smlm_serial_##way##_ends,				\
	    .end_count = SMLM_KINDS_ENDS_##stream,			\
	    .unit = SMLM_SERIAL_UNIT_##id, .places = 1 },
#define	SMLM_RP2_READER_ENTRY(id, printed, pad)				\
	SMLM_RP2_SERIAL_ENTRY(id, printed, pad, Stream_reader, reader)
#define	SMLM_RP2_WRITER_ENTRY(id, printed, pad)				\
	SMLM_RP2_SERIAL_ENTRY(id, printed, pad, Stream_writer, writer)

#endif /* !SMLM_RP2_SERIAL_PADS_H */
