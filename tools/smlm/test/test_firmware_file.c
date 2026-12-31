/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm install takes for a board's firmware (firmware_file.h), with its fuzz
 * target's findings.
 */

#define	_XOPEN_SOURCE	700

#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "firmware_file.h"
#include "fuzz_firmware_file.h"
#include "sha256.h"
#include "unit.h"

#define	NAME		"smlmicro-0.1-t-deck.bin"
#define	IDENTITY	"smlmicro 00000002 0.1 T-Deck\n"
#define	TDECK		SMLM_SLOT_ESP32S3_BOARD_TDECK

enum {
	USED = 9000,
	LINE = 2 * SMLM_SHA256_BYTES + 2 + sizeof(NAME),
};

/* One byte more than a file has. */
static uint8_t		bytes[FIRMWARE_FILE_BYTES + 1];
static char		list[4 * LINE];
static firmware_t	firmware;

/* A line of the list for the first size bytes, of that name, behind what it has. */
static void
list_file(const char *name, size_t size)
{
	uint8_t digest[SMLM_SHA256_BYTES];
	size_t at = strlen(list);

	smlm_sha256(bytes, size, digest);
	for (size_t i = 0; i < sizeof(digest); i++, at += 2)
		(void)snprintf(list + at, sizeof(list) - at, "%02x", digest[i]);
	(void)snprintf(list + at, sizeof(list) - at, "  %s\n", name);
}

/* A good file, and no list. */
static void
lay(void)
{
	list[0] = '\0';
	memset(bytes, SMLM_SLOT_ERASED_BYTE, sizeof(bytes));
	for (size_t i = 0; i < USED; i++)
		bytes[i] = (uint8_t)(i * 7 + 1);
	bytes[0] = 0xE9;
	bytes[3] = 0x4F;
	bytes[12] = 9;
	bytes[13] = 0;
	memcpy(bytes + SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS, IDENTITY,
	    strlen(IDENTITY));
}

static firmware_verdict_t
judge(size_t size)
{
	firmware = (firmware_t){ .bytes = NULL };
	return (firmware_judge(bytes, size, NAME, (const uint8_t *)list,
	    strlen(list), TDECK, &firmware));
}

/* The verdict on the file with that byte in it, which its list knows. */
static firmware_verdict_t
judge_with(size_t at, uint8_t byte)
{
	lay();
	bytes[at] = byte;
	list_file(NAME, FIRMWARE_FILE_BYTES);
	return (judge(FIRMWARE_FILE_BYTES));
}

static void
test_good(smlm_unit_t *unit)
{
	lay();
	list_file("another.bin", 10);
	list_file(NAME, FIRMWARE_FILE_BYTES);
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_GOOD);
	SMLM_CHECK(unit, firmware.bytes == bytes);
	SMLM_CHECK_EQ(unit, firmware.board, TDECK);
	SMLM_CHECK(unit, strcmp(firmware.identity.version.untrusted, "0.1") == 0);
	/* The list's last line may have no end. */
	list[strlen(list) - 1] = '\0';
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_GOOD);
}

/* One bit anywhere, the code that no sum of the chip's covers among it. */
static void
test_damaged(smlm_unit_t *unit)
{
	static const size_t places[] = { 0, 3, 40, USED - 1, USED,
	    FIRMWARE_FILE_BYTES - 1 };

	for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
		lay();
		list_file(NAME, FIRMWARE_FILE_BYTES);
		bytes[places[i]] ^= 1;
		SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_DAMAGED);
		SMLM_CHECK(unit, firmware.bytes == NULL);
	}
}

static void
test_length(smlm_unit_t *unit)
{
	for (size_t size = FIRMWARE_FILE_BYTES - 1; size <= FIRMWARE_FILE_BYTES + 1;
	    size += 2) {
		lay();
		list_file(NAME, size);
		SMLM_CHECK_EQ(unit, judge(size), FIRMWARE_NONE);
	}
	SMLM_CHECK_EQ(unit, judge(0), FIRMWARE_NONE);
}

/* A first erase unit whose last page is erased is what a cut installation leaves. */
static void
test_end_of_first_unit(smlm_unit_t *unit)
{
	enum { END = SMLM_SLOT_ESP32S3_ERASE_BYTES, PAGE = SMLM_SLOT_ESP32S3_WRITE_BYTES };

	lay();
	memset(bytes + END - PAGE, SMLM_SLOT_ERASED_BYTE, PAGE);
	list_file(NAME, FIRMWARE_FILE_BYTES);
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_NONE);
	bytes[END - 1] = 0;
	list[0] = '\0';
	list_file(NAME, FIRMWARE_FILE_BYTES);
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_GOOD);
}

