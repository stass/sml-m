/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The file of the ready-made firmware for a board with an ESP32-S3,
 * smlmicro-RELEASE-BOARD.bin: what the board's flash holds from its first byte to the
 * end of the header's unit of the app slot.  It is judged whole before a board is
 * looked for.  Of what is in it only the board's name and the release are ever shown.
 */

#ifndef SMLM_FIRMWARE_FILE_H
#define SMLM_FIRMWARE_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "slot_report.h"
#include "smlm_slot.h"

/* The one length of such a file. */
#define	FIRMWARE_FILE_BYTES	SMLM_SLOT_ESP32S3_IMAGE_ADDRESS

/* The list of digests that lies beside the file, as sha256sum writes one. */
#define	FIRMWARE_LIST		"SHA256SUMS"

/* The room for a board's word in the file's name, with the byte that ends it. */
#define	FIRMWARE_WORD		32

/* The row-th board that a person can have, from 0; false past the last. */
bool	firmware_board(unsigned row, smlm_slot_esp32s3_board_t *board);

/* The board's word: its name in small letters, with hyphens for the spaces. */
void	firmware_word(smlm_slot_esp32s3_board_t board,
    char word[static FIRMWARE_WORD]);

/* The board whose word that is, in letters of either case; false: of none. */
bool	firmware_board_of(const char *word, smlm_slot_esp32s3_board_t *board);

/* A file that is whole and for that board: its FIRMWARE_FILE_BYTES bytes. */
typedef struct firmware firmware_t;

struct firmware {
	const uint8_t			*bytes;
	smlm_slot_esp32s3_board_t	 board;
	smlm_slot_identity_t		 identity;
};

typedef enum firmware_verdict {
	FIRMWARE_GOOD,
	FIRMWARE_NONE,		/* no firmware for the board, or not a whole one */
	FIRMWARE_UNLISTED,	/* the list has no digest of that name */
	FIRMWARE_DAMAGED,	/* its digest is another than the list's */
	FIRMWARE_OTHER_BOARD,	/* identity says for which */
	FIRMWARE_OTHER_FORMAT,	/* identity says of which release */
} firmware_verdict_t;

/*
 * Judges the size bytes, the file called name, for the board, with the list_size
 * bytes of the list.  *out is the firmware where it is good; its identity alone is
 * set where the verdict says so.
 */
firmware_verdict_t	firmware_judge(const uint8_t *bytes, size_t size,
    const char *name, const uint8_t *list, size_t list_size,
    smlm_slot_esp32s3_board_t board, firmware_t *out);

#endif /* !SMLM_FIRMWARE_FILE_H */
