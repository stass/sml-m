/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm install [--board WHICH] BOARD [FILE]: writes the ready-made firmware on a board
 * with an ESP32-S3.  BOARD is the word for the board's kind, which the chip cannot
 * say.  FILE is the firmware's; without it, that of this release in the installation
 * that this smlm is part of.  The file is judged (firmware_file.h) before a port is
 * opened, and the person is told what is erased before a board is chosen.
 */

#ifndef SMLM_INSTALL_COMMAND_H
#define SMLM_INSTALL_COMMAND_H

#include <stdbool.h>

/*
 * The whole command.  False, with nothing done, when the arguments are not its own;
 * otherwise smlm's exit status is in *status, and a signal that ended the command
 * in *signo, which is otherwise 0.
 */
bool	install_command(int argc, char *argv[], int *status, int *signo);

#endif /* !SMLM_INSTALL_COMMAND_H */
