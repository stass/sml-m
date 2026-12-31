/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/* The fuzz target of what smlm install judges (fuzz_firmware_file.h). */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "firmware_file.h"
#include "fuzz_firmware_file.h"
#include "sha256.h"

#define	REQUIRE(cond)	do {						\
	if (!(cond)) {							\
		fprintf(stderr, "fuzz_firmware_file: not so: %s\n",	\
		    #cond);						\
		abort();						\
	}								\
} while (0)

#define	NAME		SMLM_FUZZ_FIRMWARE_FILE_NAME
#define	IDENTITY_AT	SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS

enum {
	HEAD = SMLM_FUZZ_FIRMWARE_FILE_HEAD,
	DIGITS = 2 * SMLM_SHA256_BYTES,
	/* A line of the list, without its end. */
	LINE = DIGITS + 2 + sizeof(NAME) - 1,
};

const uint8_t	smlm_fuzz_firmware_file_head[HEAD] = {
	0xE9, 1, 2, 0x4F, [12] = 9,
};

/* The file, in a block of its own size, and the digest of an unchanged one. */
static uint8_t	*file;
static uint8_t	 unchanged[SMLM_SHA256_BYTES];

/* Makes the file what it is before an input changes it. */
static void
restore(void)
{
	memcpy(file, smlm_fuzz_firmware_file_head, HEAD);
	memset(file + IDENTITY_AT, SMLM_SLOT_ERASED_BYTE, SMLM_SLOT_LINE_BYTES);
	memcpy(file + IDENTITY_AT, SMLM_FUZZ_FIRMWARE_FILE_IDENTITY,
	    strlen(SMLM_FUZZ_FIRMWARE_FILE_IDENTITY));
}

static void
lay_once(void)
{
	if (file != NULL)
		return;
	file = malloc(FIRMWARE_FILE_BYTES);
	REQUIRE(file != NULL);
	memset(file, SMLM_SLOT_ERASED_BYTE, FIRMWARE_FILE_BYTES);
	/* Were the first erase unit's end erased, an installation would have been cut. */
	file[SMLM_SLOT_ESP32S3_ERASE_BYTES - 1] = 0;
	restore();
	smlm_sha256(file, FIRMWARE_FILE_BYTES, unchanged);
}

/* The digest that the first line of that name has, read from the back of each line. */
static bool
own_reading(const char *list, size_t size, uint8_t digest[static SMLM_SHA256_BYTES])
{
	char pair[3] = "";
	char *end;

	for (size_t at = 0; at + LINE <= size; at++) {
		if ((at > 0 && list[at - 1] != '\n') ||
		    (at + LINE < size && list[at + LINE] != '\n') ||
		    memcmp(list + at + DIGITS + 2, NAME, sizeof(NAME) - 1) != 0 ||
		    memchr(list + at, '\n', LINE) != NULL)
			continue;
		for (size_t i = 0; i < SMLM_SHA256_BYTES; i++) {
			memcpy(pair, list + at + 2 * i, 2);
			if (strspn(pair, "0123456789abcdefABCDEF") != 2)
				return (false);
			digest[i] = (uint8_t)strtoul(pair, &end, 16);
			REQUIRE(*end == '\0');
		}
		return (true);
	}
	return (false);
}

/* The list, in a block of its own size, with the digest in each mark's place. */
static char *
list_of(const uint8_t *text, size_t size,
    const uint8_t digest[static SMLM_SHA256_BYTES], size_t *list_size)
{
	char digits[DIGITS + 1];
	size_t marks = 0, at = 0;
	char *list;

	for (size_t i = 0; i < SMLM_SHA256_BYTES; i++)
		(void)snprintf(digits + 2 * i, 3, "%02x", digest[i]);
	for (size_t i = 0; i < size; i++)
		marks += text[i] == SMLM_FUZZ_FIRMWARE_FILE_DIGEST;
	*list_size = size + marks * (DIGITS - 1);
	list = malloc(*list_size > 0 ? *list_size : 1);
	REQUIRE(list != NULL);
	for (size_t i = 0; i < size; i++) {
		if (text[i] == SMLM_FUZZ_FIRMWARE_FILE_DIGEST) {
			memcpy(list + at, digits, DIGITS);
			at += DIGITS;
		} else
			list[at++] = (char)text[i];
	}
	return (list);
}

