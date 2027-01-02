/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The operations on a range that the board keeps without power (flash.h), on the board:
 * every unit erased, filled page by page and read back, past the cache and through it, and
 * the first erased and filled again in one write.  It says how long the longest erase,
 * write of a page and write of a unit masked the interrupts.  Each line comes over USB
 * behind operations that masked its handler, so that the block arrives whole is the sight
 * of a console that lives on.
 *
 * The range is the store's, or the rows' with SMLM_TEST_FLASH_ROWS.  That one is left with
 * every page numbered, for tools/board/rp2040_rows.rb to find through the chip's loader.
 */

#include <stdint.h>
#include <string.h>

#include "flash.h"
#include "rp2.h"

enum {
	STARTED = 1,
	ENDED = 2,
};

#ifndef SMLM_TEST_FLASH_ROWS
#define	RANGE		SMLM_RP2_FLASH_STORE
#define	RANGE_UNITS	SMLM_RP2_FLASH_STORE_UNITS
#define	RANGE_ADDRESS	SMLM_CHIP_SLOT(STORE_ADDRESS)
#else
#define	RANGE		SMLM_RP2_FLASH_ROWS
#define	RANGE_UNITS	SMLM_RP2_FLASH_ROWS_UNITS
#define	RANGE_ADDRESS	SMLM_CHIP_SLOT(ROWS_ADDRESS)
#endif

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

static smlm_rp2_page_t written[SMLM_RP2_FLASH_PAGES], read[SMLM_RP2_FLASH_PAGES];

/*
 * A page is words of 32 bits, the least byte first: its number in the range, with the turn
 * above it, and behind that each word 01010101h more than the one before.
 */
static void
fill(uint32_t unit, uint32_t turn)
{
	for (uint32_t page = 0; page < SMLM_RP2_FLASH_PAGES; page++) {
		uint32_t word = turn << 16 | (unit * SMLM_RP2_FLASH_PAGES + page);

		for (uint32_t i = 0; i < SMLM_RP2_FLASH_PAGE_BYTES;
		    i += sizeof(word), word += 0x01010101)
			memcpy(written[page].bytes + i, &word, sizeof(word));
	}
}

/* A unit as a program's bytes are read, through the cache. */
static const void *
in_place(uint32_t unit)
{
	return ((const uint8_t *)RANGE_ADDRESS + unit * sizeof(written));
}

static bool
holds_what_was_written(uint32_t unit)
{
	return (smlm_rp2_flash_read(RANGE, unit, 0, read,
	    SMLM_RP2_FLASH_PAGES) &&
	    memcmp(read, written, sizeof(written)) == 0 &&
	    memcmp(in_place(unit), written, sizeof(written)) == 0);
}

/* Brings a unit's bytes into the cache, which an erase then has to empty. */
static void
read_in_place(uint32_t unit)
{
	const volatile uint8_t *const from = in_place(unit);

	for (uint32_t i = 0; i < sizeof(written); i++)
		(void)from[i];
}

static bool
ended(smlm_rp2_flash_done_t done, uint32_t *longest)
{
	if (done.masked_us > *longest)
		*longest = done.masked_us;
	return (done.end == SMLM_RP2_FLASH_DONE);
}

/* The line "WHAT N us". */
static void
say(const char *what, uint32_t us)
{
	char line[64], digits[10];
	size_t at = strlen(what), count = 0;

	memcpy(line, what, at);
	line[at++] = ' ';
	do
		digits[count++] = (char)('0' + us % 10);
	while ((us /= 10) != 0);
	while (count > 0)
		line[at++] = digits[--count];
	memcpy(line + at, " us", sizeof(" us"));
	smlm_rp2_run_out(line);
}

/* What did not hold, or null. */
static const char *
run(void)
{
	uint32_t erase = 0, page_write = 0, unit_write = 0;

	for (uint32_t unit = 0; unit < RANGE_UNITS; unit++) {
		fill(unit, 0);
		if (!ended(smlm_rp2_flash_erase(RANGE, unit), &erase))
			return ("an erase did not end");
		for (uint32_t page = 0; page < SMLM_RP2_FLASH_PAGES; page++)
			if (!ended(smlm_rp2_flash_write(RANGE, unit, page,
			    &written[page], 1), &page_write))
				return ("a page does not read back");
		if (!holds_what_was_written(unit))
			return ("a unit does not hold what was written");
		smlm_rp2_run_out("a unit was erased and filled");
	}
	fill(0, 1);
	read_in_place(0);
	if (!ended(smlm_rp2_flash_erase(RANGE, 0), &erase) ||
	    !ended(smlm_rp2_flash_write(RANGE, 0, 0, written,
	    SMLM_RP2_FLASH_PAGES), &unit_write) || !holds_what_was_written(0))
		return ("a unit does not hold what was written over it");
	if (smlm_rp2_flash_erase(RANGE, RANGE_UNITS).end !=
	    SMLM_RP2_FLASH_REFUSED)
		return ("a unit past the range was not refused");
	say("longest erase", erase);
	say("longest write of a page", page_write);
	say("write of a unit", unit_write);
	return (nullptr);
}

void
smlm_rp2_main(void)
{
	const char *wrong;

	smlm_rp2_console_init();
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	smlm_rp2_progress(STARTED);
	wrong = run();
	if (wrong != nullptr)
		smlm_rp2_run_out(wrong);
	smlm_rp2_run_end(wrong == nullptr ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
	smlm_rp2_progress(ENDED);
}
