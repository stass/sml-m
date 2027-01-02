/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's operations on the two ranges of the flash that a board keeps without power
 * (flash.c), the store's and the rows': a read, a write of a run of whole pages within one
 * erase unit, and an erase of a unit.  A place is a range, a unit of it and a page by their
 * numbers, never an address, and a place past its range is refused before the flash is
 * asked for anything.  What the pages hold, and how many of them belong together, is the
 * caller's alone.
 *
 * An erase turns every bit of a unit to one.  A page takes one write behind an erase of
 * its unit; that no page is written twice is the caller's to keep.
 *
 * A write and an erase mask every interrupt while the flash cannot be read, USB's too,
 * and feed the watchdog before; behind the firmware's run deadline, where no feed counts,
 * they are refused.  They are called from thread mode.  No driver has the DMA read flash,
 * so a transfer that does is the firmware's mistake, and beside it they are refused too.
 *
 * Only a firmware that its build names as writing flash may link them, which its link
 * check holds it to (firmware_check.rb).
 */

#ifndef SMLM_RP2_FLASH_H
#define	SMLM_RP2_FLASH_H

#include <stdbool.h>
#include <stdint.h>

#include "chip.h"
#include "range_op.h"
#include "smlm_slot.h"

enum {
	SMLM_RP2_FLASH_PAGE_BYTES = SMLM_CHIP_SLOT(WRITE_BYTES),
	SMLM_RP2_FLASH_PAGES = SMLM_CHIP_SLOT(ERASE_BYTES) /
	    SMLM_RP2_FLASH_PAGE_BYTES,		/* in a unit */
	SMLM_RP2_FLASH_STORE_UNITS = SMLM_CHIP_SLOT(STORE_UNITS),
	SMLM_RP2_FLASH_ROWS_UNITS = SMLM_CHIP_SLOT(ROWS_UNITS),
};

typedef enum smlm_rp2_flash_range {
	SMLM_RP2_FLASH_STORE,
	SMLM_RP2_FLASH_ROWS,
} smlm_rp2_flash_range_t;

typedef struct smlm_rp2_page {
	uint8_t	bytes[SMLM_RP2_FLASH_PAGE_BYTES];
} smlm_rp2_page_t;

/*
 * REFUSED is an operation of which the flash was told nothing: there is no such place, the
 * pages to write do not lie in SRAM, the run deadline has passed, or a transfer of the DMA
 * reads flash.  DIFFERS is a write that the flash has ended and whose pages read otherwise
 * than they were handed over.
 */
typedef enum smlm_rp2_flash_end {
	SMLM_RP2_FLASH_DONE,
	SMLM_RP2_FLASH_REFUSED,
	SMLM_RP2_FLASH_DIFFERS,
} smlm_rp2_flash_end_t;

/* How an operation ended, and the microseconds for which it masked the interrupts. */
typedef struct smlm_rp2_flash_done {
	smlm_rp2_flash_end_t	end;
	uint32_t		masked_us;
} smlm_rp2_flash_done_t;

/*
 * Reads count pages from page on, each from the flash itself and not from its cache, so
 * that two reads are two looks at the memory.  False for a place past its range.
 */
bool	smlm_rp2_flash_read(smlm_rp2_flash_range_t range, uint32_t unit,
	    uint32_t page, smlm_rp2_page_t *to, uint32_t count);

smlm_rp2_flash_done_t	smlm_rp2_flash_write(smlm_rp2_flash_range_t range,
			    uint32_t unit, uint32_t page,
			    const smlm_rp2_page_t *from, uint32_t count);

smlm_rp2_flash_done_t	smlm_rp2_flash_erase(smlm_rp2_flash_range_t range,
			    uint32_t unit);

/*
 * The one of these three that a writer has named, which is not SMLM_RANGE_NOTHING, with a
 * page for a slot; whether it succeeded, as the writer is to be told (range_op.h).
 */
bool	smlm_rp2_flash_perform(smlm_rp2_flash_range_t range,
	    const smlm_range_op_t *op);

#endif /* !SMLM_RP2_FLASH_H */
