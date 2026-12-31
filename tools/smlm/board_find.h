/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Which board a command of board.h is for.
 *
 *  1. The USB devices are listed, and every serial port of a known bridge is
 *     opened and listened to; a port on which SML/M says who the board is has
 *     a board.  Nothing is written.
 *  2. With one board, and no --board, that is it.
 *  3. Otherwise each chip on USB that runs is heard as well, for its name.
 *  4. The board is the one that --board names, or else the one that the person
 *     chooses who is asked.
 *  5. The watch is on no port, and is looked for over Bluetooth only where --board
 *     gives a part of its name and names no board that is attached: a search takes
 *     long, and the system asks the person to allow it.
 *
 * An installation of a firmware looks at the ports of ESP32-S3s alone, and step 2 is
 * not for it: a person is asked about the only one too.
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

/*
 * Whether the board whose loader gives this identity is the one that was
 * chosen.  Every command asks it before the first byte that changes a board: the
 * name heard at the choice came in a line without a check, and the loader's is
 * sure.
 *
 *  - A board on USB, or whose port leaves with it, has to have the name that
 *    was heard, if one was: another can have taken its place in a reset.
 *  - A bridge's port stays open, and letters can be lost on the wire behind it.
 *    So the loader's name is held to what the person chose by: it has to have
 *    the part of a name that --board gives, or be the name that the list showed.
 *    A board chosen by its port or its place, or as the only one, is the one on
 *    that port, whatever its name.
 */
bool	board_is_confirmed(const board_t *b,
	    const smlm_slot_identity_t *identity);

#endif /* !SMLM_BOARD_FIND_H */
