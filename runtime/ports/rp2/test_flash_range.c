/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The operations on the range that keeps values (flash.c) over a flash that is memory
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

/* Each unit erased and filled in writes of count pages, and read back. */
static void
check_range(uint32_t turn, uint32_t count)
{
	static smlm_rp2_page_t pages[SMLM_RP2_FLASH_PAGES];
	static smlm_rp2_page_t read[SMLM_RP2_FLASH_PAGES];

	for (uint32_t unit = 0; unit < SMLM_RP2_FLASH_UNITS; unit++) {
		smlm_rp2_flash_done_t done = smlm_rp2_flash_erase(unit);

		need(done.end == SMLM_RP2_FLASH_DONE, "an erase did not end");
		need(done.masked_us == ERASE_US,
		    "the length of an erase's span is not counted");
		need(smlm_rp2_flash_read(unit, 0, read, SMLM_RP2_FLASH_PAGES),
		    "a unit of the range is not read");
		for (uint32_t i = 0; i < UNIT_BYTES; i++)
			need(read[i / SMLM_RP2_FLASH_PAGE_BYTES]
			    .bytes[i % SMLM_RP2_FLASH_PAGE_BYTES] == 0xff,
			    "an erased unit holds something");
		for (uint32_t page = 0; page < SMLM_RP2_FLASH_PAGES;
		    page += count) {
			fill(pages, count, turn, unit, page);
			done = smlm_rp2_flash_write(unit, page, pages, count);
			need(done.end == SMLM_RP2_FLASH_DONE,
			    "a write did not end");
			need(done.masked_us == count * PAGE_US,
			    "the length of a write's span is not counted");
			need(!flash_model.masked, "interrupts stay masked");
		}
	}
	for (uint32_t unit = 0; unit < SMLM_RP2_FLASH_UNITS; unit++) {
		fill(pages, SMLM_RP2_FLASH_PAGES, turn, unit, 0);
		need(smlm_rp2_flash_read(unit, 0, read, SMLM_RP2_FLASH_PAGES) &&
		    memcmp(read, pages, sizeof(read)) == 0,
		    "a unit does not hold what was written");
	}
	flash_model_need_rest_untouched();
}

/* A place past the range is refused, and the flash is asked for nothing. */
static void
check_refusals(void)
{
	static const struct {
		uint32_t	unit, page, count;
	} past[] = {
		{ SMLM_RP2_FLASH_UNITS, 0, 1 },
		{ UINT32_MAX, 0, 1 },
		{ UINT32_MAX / UNIT_BYTES + 1, 0, 1 },
		{ 0, SMLM_RP2_FLASH_PAGES, 1 },
		{ 0, UINT32_MAX, 2 },
		{ 0, 0, 0 },
		{ 0, 0, SMLM_RP2_FLASH_PAGES + 1 },
		{ 0, SMLM_RP2_FLASH_PAGES - 1, 2 },
		{ 0, 1, UINT32_MAX },
		{ 1, 0, UINT32_MAX / SMLM_RP2_FLASH_PAGE_BYTES + 2 },
	};
	static smlm_rp2_page_t page;
	const uint32_t before = flash_model.sent;

	need(smlm_rp2_flash_erase(SMLM_RP2_FLASH_UNITS).end ==
	    SMLM_RP2_FLASH_REFUSED, "an erase past the range is not refused");
	for (size_t i = 0; i < sizeof(past) / sizeof(past[0]); i++) {
		need(!smlm_rp2_flash_read(past[i].unit, past[i].page, &page,
		    past[i].count), "a read past the range is not refused");
		need(smlm_rp2_flash_write(past[i].unit, past[i].page, &page,
		    past[i].count).end == SMLM_RP2_FLASH_REFUSED,
		    "a write past the range is not refused");
	}
	need(smlm_rp2_flash_erase(UINT32_MAX).end == SMLM_RP2_FLASH_REFUSED,
	    "an erase past the range is not refused");
	need(smlm_rp2_flash_write(0, 0,
	    (const smlm_rp2_page_t *)flash_block_uncached(FLASH_BLOCK_RANGE),
	    1).end == SMLM_RP2_FLASH_REFUSED,
	    "pages that lie in flash are not refused");
	need(smlm_rp2_flash_write(0, 0, nullptr, 1).end ==
	    SMLM_RP2_FLASH_REFUSED, "a write of no pages is not refused");
	need(flash_model.sent == before, "a refused operation reached the flash");
}

/* A bit that no write clears, and a mask that the caller had. */
static void
check_comparison_and_mask(void)
{
	static smlm_rp2_page_t page;
	uint32_t before;

	need(smlm_rp2_flash_erase(3).end == SMLM_RP2_FLASH_DONE,
	    "an erase did not end");
	flash_model.sticks = 0x10;
	need(smlm_rp2_flash_write(3, 0, &page, 1).end == SMLM_RP2_FLASH_DIFFERS,
	    "a write that the flash did not take passes for done");
	flash_model.sticks = 0;
	before = save_and_disable_interrupts();
	need(smlm_rp2_flash_write(3, 1, &page, 1).end == SMLM_RP2_FLASH_DONE,
	    "a write did not end");
	need(flash_model.masked, "an operation let on the interrupts that its caller masked");
	restore_interrupts(before);
}

/* Nothing is sent beside a transfer that reads the flash, and behind it all goes on. */
static void
check_beside_dma(void)
{
	static smlm_rp2_page_t page;
	const uint32_t before = flash_model.sent;

	flash_model.dma_reads = true;
	need(smlm_rp2_flash_erase(3).end == SMLM_RP2_FLASH_REFUSED &&
	    smlm_rp2_flash_write(3, 2, &page, 1).end ==
	    SMLM_RP2_FLASH_REFUSED && flash_model.sent == before,
	    "an operation beside a reading transfer is not refused");
	flash_model.dma_reads = false;
	need(smlm_rp2_flash_write(3, 2, &page, 1).end == SMLM_RP2_FLASH_DONE,
	    "a write did not end");
}

int
main(void)
{
	uint32_t before;

	flash_model_begin();

	check_range(1, 1);
	need(smlm_rp2_held_us == flash_model.now,
	    "the time in which no handler ran is not counted");
	check_range(2, 4);
	check_range(3, SMLM_RP2_FLASH_PAGES);
	check_refusals();
	check_comparison_and_mask();
	check_beside_dma();
	flash_model_need_rest_untouched();
	/* The loop that fed the watchdog last did so most of a period ago. */
	flash_model.now = flash_model.fed + SMLM_CHIP_FEED_PERIOD_US - ERASE_US / 2;
	need(smlm_rp2_flash_erase(0).end == SMLM_RP2_FLASH_DONE,
	    "an erase did not end");

	flash_model.now = smlm_rp2_run_deadline_us;
	before = flash_model.sent;
	need(smlm_rp2_flash_erase(0).end == SMLM_RP2_FLASH_REFUSED &&
	    flash_model.sent == before, "an erase that no feed covers is not refused");
	return (0);
}
