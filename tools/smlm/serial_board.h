/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A command of board.h on a board that its own firmware loads over the serial
 * port of its console.
 *
 *  1. The port is one on which SMLMicro said who the board is (board_find.h),
 *     and is open.
 *  2. The command draws a number, which every line that it sends carries, and
 *     acts on no line of a loader and no report without it.
 *  3. The request brings the board into its loader, whose opening line answers
 *     and has to name the board that was chosen (board_is_confirmed()).
 *  4. A clear, or begin, the image's frames in turn and end, each sent once the
 *     one before is answered; the board then restarts by itself.
 *  5. A report with the number says the result.
 *
 * A frame that is refused or not answered in time starts the command over with
 * the request, a few times.  A bridge's port stays open, so everything goes to the
 * board that was heard.  A board that is its own port takes it from the bus at each
 * reset: the one at the same place is then opened as it comes back, and nothing is
 * written to it before it has said that it is SMLMicro's; no frame goes to a loader
 * that lacks the command's number or names another board.
 *
 * The watch differs in two things.  Its button opens its loader, not a request, and
 * its firmware draws the number: the command takes the number from an opening line
 * that says so, and to start over is to wait for the next such line.  Its port is a
 * program's that carries its lines over Bluetooth and comes back to it by itself
 * after each reset, so it stays open as a bridge's does; once that program ends, the
 * watch is not looked for again.
 */

#ifndef SMLM_SERIAL_BOARD_H
#define SMLM_SERIAL_BOARD_H

#include "board_work.h"

/*
 * How long a port is listened to for a board's name: one interval between two
 * reports, and the longest of them, with room to spare.
 */
#define	SERIAL_LISTEN_MS	(3 * SMLM_SLOT_REPORT_INTERVAL_MS)

/*
 * Puts the program into the slot of the board that was found, or removes the
 * one there.  True when a report said that it runs, or that there is none.
 */
bool	serial_board_write(board_t *b);

/* Whether the port is open, or the list has one of its kind at its place. */
bool	serial_board_attached(board_t *b);

/* Opens the board's port, unless it is open, to listen. */
bool	serial_board_open(board_t *b);

/* Closes the board's port, if it is open. */
void	serial_board_close(board_t *b);

/* Closes the port, which was lost, and says how a command ends by that. */
board_end_t	serial_board_lost(board_t *b);

#endif /* !SMLM_SERIAL_BOARD_H */
