/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The operations on the range that keeps values (flash.c) over a flash that is memory
 * (flash_model.h).  The model holds each step to what the chip asks: no read while the
 * flash does not answer, every interrupt masked for that time, the watchdog fed so that
 * its period covers it, the cache emptied before reading in place goes on, and no byte
 * outside the range touched.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/sync.h"

#include "flash.h"
#include "flash_block.h"
#include "rp2.h"

enum {
	UNIT_BYTES = SMLM_RP2_FLASH_PAGES * SMLM_RP2_FLASH_PAGE_BYTES,
	RANGE_BYTES = SMLM_RP2_FLASH_UNITS * UNIT_BYTES,
	FLASH_BYTES = FLASH_BLOCK_RANGE + RANGE_BYTES + FLASH_BLOCK_RANGE,
	ERASE_US = 400000,
	PAGE_US = 3000,
};

/* The flash, what its cache holds of it, and a bit of each byte that no write clears. */
static uint8_t flash[FLASH_BYTES], cache[FLASH_BYTES];
static uint8_t sticks;

static bool answers = true;	/* the flash is read in place */
static bool masked;
static uint64_t now, fed;
const uint64_t smlm_rp2_run_deadline_us = 1000000000;
static uint32_t sent;		/* the erases and writes that reached the flash */

static void
need(bool holds, const char *what)
{
	if (holds)
		return;
	printf("%s\n", what);
	exit(1);
}

uint32_t
save_and_disable_interrupts(void)
{
	const uint32_t before = masked;

	masked = true;
	return (before);
}

void
restore_interrupts(uint32_t before)
{
	need(answers, "interrupts are on before the flash is read in place");
	masked = before != 0;
}

uint64_t
smlm_rp2_now_us(void)
{
	return (now);
}

void
smlm_rp2_feed(void)
{
	if (now < smlm_rp2_run_deadline_us)
		fed = now;
}

void
flash_block_fetch(flash_block_t *block)
{
	need(answers, "the way back is fetched from a flash that does not answer");
	block->is_fetched = true;
}

uint32_t
flash_block_now_us(void)
{
	return ((uint32_t)now);
}

void
flash_block_leave(const flash_block_t *block)
{
	need(block->is_fetched, "no way back was fetched");
	need(masked, "an interrupt is on in the span");
	answers = false;
}

/* What the chip asks of an erase or a write, which then takes us. */
static void
take(uint32_t offset, uint32_t bytes, uint32_t unit, uint32_t us)
{
	need(!answers, "a command to a flash that is read in place");
	need(masked, "an interrupt is on in the span");
	need(offset % unit == 0 && bytes % unit == 0, "a part of a unit");
	need(offset >= FLASH_BLOCK_RANGE && bytes <= RANGE_BYTES &&
	    offset - FLASH_BLOCK_RANGE <= RANGE_BYTES - bytes,
	    "a place outside the range");
	now += us;
	need(now - fed < SMLM_CHIP_FEED_PERIOD_US,
	    "the watchdog ends an operation");
	sent++;
}

void
flash_block_erase(const flash_block_t *, uint32_t offset, uint32_t bytes)
{
	take(offset, bytes, UNIT_BYTES, ERASE_US);
	memset(flash + offset, 0xff, bytes);
}

void
flash_block_write(const flash_block_t *, uint32_t offset, const uint8_t *from,
    uint32_t bytes)
{
	take(offset, bytes, SMLM_RP2_FLASH_PAGE_BYTES,
	    PAGE_US * (bytes / SMLM_RP2_FLASH_PAGE_BYTES));
	for (uint32_t i = 0; i < bytes; i++)
		flash[offset + i] &= from[i] | sticks;
}

void
flash_block_flush(const flash_block_t *)
{
	memcpy(cache, flash, sizeof(cache));
}

void
flash_block_enter(const flash_block_t *)
{
	need(memcmp(cache, flash, sizeof(cache)) == 0,
	    "the cache holds what the flash held");
	answers = true;
}

const void *
flash_block_uncached(uint32_t offset)
{
	need(answers, "a read of a flash that does not answer");
	return (flash + offset);
}

bool
flash_block_lasts(const void *memory)
{
	return (memory != nullptr && ((uintptr_t)memory < (uintptr_t)flash ||
	    (uintptr_t)memory >= (uintptr_t)flash + sizeof(flash)));
}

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

/* Every byte outside the range is as the test left it. */
static void
need_rest_untouched(void)
{
	for (uint32_t i = 0; i < FLASH_BLOCK_RANGE; i++)
		need(flash[i] == (uint8_t)(i % 253) &&
		    flash[FLASH_BYTES - 1 - i] == (uint8_t)(i % 253),
		    "a byte outside the range has changed");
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
			need(!masked, "interrupts stay masked");
		}
	}
	for (uint32_t unit = 0; unit < SMLM_RP2_FLASH_UNITS; unit++) {
		fill(pages, SMLM_RP2_FLASH_PAGES, turn, unit, 0);
		need(smlm_rp2_flash_read(unit, 0, read, SMLM_RP2_FLASH_PAGES) &&
		    memcmp(read, pages, sizeof(read)) == 0,
		    "a unit does not hold what was written");
	}
	need_rest_untouched();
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
	const uint32_t before = sent;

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
	need(sent == before, "a refused operation reached the flash");
}

/* A bit that no write clears, and a mask that the caller had. */
static void
check_comparison_and_mask(void)
{
	static smlm_rp2_page_t page;
	uint32_t before;

	need(smlm_rp2_flash_erase(3).end == SMLM_RP2_FLASH_DONE,
	    "an erase did not end");
	sticks = 0x10;
	need(smlm_rp2_flash_write(3, 0, &page, 1).end == SMLM_RP2_FLASH_DIFFERS,
	    "a write that the flash did not take passes for done");
	sticks = 0;
	before = save_and_disable_interrupts();
	need(smlm_rp2_flash_write(3, 1, &page, 1).end == SMLM_RP2_FLASH_DONE,
	    "a write did not end");
	need(masked, "an operation let on the interrupts that its caller masked");
	restore_interrupts(before);
}

int
main(void)
{
	uint32_t before;

	for (uint32_t i = 0; i < FLASH_BLOCK_RANGE; i++)
		flash[i] = flash[FLASH_BYTES - 1 - i] = (uint8_t)(i % 253);
	memcpy(cache, flash, sizeof(cache));

	check_range(1, 1);
	check_range(2, 4);
	check_range(3, SMLM_RP2_FLASH_PAGES);
	check_refusals();
	check_comparison_and_mask();
	need_rest_untouched();
	/* The loop that fed the watchdog last did so most of a period ago. */
	now = fed + SMLM_CHIP_FEED_PERIOD_US - ERASE_US / 2;
	need(smlm_rp2_flash_erase(0).end == SMLM_RP2_FLASH_DONE,
	    "an erase did not end");

	now = smlm_rp2_run_deadline_us;
	before = sent;
	need(smlm_rp2_flash_erase(0).end == SMLM_RP2_FLASH_REFUSED &&
	    sent == before, "an erase that no feed covers is not refused");
	return (0);
}
