/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A command of board.h under way, for the sources that do its work and for no
 * other: board.c, board_find.c and serial_board.c.
 */

#ifndef SMLM_BOARD_WORK_H
#define SMLM_BOARD_WORK_H

#include "board.h"
#include "sha256.h"

#define	FILE_PATH	1024

/* By what the command's board was chosen. */
typedef enum board_choice {
	BOARD_BY_PLACE,		/* its port or its place, or it is the only one */
	BOARD_BY_NAME,		/* the part of a name that --board gives */
	BOARD_BY_LIST,		/* a person who saw the list of names */
} board_choice_t;

/*
 * chosen is the command's board among the outcome's, once it is settled on, and
 * choice says by what.
 * device is that chip on USB, as last taken from the list; ran says that a firmware
 * ran on it when the command began.  serial: the board is the one heard on the
 * serial port where instead, open as port, or -1 while it is not.
 * radio_waited: the radio had its time to start and is not waited for again.
 */
typedef struct board {
	const board_host_t	*host;
	const uint8_t		*image;
	size_t			 size;
	board_outcome_t		*out;
	const board_seen_t	*chosen;
	board_choice_t		 choice;
	usb_device_t		 device;
	bool			 ran;
	bool			 serial;
	serial_port_t		 where;
	int			 port;
	bool			 radio_waited;
	uint8_t			 digest[SMLM_SHA256_BYTES];
	char			 image_path[FILE_PATH];
	char			 header_path[FILE_PATH];
} board_t;

/* The one way a step fails: it says how the command ended. */
static inline bool
board_fail(board_t *b, board_end_t end)
{
	b->out->end = end;
	return (false);
}

static inline int64_t
board_now(const board_t *b)
{
	return (b->host->now_ms(b->host->context));
}

/* A short wait; false, with the end said, once the person interrupted. */
bool		board_pause(board_t *b, int ms);

/* The settled list of devices; false, with the end said, when none comes. */
bool		board_list(board_t *b, usb_devices_t *out);

/*
 * One more byte of the board's reports, as smlm_slot_reader_take() has it.  A report
 * of the command's program is damaged if it gives the program a heap that no load of
 * the image gives.
 */
smlm_slot_reading_t	board_take(const board_t *b, smlm_slot_reader_t *reader,
			    uint8_t byte);

/*
 * What a whole report says of the command.  BOARD_NOT_STARTED is of an app that
 * may still start: a later report can say more.
 */
board_end_t	board_judge(const board_t *b, const smlm_slot_report_t *report);

#endif /* !SMLM_BOARD_WORK_H */
