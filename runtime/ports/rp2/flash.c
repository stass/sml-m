/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Erases and writes the ranges of the flash that a board keeps without power (flash.h).
 *
 * While the chip works, the flash answers no read, so nothing may read it from the way
 * out of reading in place to the way back.  That is one function, flash_span, which lies
 * in SRAM with all that it calls but the boot ROM's routines; the link check holds it to
 * that.  What it needs of the flash is fetched before it begins.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/sync.h"

#include "flash.h"
#include "flash_block.h"
#include "rp2.h"
#include "unit_turn.h"

/* The longest that the chip may take for an erase of a unit and for a write of a page. */
#define	ERASE_US	400000u
#define	PAGE_US		3000u

static_assert(4 * ERASE_US < SMLM_CHIP_FEED_PERIOD_US &&
    4 * SMLM_RP2_FLASH_PAGES * PAGE_US < SMLM_CHIP_FEED_PERIOD_US,
    "an operation takes a quarter of the watchdog's period at the most");
/* The longest turn takes a quarter of that age, and its end may be seen a span later. */
static_assert(ERASE_US < SMLM_RP2_TURN_STANDS_US / 2,
    "a turn that an operation falls into is not taken for one that stands");

/* What a span does to bytes of the flash at offset: an erase, or a write of what source holds. */
typedef struct work {
	bool		erases;
	uint32_t	offset;
	uint32_t	bytes;
	const uint8_t	*source;
} work_t;

/*
 * The one function that makes an offset in the flash of a range and of a unit's and a
 * page's number in it: false, with nothing said, for pages that are not all in one unit
 * of that range.
 */
static bool
place(smlm_rp2_flash_range_t range, uint32_t unit, uint32_t page,
    uint32_t count, uint32_t *offset)
{
	uint32_t from = 0, units = 0;

	switch (range) {
	case SMLM_RP2_FLASH_STORE:
		from = FLASH_BLOCK_STORE;
#ifndef SMLM_RP2_SEED_FLASH_OTHER_BOUND
		units = SMLM_RP2_FLASH_STORE_UNITS;
#else
		/* Seeded fault: the store is held to the rows' bound. */
		units = SMLM_RP2_FLASH_ROWS_UNITS;
#endif
		break;
	case SMLM_RP2_FLASH_ROWS:
		from = FLASH_BLOCK_ROWS;
		units = SMLM_RP2_FLASH_ROWS_UNITS;
		break;
	}
#ifdef SMLM_RP2_SEED_FLASH_UNIT_BEYOND
	/* Seeded fault: a unit behind the range's last passes for one of it. */
	units++;
#endif
	if (unit >= units || page >= SMLM_RP2_FLASH_PAGES || count == 0 ||
	    count > SMLM_RP2_FLASH_PAGES - page)
		return (false);
	*offset = from + (unit * SMLM_RP2_FLASH_PAGES + page) *
	    SMLM_RP2_FLASH_PAGE_BYTES;
	return (true);
}

/*
 * Does work with every interrupt masked, and says for how long.  False, with nothing done,
 * beside a transfer of the DMA that reads flash, which no mask stops; behind the mask no
 * handler begins one.
 */
[[FLASH_BLOCK_IN_SRAM, gnu::noinline]] static bool
flash_span(const flash_block_t *block, const work_t *work, uint32_t *masked_us)
{
#ifndef SMLM_RP2_SEED_FLASH_UNMASKED
	const uint32_t before = save_and_disable_interrupts();
#else
	const uint32_t before = 0;
#endif
	const uint32_t began = flash_block_now_us();

#ifndef SMLM_RP2_SEED_FLASH_BESIDE_DMA
	if (flash_block_is_read_by_dma()) {
		restore_interrupts(before);
		return (false);
	}
#endif
#ifdef SMLM_RP2_SEED_FLASH_WORD
	/* The seed of the link check: the span reads a word in flash. */
	(void)*(const volatile uint32_t *)(SMLM_CHIP_SLOT(HEADER_ADDRESS) + 0x234);
#endif
	flash_block_leave(block);
	if (work->erases)
		flash_block_erase(block, work->offset, work->bytes);
	else
		flash_block_write(block, work->offset, work->source, work->bytes);
#ifndef SMLM_RP2_SEED_FLASH_CACHE_KEPT
	flash_block_flush(block);
#endif
#ifndef SMLM_RP2_SEED_FLASH_NO_RETURN
	flash_block_enter(block);
#endif
	*masked_us = flash_block_now_us() - began;
	smlm_rp2_held_us += *masked_us;
#ifndef SMLM_RP2_SEED_FLASH_UNMASKED
	restore_interrupts(before);
#endif
	return (true);
}