/* A name that is not whole, a digest that is none, and lists that are cut. */
static void
test_unlisted(smlm_unit_t *unit)
{
	lay();
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_UNLISTED);
	list_file("x" NAME, FIRMWARE_FILE_BYTES);
	list_file(NAME "x", FIRMWARE_FILE_BYTES);
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_UNLISTED);
	lay();
	list_file(NAME, FIRMWARE_FILE_BYTES);
	list[5] = 'g';
	SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_UNLISTED);
	for (size_t size = 0; size < LINE - 1; size++) {
		lay();
		list_file(NAME, FIRMWARE_FILE_BYTES);
		list[size] = '\0';
		SMLM_CHECK_EQ(unit, judge(FIRMWARE_FILE_BYTES), FIRMWARE_UNLISTED);
	}
}

/* Whole files that are for something else. */
static void
test_wrong(smlm_unit_t *unit)
{
	const size_t name = SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS +
	    sizeof("smlmicro 00000002 0.1 ") - 1;

	SMLM_CHECK_EQ(unit, judge_with(0, 0), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(3, 0x3F), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(3, 0xFF), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(12, 5), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(13, 1), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(FIRMWARE_FILE_BYTES - 1, 0), FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(SMLM_SLOT_ESP32S3_HEADER_ADDRESS, 0),
	    FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS, 'x'),
	    FIRMWARE_NONE);
	SMLM_CHECK_EQ(unit, judge_with(name, 'U'), FIRMWARE_OTHER_BOARD);
	SMLM_CHECK(unit, strcmp(firmware.identity.board.untrusted, "U-Deck") == 0);
	SMLM_CHECK(unit, firmware.bytes == NULL);
	SMLM_CHECK_EQ(unit, judge_with(SMLM_SLOT_ESP32S3_IDENTITY_ADDRESS +
	    sizeof("smlmicro 0000000") - 1, '3'), FIRMWARE_OTHER_FORMAT);
}

/* The board's word, and none for the emulator's. */
static void
test_boards(smlm_unit_t *unit)
{
	smlm_slot_esp32s3_board_t board;
	char word[FIRMWARE_WORD];

	SMLM_CHECK(unit, firmware_board_of("t-deck", &board));
	SMLM_CHECK_EQ(unit, board, TDECK);
	SMLM_CHECK(unit, firmware_board_of("T-Deck", &board));
	firmware_word(TDECK, word);
	SMLM_CHECK(unit, strcmp(word, "t-deck") == 0);
	SMLM_CHECK(unit, !firmware_board_of("t-dec", &board));
	SMLM_CHECK(unit, !firmware_board_of("", &board));
	SMLM_CHECK(unit, !firmware_board_of("esp32-s3-in-qemu", &board));
	SMLM_CHECK(unit, !firmware_board_of("a-word-that-is-longer-than-any-board-has",
	    &board));
}

/* Runs the fuzz target on a file with that identity line, which its list knows. */
static void
fuzz_changed(uint8_t *input, const char *identity)
{
	uint8_t *at = input;

	*at++ = SMLM_FUZZ_FIRMWARE_FILE_CHANGED;
	memcpy(at, smlm_fuzz_firmware_file_head, SMLM_FUZZ_FIRMWARE_FILE_HEAD);
	at += SMLM_FUZZ_FIRMWARE_FILE_HEAD;
	memcpy(at, identity, strlen(identity));
	at += strlen(identity);
	memcpy(at, "#  " NAME, strlen("#  " NAME));
	at += strlen("#  " NAME);
	(void)LLVMFuzzerTestOneInput(input, (size_t)(at - input));
}

/*
 * The fuzz target's promises on a good file's list with each of its bytes changed, on
 * files of this and of another board, and over its committed findings.
 */
static void
test_fuzz_promises(smlm_unit_t *unit)
{
	static const char line[] = "#  " NAME "\n";
	static uint8_t input[65536];
	const struct dirent *entry;
	char path[1024];
	FILE *f;
	DIR *const d = opendir(SMLM_FUZZ_FIRMWARE_FILE_FINDINGS);

	for (size_t at = 0; at < sizeof(line); at++) {
		input[0] = 0;
		memcpy(input + 1, line, sizeof(line));
		input[1 + at] ^= 1;
		(void)LLVMFuzzerTestOneInput(input, sizeof(line));
	}
	fuzz_changed(input, IDENTITY);
	fuzz_changed(input, "smlmicro 00000002 0.1 U-Deck\n");
	SMLM_CHECK(unit, d != NULL);
	while ((entry = readdir(d)) != NULL) {
		if (entry->d_name[0] == '.')
			continue;
		(void)snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_FIRMWARE_FILE_FINDINGS, entry->d_name);
		f = fopen(path, "rb");
		SMLM_CHECK(unit, f != NULL);
		(void)LLVMFuzzerTestOneInput(input,
		    fread(input, 1, sizeof(input), f));
		(void)fclose(f);
	}
	(void)closedir(d);
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_good),
	SMLM_UNIT_CASE(test_damaged),
	SMLM_UNIT_CASE(test_length),
	SMLM_UNIT_CASE(test_end_of_first_unit),
	SMLM_UNIT_CASE(test_unlisted),
	SMLM_UNIT_CASE(test_wrong),
	SMLM_UNIT_CASE(test_boards),
	SMLM_UNIT_CASE(test_fuzz_promises),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
