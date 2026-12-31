/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A command of board.h on a board that the loader in its chip's ROM loads, over
 * the serial port that the chip has of its own (rom_command.h).
 *
 *  1. The port's two lines reset the chip into that loader, whatever its firmware
 *     does.  The port may go with that reset and come back at its place.  What it
 *     gives before it is quiet for the first time is dropped.
 *  2. The loader has to be an ESP32-S3's that reads flash and asks for no signed or
 *     encrypted firmware.  Any other is sent nothing that changes it.
 *  3. The firmware in flash has to be one that no installation left in part: the end of
 *     its first erase unit, which an installation erases first and writes last, is
 *     not erased.
 *  4. The identity line in flash has to be SML/M's, of the slot's format, and of
 *     a board that this smlm has the flash's size of.
 *  5. The header's unit is erased and read back.  For a program the image is
 *     written, then the header, and that is read back too.
 *  6. The lines reset the chip into its firmware.
 *  7. Of a program a whole report says how it fares.
 *
 * The loader's answers carry no number, so what is said of a command is what its
 * own port gave.  From step 5 on a port that goes ends the command, a stay with the
 * program too, and no board is looked for again; and a report counts only behind the
 * loader's last answer.  A command that fails has the chip start its firmware again only
 * where it saw that step 3 holds, or that the chip is none that smlm installs on.
 *
 * An installation of the firmware enters the loader by the same steps 1 and 2 and
 * keeps the same rule of one port.  Whatever flash holds is replaced, so no identity
 * is read: the first erase unit is erased and read back, all behind it is written and
 * compared with the file, then the first unit is written and the whole file compared.
 * Both comparisons are by a digest that the loader makes of flash.  The last write begins
 * within a bound, however long the loader takes for each answer, or the command ends.
 */

#ifndef SMLM_ROM_BOARD_H
#define SMLM_ROM_BOARD_H

#include "board_work.h"
#include "firmware_file.h"

/* How a person takes a chip into its loader. */
#define	ROM_BOARD_BY_HAND						\
	"hold BOOT while you press RESET, or, on a T-Deck, hold the trackball "	\
	"while you switch it on"

/*
 * The command on the chosen port.  True when the slot is as asked, and with a
 * program when it runs, too; out->end says more.
 */
bool	rom_board_write(board_t *b);

/*
 * Writes the firmware's file on the chosen port's chip.  True once the digest of flash
 * was the file's; out->in_loader then says that the firmware was not seen to start.
 */
bool	rom_board_install(board_t *b, const firmware_t *firmware);

/* The words for an end of such a command, or false for one that has the common ones. */
bool	rom_board_say(FILE *to, const board_outcome_t *o);

#endif /* !SMLM_ROM_BOARD_H */
