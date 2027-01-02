/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A flash that is memory, for a test on a host: the functions of a chip's flash_block.h,
 * in whose place it stands, and the mask of the interrupts.  The two ranges that a board
 * keeps without power lie behind one another as in the chip's flash, and have units in front
 * of them and behind them, which nothing may touch.
 */

#ifndef SMLM_RP2_FLASH_BLOCK_H
#define	SMLM_RP2_FLASH_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_slot.h"

/* The model keeps the span's code anywhere: a host has no flash that it could lie in. */
#define	FLASH_BLOCK_IN_SRAM	gnu::cold

enum {
	FLASH_BLOCK_STORE = 2 * SMLM_SLOT_RP2040_ERASE_BYTES,
	FLASH_BLOCK_ROWS = FLASH_BLOCK_STORE +
	    (SMLM_SLOT_RP2040_ROWS_ADDRESS - SMLM_SLOT_RP2040_STORE_ADDRESS),
};

typedef struct flash_block {
	bool	is_fetched;
} flash_block_t;

void		flash_block_fetch(flash_block_t *block);
uint32_t	flash_block_now_us(void);
void		flash_block_leave(const flash_block_t *block);
void		flash_block_erase(const flash_block_t *block, uint32_t offset,
		    uint32_t bytes);
void		flash_block_write(const flash_block_t *block, uint32_t offset,
		    const uint8_t *from, uint32_t bytes);
void		flash_block_flush(const flash_block_t *block);
void		flash_block_enter(const flash_block_t *block);
const void	*flash_block_uncached(uint32_t offset);
bool		flash_block_lasts(const void *memory);
bool		flash_block_is_read_by_dma(void);

/* The longest that the chip may take, which every operation of the model does. */
enum {
	FLASH_MODEL_ERASE_US = 400000,
	FLASH_MODEL_PAGE_US = 3000,
};

/* What a test sets and looks at. */
typedef struct flash_model {
	uint64_t	now;
	uint64_t	fed;		/* when the watchdog was last */
	uint32_t	reads;		/* of the flash itself, past the cache */
	uint32_t	sent;		/* the erases and writes that reached the flash */
	uint8_t		sticks;		/* the bits of a byte that no write clears */
	bool		masked;		/* every interrupt is */
	bool		dma_reads;	/* a transfer at work reads the flash */
} flash_model_t;

extern flash_model_t	flash_model;

/* Fills what lies outside the ranges, and says whether that is as it was. */
void		flash_model_begin(void);
void		flash_model_need_rest_untouched(void);

/* Ends the process with what, unless holds. */
void		need(bool holds, const char *what);

#endif /* !SMLM_RP2_FLASH_BLOCK_H */
