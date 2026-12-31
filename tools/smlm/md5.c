/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The MD5 digest (md5.h), written from the description in RFC 1321. */

#include <string.h>

#include "md5.h"

enum {
	BLOCK = 64,
	/* The message's length in bits ends the last block. */
	LENGTH_BYTES = 8,
	LENGTH_AT = BLOCK - LENGTH_BYTES,
	WORDS = 4,
};

/* What each step adds: the whole part of 2^32 * |sin(step + 1)|. */
static const uint32_t	added[BLOCK] = {
	0xD76AA478, 0xE8C7B756, 0x242070DB, 0xC1BDCEEE,
	0xF57C0FAF, 0x4787C62A, 0xA8304613, 0xFD469501,
	0x698098D8, 0x8B44F7AF, 0xFFFF5BB1, 0x895CD7BE,
	0x6B901122, 0xFD987193, 0xA679438E, 0x49B40821,
	0xF61E2562, 0xC040B340, 0x265E5A51, 0xE9B6C7AA,
	0xD62F105D, 0x02441453, 0xD8A1E681, 0xE7D3FBC8,
	0x21E1CDE6, 0xC33707D6, 0xF4D50D87, 0x455A14ED,
	0xA9E3E905, 0xFCEFA3F8, 0x676F02D9, 0x8D2A4C8A,
	0xFFFA3942, 0x8771F681, 0x6D9D6122, 0xFDE5380C,
	0xA4BEEA44, 0x4BDECFA9, 0xF6BB4B60, 0xBEBFBC70,
	0x289B7EC6, 0xEAA127FA, 0xD4EF3085, 0x04881D05,
	0xD9D4D039, 0xE6DB99E5, 0x1FA27CF8, 0xC4AC5665,
	0xF4292244, 0x432AFF97, 0xAB9423A7, 0xFC93A039,
	0x655B59C3, 0x8F0CCC92, 0xFFEFF47D, 0x85845DD1,
	0x6FA87E4F, 0xFE2CE6E0, 0xA3014314, 0x4E0811A1,
	0xF7537E82, 0xBD3AF235, 0x2AD7D2BB, 0xEB86D391,
};

/* How far a step rotates, by its round and its place among four. */
static const uint8_t	rotated[4][4] = {
	{ 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };

static uint32_t
word_at(const uint8_t *bytes)
{
	return (bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
	    (uint32_t)bytes[3] << 24);
}

/* A step's mixture of three words of the state, and which word of the block it takes. */
static uint32_t
mix(unsigned step, uint32_t b, uint32_t c, uint32_t d, unsigned *taken)
{
	switch (step / 16) {
	case 0:
		*taken = step;
		return ((b & c) | (~b & d));
	case 1:
		*taken = (5 * step + 1) % 16;
		return ((b & d) | (c & ~d));
	case 2:
		*taken = (3 * step + 5) % 16;
		return (b ^ c ^ d);
	default:
		*taken = 7 * step % 16;
		return (c ^ (b | ~d));
	}
}

static void
take_block(uint32_t state[static WORDS], const uint8_t block[static BLOCK])
{
	uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
	uint32_t sum;
	unsigned taken, by;

	for (unsigned step = 0; step < BLOCK; step++) {
		sum = a + mix(step, b, c, d, &taken) + added[step];
		sum += word_at(block + 4 * taken);
		by = rotated[step / 16][step % 4];
		a = d;
		d = c;
		c = b;
		b += sum << by | sum >> (32 - by);
	}
	state[0] += a;
	state[1] += b;
	state[2] += c;
	state[3] += d;
}

void
md5_text(const uint8_t *bytes, size_t count, uint8_t text[static MD5_TEXT_BYTES])
{
	static const char digits[] = "0123456789abcdef";
	uint32_t state[WORDS] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476 };
	const uint64_t bits = (uint64_t)count * 8;
	const size_t rest = count % BLOCK;
	uint8_t last[2 * BLOCK] = { 0 };
	const size_t length_at = rest < LENGTH_AT ? LENGTH_AT : BLOCK + LENGTH_AT;

	for (size_t at = 0; at < count - rest; at += BLOCK)
		take_block(state, bytes + at);
	/* What is left, a bit 1, zeros, and the length. */
	if (rest > 0)
		memcpy(last, bytes + count - rest, rest);
	last[rest] = 0x80;
	for (size_t i = 0; i < LENGTH_BYTES; i++)
		last[length_at + i] = (uint8_t)(bits >> 8 * i);
	take_block(state, last);
	if (length_at > BLOCK)
		take_block(state, last + BLOCK);
	/* The state's bytes from the low end of each word, each with its high digit first. */
	for (size_t i = 0; i < MD5_TEXT_BYTES / 2; i++) {
		const uint32_t byte = state[i / 4] >> 8 * (i % 4) & 0xFF;

		text[2 * i] = (uint8_t)digits[byte >> 4];
		text[2 * i + 1] = (uint8_t)digits[byte & 15];
	}
}
