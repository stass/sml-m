/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The operations on the ranges that a board keeps (flash.c) over a flash that is memory
 * (flash_model.h), which holds each step to what the chip asks.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/sync.h"

#include "flash.h"
#include "flash_block.h"
#include "rp2.h"
#include "unit_turn.h"

enum {
	UNIT_BYTES = SMLM_RP2_FLASH_PAGES * SMLM_RP2_FLASH_PAGE_BYTES,
	ERASE_US = FLASH_MODEL_ERASE_US,
	PAGE_US = FLASH_MODEL_PAGE_US,
};

/* Each range with the count of its units. */
static const struct {
	smlm_rp2_flash_range_t	range;
	uint32_t		units;
} ranges[] = {
	/* A unit past the last of the rows' is none that the board keeps. */
	{ SMLM_RP2_FLASH_ROWS, SMLM_RP2_FLASH_ROWS_UNITS },
	{ SMLM_RP2_FLASH_STORE, SMLM_RP2_FLASH_STORE_UNITS },
};

enum { RANGES = sizeof(ranges) / sizeof(ranges[0]) };

/* The byte i of the page page of unit in the turn turn of this test. */
static uint8_t
byte_of(uint32_t turn, uint32_t unit, uint32_t page, uint32_t i)
{
	return ((uint8_t)((turn * 31 + unit * 17 + page * 7 + i * 3) % 251));
}

static void
fill(smlm_rp2_page_t *pages, uint32_t count, uint32_t turn, uint32_t unit,
    uint32_t page)
{
	for (uint32_t p = 0; p < count; p++)
		for (uint32_t i = 0; i < SMLM_RP2_FLASH_PAGE_BYTES; i++)
			pages[p].bytes[i] = byte_of(turn, unit, page + p, i);
}

/* The range at index in ranges has what the turn turn wrote. */
static void
check_holds(uint32_t index, uint32_t turn)
{
	static smlm_rp2_page_t pages[SMLM_RP2_FLASH_PAGES];
	static smlm_rp2_page_t read[SMLM_RP2_FLASH_PAGES];

	for (uint32_t unit = 0; unit < ranges[index].units; unit++) {
		fill(pages, SMLM_RP2_FLASH_PAGES, turn, unit, 0);
		need(smlm_rp2_flash_read(ranges[index].range, unit, 0, read,
		    SMLM_RP2_FLASH_PAGES) &&
		    memcmp(read, pages, sizeof(read)) == 0,
		    "a unit does not hold what was written");
	}
}

/* Each unit of the range at index erased and filled in writes of count pages. */
static void
check_range(uint32_t index, uint32_t turn, uint32_t count)
{
	static smlm_rp2_page_t pages[SMLM_RP2_FLASH_PAGES];
	static smlm_rp2_page_t read[SMLM_RP2_FLASH_PAGES];
	const smlm_rp2_flash_range_t range = ranges[index].range;

	for (uint32_t unit = 0; unit < ranges[index].units; unit++) {
		smlm_rp2_flash_done_t done = smlm_rp2_flash_erase(range, unit);

		need(done.end == SMLM_RP2_FLASH_DONE, "an erase did not end");
		need(done.masked_us == ERASE_US,
		    "the length of an erase's span is not counted");
		need(smlm_rp2_flash_read(range, unit, 0, read,
		    SMLM_RP2_FLASH_PAGES), "a unit of the range is not read");
		for (uint32_t i = 0; i < UNIT_BYTES; i++)
			need(read[i / SMLM_RP2_FLASH_PAGE_BYTES]
			    .bytes[i % SMLM_RP2_FLASH_PAGE_BYTES] == 0xff,
			    "an erased unit holds something");
		for (uint32_t page = 0; page < SMLM_RP2_FLASH_PAGES;
		    page += count) {
			fill(pages, count, turn, unit, page);
			done = smlm_rp2_flash_write(range, unit, page, pages,
			    count);
			need(done.end == SMLM_RP2_FLASH_DONE,
			    "a write did not end");
			need(done.masked_us == count * PAGE_US,
			    "the length of a write's span is not counted");
			need(!flash_model.masked, "interrupts stay masked");
		}
	}
	check_holds(index, turn);
	flash_model_need_rest_untouched();
}

/*
 * A place past the range at index is refused, and the flash is asked for nothing: also one
 * that lies in the other range.
 */
