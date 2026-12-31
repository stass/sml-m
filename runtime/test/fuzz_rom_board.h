/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/*
 * A command of smlm's on an ESP32-S3 whose loader says anything (rom_board.h).  The
 * first byte has the flags; with SMLM_FUZZ_ROM_BOARD_STALE the next is a count, and so
 * many bytes stand on the port before the loader is there.  Then comes, for each command that smlm sends, a byte:
 * below SMLM_FUZZ_ROM_BOARD_HONEST that many bytes follow that the port gives instead
 * of the answer, and from there on so many less follow before the answer that an
 * honest loader gives.  What is left once the chip was reset into its firmware is
 * the firmware's.  Past the input's end every answer is honest.
 *
 * The promises: the command ends, in bounded time and commands; whatever was answered,
 * it sends only commands that it can build, with every erase and write inside the slot
 * and every register, its value and its mask those of an operation; a load sends none
 * that erases or writes before the identity line was read; an installation's lie inside
 * the firmware's file, nothing behind the first unit is written while that holds
 * anything but erased bytes, and what is told as installed is so; and once an answer
 * named a chip that is another, restricted or sealed, none that changes it.
 */

#ifndef SMLM_FUZZ_ROM_BOARD_H
#define SMLM_FUZZ_ROM_BOARD_H

#include <stddef.h>
#include <stdint.h>

enum {
	SMLM_FUZZ_ROM_BOARD_STOP = 1,	/* smlm stop, not smlm run */
	SMLM_FUZZ_ROM_BOARD_LOST = 2,	/* the port goes with the input */
	SMLM_FUZZ_ROM_BOARD_STALE = 4,
	/*
	 * smlm install, of 33,000 commands: its port goes with the input as well, but for
	 * an input that is this byte alone, whose installation is whole.  The next byte
	 * says how many honest answers go first, so that the others can come at any step:
	 * so many as it is, or all before the last write, or all but ten in the end.
	 */
	SMLM_FUZZ_ROM_BOARD_INSTALL = 8,
	SMLM_FUZZ_ROM_BOARD_LAST_WRITE = 254,
	SMLM_FUZZ_ROM_BOARD_LAST_READS = 255,
};

#define	SMLM_FUZZ_ROM_BOARD_HONEST	128

/* How much of the file that it installs is not erased. */
#define	SMLM_FUZZ_ROM_BOARD_FIRMWARE	9000

/* The image that it loads: so many bytes that are zero. */
#define	SMLM_FUZZ_ROM_BOARD_IMAGE	3000

/* Runs the command over the input; aborts if a promise is broken. */
int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_ROM_BOARD_H */
