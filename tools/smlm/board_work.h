/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A command of board.h under way, for the sources that do its work and for no
 * other: board.c, board_console.c, board_find.c, serial_board.c and rom_board.c.
 */

#ifndef SMLM_BOARD_WORK_H
#define SMLM_BOARD_WORK_H

#include "board.h"
#include "board_lines.h"
#include "sha256.h"

#define	FILE_PATH	1024

/*
 * How long a report is waited for on a console that is open: to the end of the longest
 * one, which may have begun just ahead of the listening, then the interval between two,
 * then all of the next; with room to spare.
 */
#define	BOARD_LISTEN_MS	(2 * SMLM_SLOT_REPORT_WIRE_MS +			\
	SMLM_SLOT_REPORT_INTERVAL_MS + 500)

/* By what the command's board was chosen. */
typedef enum board_choice {
	BOARD_BY_PLACE,		/* its port or its place, or it is the only one */
	BOARD_BY_NAME,		/* the part of a name that --board gives */
	BOARD_BY_LIST,		/* a person who saw the list of names */
} board_choice_t;

/*
 * The one reader of the board's console: what it gave last, count bytes of which at were
 * taken, and the readers of its reports and of its single lines.  identified: a
 * report of this opening said that the program is the command's, so what the program
 * says is shown.
 */
typedef struct board_stream {
	uint8_t			 bytes[256];
	size_t			 at;
	size_t			 count;
	smlm_slot_reader_t	 reader;
	board_lines_t		 lines;
	bool			 identified;
} board_stream_t;

/*
 * chosen is the command's board among the outcome's, once it is settled on, and
 * choice says by what.
 * device is that chip on USB, as last taken from the list; ran says that a firmware
 * ran on it when the command began.  serial: the board is the one heard on the
 * serial port where instead, open as port, or -1 while it is not; console_open is the
 * same of the console of a chip on USB.
 * numbered: a report counts only with the command's number, which is number.
 * texts counts what the program says.  stays: the command listens to a program that
 * it has loaded, and ends once nobody reads its words.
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
	bool			 console_open;
	board_stream_t		 stream;
	bool			 numbered;
	uint32_t		 number;
	text_count_t		 texts;
	bool			 stays;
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

/* A board that its chip's ROM loads has one port for a command (rom_board.h). */
static inline bool
board_has_one_port(const board_t *b)
{
	return (b->serial && b->where.bridge->rom);
}

/*
 * The board's console, or its serial port: whether it is open; opened with the stream
 * begun, unless it is open already; and closed.
 */
bool		board_console_is_open(const board_t *b);
bool		board_console_open(board_t *b);
void		board_console_close(board_t *b);

/*
 * Prepares the stream's readers for lines that may begin anywhere, whose program is not
 * known; and with board_stream_begin() drops what was read and not taken as well.
 */
void		board_reader_begin(board_t *b);
void		board_stream_begin(board_t *b);

/*
 * One more byte of the board's reports, as smlm_slot_reader_take() has it of the
 * stream's reader.  A report of the command's program is damaged if it gives the
 * program a heap that no load of the image gives.  What the program says is
 * handed to the host here, whatever the byte is read for.
 */
smlm_slot_reading_t	board_take(board_t *b, uint8_t byte);

/* Tells the host that the program runs, once in a command. */
void		board_tell_running(board_t *b);

/* Whether the command is to end, with the program left as it is. */
bool		board_is_over(const board_t *b);

/* What ended a listening to the open console. */
typedef enum board_heard {
	BOARD_HEARD_REPORT,		/* a whole one, in the stream's reader */
	BOARD_HEARD_NOTHING,		/* the time ended */
	BOARD_HEARD_OTHER_FORMAT,	/* the outcome's identity says which */
	BOARD_HEARD_LOADER,		/* a loader's line: the program was ended */
	BOARD_HEARD_LOSS,		/* of the console, which is closed */
	BOARD_HEARD_END,		/* board_is_over() */
} board_heard_t;

/* Listens to the open console until then, or until something is heard. */
board_heard_t	board_listen(board_t *b, int64_t until);

/*
 * What a whole report says of the command.  BOARD_NOT_STARTED is of an app that
 * may still start: a later report can say more.
 */
board_end_t	board_judge(const board_t *b, const smlm_slot_report_t *report);

#endif /* !SMLM_BOARD_WORK_H */