/* Whether the file, by this target's own look, is one that a T-Deck starts. */
static bool
is_for_tdeck(void)
{
	const char *const line = (const char *)file + IDENTITY_AT;
	const char *const end = memchr(line, '\n', SMLM_SLOT_LINE_BYTES);
	static const char last[] = " T-Deck";

	return (file[0] == 0xE9 && file[3] >> 4 == 4 && file[12] == 9 &&
	    file[13] == 0 && end != NULL &&
	    (size_t)(end - line) >= 18 + sizeof(last) - 1 &&
	    memcmp(line, "smlmicro 00000002 ", 18) == 0 &&
	    memcmp(end - (sizeof(last) - 1), last, sizeof(last) - 1) == 0);
}

/* Changes the file as the input says; the value is how many bytes said it. */
static size_t
change(const uint8_t *data, size_t size)
{
	const size_t head = size < HEAD ? size : HEAD;
	const uint8_t *const line = data + head;
	const size_t room = size - head < SMLM_SLOT_LINE_BYTES ? size - head :
	    SMLM_SLOT_LINE_BYTES;
	const uint8_t *const end = room == 0 ? NULL : memchr(line, '\n', room);
	const size_t length = end == NULL ? room : (size_t)(end - line) + 1;

	memcpy(file, data, head);
	memset(file + IDENTITY_AT, SMLM_SLOT_ERASED_BYTE, SMLM_SLOT_LINE_BYTES);
	memcpy(file + IDENTITY_AT, line, length);
	return (head + length);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	firmware_t firmware = { .bytes = NULL };
	uint8_t digest[SMLM_SHA256_BYTES], listed[SMLM_SHA256_BYTES];
	size_t list_size, file_size = FIRMWARE_FILE_BYTES;
	firmware_verdict_t verdict;
	bool is_listed;
	uint8_t flags;
	char *list;

	if (size == 0)
		return (0);
	lay_once();
	flags = *data++;
	size--;
	memcpy(digest, unchanged, sizeof(digest));
	if ((flags & SMLM_FUZZ_FIRMWARE_FILE_CHANGED) != 0) {
		const size_t said = change(data, size);

		data += said;
		size -= said;
		smlm_sha256(file, FIRMWARE_FILE_BYTES, digest);
	}
	if ((flags & SMLM_FUZZ_FIRMWARE_FILE_SHORT) != 0)
		file_size--;
	list = list_of(data, size, digest, &list_size);
	is_listed = own_reading(list, list_size, listed);
	verdict = firmware_judge(file, file_size, NAME, (const uint8_t *)list,
	    list_size, SMLM_SLOT_ESP32S3_BOARD_TDECK, &firmware);
	if (file_size != FIRMWARE_FILE_BYTES)
		REQUIRE(verdict == FIRMWARE_NONE);
	else if (!is_listed)
		REQUIRE(verdict == FIRMWARE_UNLISTED);
	else if (memcmp(listed, digest, sizeof(digest)) != 0)
		REQUIRE(verdict == FIRMWARE_DAMAGED);
	else {
		REQUIRE(verdict != FIRMWARE_UNLISTED && verdict != FIRMWARE_DAMAGED);
		REQUIRE(verdict != FIRMWARE_GOOD || is_for_tdeck());
		REQUIRE((flags & SMLM_FUZZ_FIRMWARE_FILE_CHANGED) != 0 ||
		    verdict == FIRMWARE_GOOD);
	}
	REQUIRE(firmware.bytes == (verdict == FIRMWARE_GOOD ? file : NULL));
	free(list);
	restore();
	return (0);
}
