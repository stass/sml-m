/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A flash that is memory (flash_model.h).  It holds each step to what the chip asks: no
 * read while the flash does not answer, by the DMA neither, every interrupt masked for
 * that time, the watchdog fed so that its period covers it, the cache emptied before
 * reading in place goes on, and no byte outside the two ranges touched.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/sync.h"

#include "flash.h"
#include "rp2.h"

enum {
	UNIT_BYTES = SMLM_RP2_FLASH_PAGES * SMLM_RP2_FLASH_PAGE_BYTES,
	/* Of the store's range and the rows' behind it, and of what lies on either side. */
	KEPT_BYTES = FLASH_BLOCK_ROWS - FLASH_BLOCK_STORE +
	    SMLM_RP2_FLASH_ROWS_UNITS * UNIT_BYTES,
	SIDE_BYTES = FLASH_BLOCK_STORE,
	FLASH_BYTES = SIDE_BYTES + KEPT_BYTES + SIDE_BYTES,
};

/* The flash, and what its cache holds of it. */
static uint8_t flash[FLASH_BYTES], cache[FLASH_BYTES];

static bool answers = true;	/* the flash is read in place */

const uint64_t smlm_rp2_run_deadline_us = 1000000000;
flash_model_t flash_model;

void
flash_model_begin(void)
{
	for (uint32_t i = 0; i < SIDE_BYTES; i++)
		flash[i] = flash[FLASH_BYTES - 1 - i] = (uint8_t)(i % 253);
	memcpy(cache, flash, sizeof(cache));
}

void
flash_model_need_rest_untouched(void)
{
	for (uint32_t i = 0; i < SIDE_BYTES; i++)
		need(flash[i] == (uint8_t)(i % 253) &&
		    flash[FLASH_BYTES - 1 - i] == (uint8_t)(i % 253),
		    "a byte outside the ranges has changed");
}

void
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
	const uint32_t before = flash_model.masked;

	flash_model.masked = true;
	return (before);
}

void
restore_interrupts(uint32_t before)
{
	need(answers, "interrupts are on before the flash is read in place");
	flash_model.masked = before != 0;
}

uint64_t
smlm_rp2_now_us(void)
{
	return (flash_model.now);
}

void
smlm_rp2_feed(void)
{
	if (flash_model.now < smlm_rp2_run_deadline_us)
		flash_model.fed = flash_model.now;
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
	return ((uint32_t)flash_model.now);
}

void
flash_block_leave(const flash_block_t *block)
{
	need(block->is_fetched, "no way back was fetched");
	need(flash_model.masked, "an interrupt is on in the span");
	need(!flash_model.dma_reads,
	    "the DMA reads a flash that does not answer");
	answers = false;
}

/* What the chip asks of an erase or a write, which then takes us. */
static void
take(uint32_t offset, uint32_t bytes, uint32_t unit, uint32_t us)
{
	need(!answers, "a command to a flash that is read in place");
	need(flash_model.masked, "an interrupt is on in the span");
	need(offset % unit == 0 && bytes % unit == 0, "a part of a unit");
	need(offset >= SIDE_BYTES && bytes <= KEPT_BYTES &&
	    offset - SIDE_BYTES <= KEPT_BYTES - bytes,
	    "a place outside the ranges");
	flash_model.now += us;
	need(flash_model.now - flash_model.fed < SMLM_CHIP_FEED_PERIOD_US,
	    "the watchdog ends an operation");
	flash_model.sent++;
}

void
flash_block_erase(const flash_block_t *, uint32_t offset, uint32_t bytes)
{
	take(offset, bytes, UNIT_BYTES, FLASH_MODEL_ERASE_US);
	memset(flash + offset, 0xff, bytes);
}

void
flash_block_write(const flash_block_t *, uint32_t offset, const uint8_t *from,
    uint32_t bytes)
{
	take(offset, bytes, SMLM_RP2_FLASH_PAGE_BYTES,
	    FLASH_MODEL_PAGE_US * (bytes / SMLM_RP2_FLASH_PAGE_BYTES));
	for (uint32_t i = 0; i < bytes; i++)
		flash[offset + i] &= from[i] | flash_model.sticks;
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
	flash_model.reads++;
	need(answers, "a read of a flash that does not answer");
	return (flash + offset);
}

bool
flash_block_lasts(const void *memory)
{
	return (memory != nullptr && ((uintptr_t)memory < (uintptr_t)flash ||
	    (uintptr_t)memory >= (uintptr_t)flash + sizeof(flash)));
}

bool
flash_block_is_read_by_dma(void)
{
	return (flash_model.dma_reads);
}