/*
 * Feeds the watchdog and does work.  False, with nothing done, behind the firmware's run
 * deadline, where no feed counts and the watchdog could end the chip's work halfway, or
 * where the span is refused.
 */
static bool
carry_out(const work_t *work, uint32_t *masked_us)
{
	flash_block_t block;

	if (smlm_rp2_now_us() >= smlm_rp2_run_deadline_us)
		return (false);
	flash_block_fetch(&block);
#ifndef SMLM_RP2_SEED_FLASH_UNFED
	smlm_rp2_feed();
#endif
	return (flash_span(&block, work, masked_us));
}

bool
smlm_rp2_flash_read(smlm_rp2_flash_range_t range, uint32_t unit, uint32_t page,
    smlm_rp2_page_t *to, uint32_t count)
{
	uint32_t offset;

	if (!place(range, unit, page, count, &offset))
		return (false);
	memcpy(to, flash_block_uncached(offset), count * sizeof(*to));
	return (true);
}

smlm_rp2_flash_done_t
smlm_rp2_flash_write(smlm_rp2_flash_range_t range, uint32_t unit, uint32_t page,
    const smlm_rp2_page_t *from, uint32_t count)
{
	smlm_rp2_flash_done_t done = { .end = SMLM_RP2_FLASH_REFUSED };
	work_t work = {
		.bytes = count * SMLM_RP2_FLASH_PAGE_BYTES,
		.source = (const uint8_t *)from,
	};

	if (!place(range, unit, page, count, &work.offset) ||
	    !flash_block_lasts(from) || !carry_out(&work, &done.masked_us))
		return (done);
#ifndef SMLM_RP2_SEED_FLASH_NOT_COMPARED
	if (memcmp(flash_block_uncached(work.offset), from, work.bytes) != 0) {
		done.end = SMLM_RP2_FLASH_DIFFERS;
		return (done);
	}
#endif
	done.end = SMLM_RP2_FLASH_DONE;
	return (done);
}

smlm_rp2_flash_done_t
smlm_rp2_flash_erase(smlm_rp2_flash_range_t range, uint32_t unit)
{
	smlm_rp2_flash_done_t done = { .end = SMLM_RP2_FLASH_REFUSED };
	work_t work = {
		.erases = true,
		.bytes = SMLM_RP2_FLASH_PAGES * SMLM_RP2_FLASH_PAGE_BYTES,
	};

	if (!place(range, unit, 0, SMLM_RP2_FLASH_PAGES, &work.offset) ||
	    !carry_out(&work, &done.masked_us))
		return (done);
	done.end = SMLM_RP2_FLASH_DONE;
	return (done);
}

static bool
succeeded(smlm_rp2_flash_done_t done)
{
#ifndef SMLM_RP2_SEED_KEEP_DIFFERENT
	return (done.end == SMLM_RP2_FLASH_DONE);
#else
	/* Seeded fault: a write that reads back otherwise passes for done. */
	return (done.end != SMLM_RP2_FLASH_REFUSED);
#endif
}

bool
smlm_rp2_flash_perform(smlm_rp2_flash_range_t range, const smlm_range_op_t *op)
{
	switch (op->work) {
	case SMLM_RANGE_NOTHING:
		break;
	case SMLM_RANGE_READ:
		return (smlm_rp2_flash_read(range, op->unit, op->slot,
		    (smlm_rp2_page_t *)op->to, 1));
	case SMLM_RANGE_ERASE:
		return (succeeded(smlm_rp2_flash_erase(range, op->unit)));
	case SMLM_RANGE_WRITE:
		return (succeeded(smlm_rp2_flash_write(range, op->unit,
		    op->slot, (const smlm_rp2_page_t *)op->from, 1)));
	}
	return (false);
}