static void
check_refusals(uint32_t index)
{
	const smlm_rp2_flash_range_t range = ranges[index].range;
	const uint32_t units = ranges[index].units;
	const struct {
		uint32_t	unit, page, count;
	} past[] = {
		{ units, 0, 1 },
		{ UINT32_MAX, 0, 1 },
		{ UINT32_MAX / UNIT_BYTES + 1, 0, 1 },
		{ 0, SMLM_RP2_FLASH_PAGES, 1 },
		{ 0, UINT32_MAX, 2 },
		{ 0, 0, 0 },
		{ 0, 0, SMLM_RP2_FLASH_PAGES + 1 },
		{ 0, SMLM_RP2_FLASH_PAGES - 1, 2 },
		{ units - 1, SMLM_RP2_FLASH_PAGES - 1, 2 },
		{ 0, 1, UINT32_MAX },
		{ 1, 0, UINT32_MAX / SMLM_RP2_FLASH_PAGE_BYTES + 2 },
	};
	static smlm_rp2_page_t page;
	const uint32_t before = flash_model.sent;

	need(smlm_rp2_flash_erase(range, units).end == SMLM_RP2_FLASH_REFUSED,
	    "an erase past the range is not refused");
	for (size_t i = 0; i < sizeof(past) / sizeof(past[0]); i++) {
		need(!smlm_rp2_flash_read(range, past[i].unit, past[i].page,
		    &page, past[i].count), "a read past the range is not refused");
		need(smlm_rp2_flash_write(range, past[i].unit, past[i].page,
		    &page, past[i].count).end == SMLM_RP2_FLASH_REFUSED,
		    "a write past the range is not refused");
	}
	need(smlm_rp2_flash_erase(range, UINT32_MAX).end ==
	    SMLM_RP2_FLASH_REFUSED, "an erase past the range is not refused");
	need(smlm_rp2_flash_write(range, 0, 0,
	    (const smlm_rp2_page_t *)flash_block_uncached(FLASH_BLOCK_STORE),
	    1).end == SMLM_RP2_FLASH_REFUSED,
	    "pages that lie in flash are not refused");
	need(smlm_rp2_flash_write(range, 0, 0, nullptr, 1).end ==
	    SMLM_RP2_FLASH_REFUSED, "a write of no pages is not refused");
	need(flash_model.sent == before, "a refused operation reached the flash");
}

/* How an erase of a unit of the store's range ends, and a write of a page of it. */
static smlm_rp2_flash_end_t
erase_unit(uint32_t unit)
{
	return (smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE, unit).end);
}

static smlm_rp2_flash_end_t
write_page(uint32_t unit, uint32_t page)
{
	static const smlm_rp2_page_t zeros;

	return (smlm_rp2_flash_write(SMLM_RP2_FLASH_STORE, unit, page, &zeros,
	    1).end);
}

/* A bit that no write clears, and a mask that the caller had. */
static void
check_comparison_and_mask(void)
{
	uint32_t before;

	need(erase_unit(3) == SMLM_RP2_FLASH_DONE, "an erase did not end");
	flash_model.sticks = 0x10;
	need(write_page(3, 0) == SMLM_RP2_FLASH_DIFFERS,
	    "a write that the flash did not take passes for done");
	flash_model.sticks = 0;
	before = save_and_disable_interrupts();
	need(write_page(3, 1) == SMLM_RP2_FLASH_DONE, "a write did not end");
	need(flash_model.masked, "an operation let on the interrupts that its caller masked");
	restore_interrupts(before);
}

/* Nothing is sent beside a transfer that reads the flash, and behind it all goes on. */
static void
check_beside_dma(void)
{
	const uint32_t before = flash_model.sent;

	flash_model.dma_reads = true;
	need(erase_unit(3) == SMLM_RP2_FLASH_REFUSED &&
	    write_page(3, 2) == SMLM_RP2_FLASH_REFUSED && flash_model.sent == before,
	    "an operation beside a reading transfer is not refused");
	flash_model.dma_reads = false;
	need(write_page(3, 2) == SMLM_RP2_FLASH_DONE, "a write did not end");
}

int
main(void)
{
	uint32_t before;

	flash_model_begin();

	for (uint32_t i = 0; i < RANGES; i++) {
		check_range(i, 1, 1);
		need(smlm_rp2_held_us == flash_model.now,
		    "the time in which no handler ran is not counted");
		check_range(i, 2, 4);
		check_range(i, 3 + i, SMLM_RP2_FLASH_PAGES);
	}
	for (uint32_t i = 0; i < RANGES; i++)
		check_refusals(i);
	/* What one range was given is where it was, behind all that the other was. */
	for (uint32_t i = 0; i < RANGES; i++)
		check_holds(i, 3 + i);
	check_comparison_and_mask();
	check_beside_dma();
	flash_model_need_rest_untouched();
	/* The loop that fed the watchdog last did so most of a period ago. */
	flash_model.now = flash_model.fed + SMLM_CHIP_FEED_PERIOD_US - ERASE_US / 2;
	need(erase_unit(0) == SMLM_RP2_FLASH_DONE, "an erase did not end");

	flash_model.now = smlm_rp2_run_deadline_us;
	before = flash_model.sent;
	need(erase_unit(0) == SMLM_RP2_FLASH_REFUSED &&
	    flash_model.sent == before, "an erase that no feed covers is not refused");
	return (0);
}
