/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The file of a ready-made firmware (firmware_file.h). */

#include <string.h>

#include "firmware_file.h"
#include "sha256.h"

enum {
	UNIT = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	PAGE = SMLM_SLOT_ESP32S3_WRITE_BYTES,
	HEADER_AT = SMLM_SLOT_ESP32S3_HEADER_ADDRESS,
	/* A line of the list: a digest in hexadecimal, two characters, the name. */
	DIGEST_DIGITS = 2 * SMLM_SHA256_BYTES,
	NAME_AT = DIGEST_DIGITS + 2,
};

static_assert(HEADER_AT + UNIT == FIRMWARE_FILE_BYTES,
    "the file ends with the header's unit");

/* ---- the boards ------------------------------------------------------------------ */

static char
lower(char c)
{
	return (c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c);
}

/* The word for a board of that name: small letters, and hyphens between its words. */
static void
put_word(char word[static FIRMWARE_WORD], const char *name)
{
	size_t at;

	for (at = 0; name[at] != '\0' && at < FIRMWARE_WORD - 1; at++)
		word[at] = name[at] == ' ' ? '-' : lower(name[at]);
	word[at] = '\0';
}

bool
firmware_board(unsigned row, smlm_slot_esp32s3_board_t *board)
{
	static const smlm_slot_esp32s3_board_t rows[] = {
#define	ROW(member, name)	(member),
		SMLM_SLOT_ESP32S3_BOARD_LIST(ROW)
#undef	ROW
	};
	unsigned found = 0;

	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		/* The emulator's is no board that a person has. */
		if (rows[i] == SMLM_SLOT_ESP32S3_BOARD_EMULATED || found++ != row)
			continue;
		*board = rows[i];
		return (true);
	}
	return (false);
}

void
firmware_word(smlm_slot_esp32s3_board_t board, char word[static FIRMWARE_WORD])
{
	smlm_slot_esp32s3_board_info_t info = { .words = "" };

	(void)smlm_slot_esp32s3_board_lookup(board, &info);
	put_word(word, info.words);
}

bool
firmware_board_of(const char *word, smlm_slot_esp32s3_board_t *board)
{
	char known[FIRMWARE_WORD], asked[FIRMWARE_WORD];

	if (strlen(word) >= sizeof(asked))
		return (false);
	put_word(asked, word);
	for (unsigned row = 0; firmware_board(row, board); row++) {
		firmware_word(*board, known);
		if (strcmp(known, asked) == 0)
			return (true);
	}
	return (false);
}

/* ---- the list ---------------------------------------------------------------------- */

/* The value of a hexadecimal digit, or 16. */
static unsigned
digit_of(uint8_t c)
{
	static const char digits[] = "0123456789abcdef";
	const char *const at = c == '\0' ? NULL :
	    strchr(digits, lower((char)c));

	return (at == NULL ? 16 : (unsigned)(at - digits));
}

static bool
read_digest(const uint8_t text[static DIGEST_DIGITS],
    uint8_t digest[static SMLM_SHA256_BYTES])
{
	for (size_t i = 0; i < SMLM_SHA256_BYTES; i++) {
		const unsigned high = digit_of(text[2 * i]);
		const unsigned low = digit_of(text[2 * i + 1]);

		if (high > 15 || low > 15)
			return (false);
		digest[i] = (uint8_t)(high << 4 | low);
	}
	return (true);
}

/* The digest in the first line of the list that has the name. */
static bool
listed_digest(const uint8_t *list, size_t size, const char *name,
    uint8_t digest[static SMLM_SHA256_BYTES])
{
	const size_t wanted = NAME_AT + strlen(name);
	const uint8_t *end;
	size_t length;

	while (size > 0) {
		end = memchr(list, '\n', size);
		length = end == NULL ? size : (size_t)(end - list);
		if (length == wanted &&
		    memcmp(list + NAME_AT, name, wanted - NAME_AT) == 0)
			return (read_digest(list, digest));
		if (end == NULL)
			break;
		size -= length + 1;
		list += length + 1;
	}
	return (false);
}

/* ---- the file ---------------------------------------------------------------------- */

/*
 * Whether the chip would start it from the board's flash, by the boot image's header:
 * its mark, the size of the flash in the upper half of a byte, and the chip's number.
 */
static bool
is_boot_image(const uint8_t *bytes, uint32_t flash_bytes)
{
	enum { MARK = 0xE9, SIZE_AT = 3, CHIP_AT = 12, ESP32S3 = 9 };

	return (bytes[0] == MARK && bytes[CHIP_AT] == ESP32S3 &&
	    bytes[CHIP_AT + 1] == 0 &&
	    UINT64_C(0x100000) << (bytes[SIZE_AT] >> 4) == flash_bytes);
}

static bool
is_erased(const uint8_t *bytes, size_t count)
{
	for (size_t i = 0; i < count; i++)
		if (bytes[i] != SMLM_SLOT_ERASED_BYTE)
			return (false);
	return (true);
}

firmware_verdict_t
firmware_judge(const uint8_t *bytes, size_t size, const char *name,
    const uint8_t *list, size_t list_size, smlm_slot_esp32s3_board_t board,
    firmware_t *out)
{
	uint8_t listed[SMLM_SHA256_BYTES], digest[SMLM_SHA256_BYTES];
	smlm_slot_esp32s3_board_info_t info;

	if (size != FIRMWARE_FILE_BYTES)
		return (FIRMWARE_NONE);
	if (!listed_digest(list, list_size, name, listed))
		return (FIRMWARE_UNLISTED);
	smlm_sha256(bytes, size, digest);
	if (memcmp(digest, listed, sizeof(digest)) != 0)
		return (FIRMWARE_DAMAGED);
	if (!smlm_slot_esp32s3_board_lookup(board, &info) ||
	    !smlm_slot_read_identity(bytes + SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS,
	    SMLM_SLOT_LINE_BYTES, &out->identity))
		return (FIRMWARE_NONE);
	if (strcmp(out->identity.board.untrusted, info.words) != 0)
		return (FIRMWARE_OTHER_BOARD);
	if (out->identity.format != SMLM_SLOT_FORMAT)
		return (FIRMWARE_OTHER_FORMAT);
	if (!is_boot_image(bytes, info.flash_bytes) ||
	    !is_erased(bytes + HEADER_AT, UNIT) ||
	    /* An end that says of a board that an installation was cut. */
	    is_erased(bytes + UNIT - PAGE, PAGE))
		return (FIRMWARE_NONE);
	out->bytes = bytes;
	out->board = board;
	return (FIRMWARE_GOOD);
}
