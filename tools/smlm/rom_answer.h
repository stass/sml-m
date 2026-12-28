/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the loader in the ESP32-S3's ROM answers: frames between two marks, each
 * the answer to one command.  The bytes are untrusted, and whatever stands between
 * two marks and is no answer is passed over, the text that the ROM and a firmware
 * write among it.
 */

#ifndef SMLM_ROM_ANSWER_H
#define SMLM_ROM_ANSWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The most bytes that an answer carries: one read of flash. */
#define	ROM_ANSWER_BYTES	64

/* The mark at both ends of a frame, and what stands for it and for itself in one. */
#define	ROM_FRAME_MARK		0xC0
#define	ROM_FRAME_ESCAPE	0xDB
#define	ROM_FRAME_FOR_MARK	0xDC
#define	ROM_FRAME_FOR_ESCAPE	0xDD

/*
 * An answer to the command of that number.  The loader refused the command where
 * failed is set, error being its reason; the count bytes are what it gave.
 */
typedef struct rom_answer rom_answer_t;

struct rom_answer {
	uint8_t		command;
	bool		failed;
	uint8_t		error;
	size_t		count;
	uint8_t		bytes[ROM_ANSWER_BYTES];
};

/* The frame that is being read, its count bytes so far; broken: it is no answer. */
typedef struct rom_reader rom_reader_t;

struct rom_reader {
	size_t		count;
	bool		escaped;
	bool		broken;
	uint8_t		bytes[8 + ROM_ANSWER_BYTES + 4];
};

/* A reader that begins with the next byte. */
void	rom_reader_begin(rom_reader_t *reader);

/* One more byte: true, with the answer in *out, when it ends one. */
bool	rom_reader_take(rom_reader_t *reader, uint8_t byte, rom_answer_t *out);

#endif /* !SMLM_ROM_ANSWER_H */
