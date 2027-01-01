/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A flash that is memory, for a test on a host: the functions of a chip's flash_block.h,
 * in whose place it stands, and the mask of the interrupts.  The range has units in front
 * of it and behind it, which nothing may touch.
 */

#ifndef SMLM_RP2_FLASH_BLOCK_H
#define	SMLM_RP2_FLASH_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

/* The model keeps the span's code anywhere: a host has no flash that it could lie in. */
#define	FLASH_BLOCK_IN_SRAM	gnu::cold

enum { FLASH_BLOCK_RANGE = 2 * 4096 };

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

#endif /* !SMLM_RP2_FLASH_BLOCK_H */
