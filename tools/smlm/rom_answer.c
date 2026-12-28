/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The answers of the loader in the ESP32-S3's ROM (rom_answer.h). */

#include <string.h>

#include "rom_answer.h"

/*
 * An answer has a head, which is the direction, the command's number, the count of
 * the bytes behind the head and four bytes that no command of smlm's uses, then
 * what it gives, and a tail, which is whether the command failed, the reason and
 * two bytes that mean nothing.
 */
enum {
	HEAD = 8,
	TAIL = 4,
	IS_ANSWER = 1,
};

static_assert(sizeof((rom_reader_t){ 0 }.bytes) ==
    HEAD + ROM_ANSWER_BYTES + TAIL, "the reader has room for each answer");

void
rom_reader_begin(rom_reader_t *reader)
{
	*reader = (rom_reader_t){ 0 };
}

/* Whether the frame that a mark has ended is an answer, and *out then. */
static bool
read_answer(const rom_reader_t *reader, rom_answer_t *out)
{
	const uint8_t *const b = reader->bytes;
	size_t behind;

	if (reader->broken || reader->escaped || reader->count < HEAD + TAIL)
		return (false);
	behind = b[2] | (size_t)b[3] << 8;
	if (b[0] != IS_ANSWER || behind != reader->count - HEAD)
		return (false);
	*out = (rom_answer_t){ .command = b[1], .count = behind - TAIL,
	    .failed = b[reader->count - TAIL] != 0,
	    .error = b[reader->count - TAIL + 1] };
	memcpy(out->bytes, b + HEAD, out->count);
	return (true);
}

bool
rom_reader_take(rom_reader_t *reader, uint8_t byte, rom_answer_t *out)
{
	bool whole;

	/* A mark that ends a frame begins the next too, should one be lost. */
	if (byte == ROM_FRAME_MARK) {
		whole = read_answer(reader, out);
		rom_reader_begin(reader);
		return (whole);
	}
	if (byte == ROM_FRAME_ESCAPE && !reader->escaped) {
		reader->escaped = true;
		return (false);
	}
	if (reader->escaped) {
		reader->escaped = false;
		if (byte == ROM_FRAME_FOR_MARK)
			byte = ROM_FRAME_MARK;
		else if (byte == ROM_FRAME_FOR_ESCAPE)
			byte = ROM_FRAME_ESCAPE;
		else
			reader->broken = true;
	}
	if (reader->count == sizeof(reader->bytes))
		reader->broken = true;
	else
		reader->bytes[reader->count++] = byte;
	return (false);
}
