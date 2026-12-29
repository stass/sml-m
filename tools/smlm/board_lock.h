/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The locks that a command has on the boards of this computer: one for each
 * place, as in usb_devices.h, under the user's home directory.  They hold between
 * the commands of one user that take them: smlm, and the runner of the tests on
 * an RP2040 and an RP2350.
 */

#ifndef SMLM_BOARD_LOCK_H
#define SMLM_BOARD_LOCK_H

#include "board.h"

#define	BOARD_LOCK_DIRECTORY	".smlm-board"

/* Those that are held: the place and the open file of each. */
typedef struct board_locks board_locks_t;

struct board_locks {
	size_t		count;
	struct {
		char	place[USB_PLACE];
		int	file;
	}		items[BOARDS_KEPT];
};

/*
 * Takes the lock of the place, whose name has letters, digits, points and
 * hyphens alone.  0, also for one that is held here already; EWOULDBLOCK while another
 * command has it; or the number of the reason why it could not be taken.  Each
 * program started while it is held keeps it too, until that program ends.
 */
int	board_locks_take(board_locks_t *locks, const char *home,
	    const char *place);

/* Gives back all but that of the place, or with NULL all. */
void	board_locks_keep(board_locks_t *locks, const char *place);

#endif /* !SMLM_BOARD_LOCK_H */
