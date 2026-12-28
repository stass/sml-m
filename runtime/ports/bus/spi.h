/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Parts on an SPI bus on every port: the one driver of the kind Spi.device,
 * over a bus that its clients share.  A port adds the driver of its controller,
 * which is a smlm_bus_driver_t and an attach.
 *
 * A device's state is a smlm_spi_part_t with its room, in the storage of the
 * device's place.  The driver declares neither, so a part that no program names
 * takes no memory.
 */

#ifndef SMLM_SPI_H
#define	SMLM_SPI_H

#include <stdint.h>

#include "bus.h"
#include "smlm_kind_Spi_device.h"

/*
 * A part as its line in the project file states it.  A start is handed its
 * client, which is its first member.  The client's part is the select pad's
 * entry, by its place in the board's table; its bytes are the room.  The controller's
 * attach may write what its start needs over the rate, the mode and the client's part,
 * which nothing else reads behind it.
 */
typedef struct smlm_spi_part {
	smlm_bus_client_t	client;
	uint32_t		rate;	/* hertz, the most for this part here */
	uint32_t		mode;	/* 0 to 3 */
	uint8_t			room[];
} smlm_spi_part_t;

/*
 * A bus, the state of its entry in the board's table: the unit that its parts
 * share, the bytes of each part's room, which are the most that an exchange
 * sends or brings back, and the fastest clock, in hertz, of a part whose line
 * states a faster one.
 *
 * attach is the controller's configuration, called once for each part, at the
 * part's, before any start: it drives the part's select high.  The bus's three
 * pads become the controller's behind the last of these calls, at the first
 * start, so that no part sees a line move while its select floats.
 */
typedef struct smlm_spi_bus {
	smlm_bus_t	*unit;
	void		(*attach)(smlm_spi_part_t *part);
	uint32_t	 room;
	uint32_t	 fastest;
} smlm_spi_bus_t;

/*
 * The controller's side of the unit.  Every transfer ends by itself, so it adds
 * a start and a lock, and has the two functions here, which do nothing, for its
 * abort and its alarm.
 *
 * A start is one transfer, whose bytes go highest bit first at the part's rate
 * or the next below it that the controller can make, in the part's mode.  It
 * changes the clock while every select is high, lowers the part's select, sends
 * count bytes and drops what arrives meanwhile, brings wanted bytes back while
 * it sends zeros, and raises the select.  The select is low for the select time
 * of the bus before the first edge of the clock and behind the end of the last
 * clock, and every select was high for as long before one falls.  That time is
 * a constant of the controller.  With neither bytes to send nor any wanted it
 * moves no line.  Its one report comes from its handler, with every select
 * high, also then.  A program can ask for an exchange of nothing, and one that
 * is never reported would hold the bus.
 *
 * No program and no part can keep a transfer from its end, so a turn that does
 * not end is a failure of the firmware, and until the board is reset its device
 * is busy.  The controller tells the port how long the turn at the hardware has
 * lasted, by which the port's loop finds such a one.
 *
 * SMLM_SPI_FAILED is an error that the controller found itself.
 */
enum { SMLM_SPI_FAILED = SMLM_BUS_DRIVER_ERRORS };

void	smlm_spi_no_abort(smlm_bus_t *unit);
void	smlm_spi_no_alarm(smlm_bus_t *unit, uint64_t at);

/*
 * The one report of a start, which a controller calls in the place of
 * smlm_bus_report and on its terms: with the error above, or with 0 for a
 * transfer whose wanted bytes have all arrived.
 */
void	smlm_spi_report(smlm_bus_t *unit, uint32_t error);

/*
 * The unit of a bus over a controller.  The driver tells it one time at every
 * call, so neither bound ever passes: no exchange here is given up.
 */
#define	SMLM_SPI_UNIT(controller)					\
	{ .driver = (controller), .turn_bound = UINT32_MAX,		\
	    .answer_bound = UINT32_MAX }

extern smlm_kinds_calls_Spi_device_t	smlm_spi_calls;
extern smlm_kinds_scopes_Spi_device_t	smlm_spi_scopes;
smlm_device_configure_t			smlm_spi_configure;

/* The kind's one end policy: an exchange on the wire runs to its end. */
extern const uint8_t	smlm_spi_every_end[SMLM_KINDS_ENDS_Spi_device];

/*
 * The entry of a bus of the unit in, under the name printed: shared is the unit
 * that its parts share and attaches the controller's attach.  At most count
 * parts have it at once, each with room_bytes of room and a flag of flags.  A
 * line states a clock from slowest on, in hertz, and one above most runs at
 * that.
 */
#define	SMLM_SPI_ENTRY(in, printed, shared, attaches, count, flags,	\
	    room_bytes, slowest, most)					\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Spi_device],	\
	    .calls = smlm_spi_calls, .scopes = smlm_spi_scopes,		\
	    .reset = smlm_bus_reset, .configure = smlm_spi_configure,	\
	    .state = (void *)(uintptr_t)&(const smlm_spi_bus_t){	\
		.unit = (shared), .attach = (attaches),			\
		.room = (room_bytes), .fastest = (most) },		\
	    .ready = (flags), .name = (printed),			\
	    .admits = (const smlm_range_t[]){				\
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = {		\
		    SMLM_KINDS_LEAST_Spi_device_mode,			\
		    SMLM_KINDS_GREATEST_Spi_device_mode },		\
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = {		\
		    (slowest), SMLM_KINDS_GREATEST_Spi_device_rate },	\
		[SMLM_KINDS_PARAMETER_Spi_device_select] = {		\
		    SMLM_KINDS_LEAST_Spi_device_select,			\
		    SMLM_KINDS_GREATEST_Spi_device_select } },		\
	    .ends = smlm_spi_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_Spi_device, .unit = (in),	\
	    .places = (count),						\
	    .storage = { .fixed = sizeof(smlm_spi_part_t) + (room_bytes) } }

#endif /* !SMLM_SPI_H */
