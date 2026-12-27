/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Which board a command of board.h is for.
 *
 *  1. The USB devices are listed, and every serial port of a known bridge is
 *     opened and listened to; a port on which SMLMicro says who the board is has
 *     a board.  Nothing is written.
 *  2. With one board, and no --board, that is it.
 *  3. Otherwise each chip on USB that runs is heard as well, for its name.
 *  4. The board is the one that --board names, or else the one that the person
 *     chooses who is asked.
 */

#ifndef SMLM_BOARD_FIND_H
#define SMLM_BOARD_FIND_H

#include "board_work.h"

/*
 * Settles on the command's board: b->chosen, and b->device, or for a board on a
 * serial port b->where and its open port.  The outcome has every board that was
 * found, and the ports without one.  False when the command is over.
 */
bool	board_find(board_t *b);

#endif /* !SMLM_BOARD_FIND_H */
