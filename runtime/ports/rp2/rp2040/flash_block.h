/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RP2040's flash as the port's operations on it (flash.c) use it: the boot ROM's
 * routines, which speak to the flash over its serial interface in place of the reading
 * in place, and the way back.  A host test has a model in place of this file.
 *
 * The order is pico-sdk's (hardware_flash/flash.c): connect the interface, leave reading
 * in place, erase or program, empty the cache, and enter reading in place again by the
 * stage 2, which a start runs too.  The stage 2 lies in flash, so a copy of it runs, and
 * it returns when it is called where the boot ROM's start of it goes on into the firmware.
 */

#ifndef SMLM_RP2_FLASH_BLOCK_H
#define	SMLM_RP2_FLASH_BLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/regs/addressmap.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/timer.h"

#include "smlm_slot.h"

/*
 * Code that runs from SRAM whatever the lists of what stays in flash say.  The seed's is
 * the code of the start, which stays there.
 */
#ifdef SMLM_RP2_SEED_FLASH_SPAN_IN_FLASH
#define	FLASH_BLOCK_IN_SRAM	gnu::section(".boot.flash")
#else
#define	FLASH_BLOCK_IN_SRAM	gnu::section(".time_critical.flash")
#endif

/* The offsets in the flash of the two ranges that a board keeps without power. */
#define	FLASH_BLOCK_STORE	(SMLM_SLOT_RP2040_STORE_ADDRESS - XIP_BASE)
#define	FLASH_BLOCK_ROWS	(SMLM_SLOT_RP2040_ROWS_ADDRESS - XIP_BASE)

/*
 * What the boot ROM erases by where the range is large and lies on its boundary: a block
 * of 64 KiB by the flash's command D8h.  A unit alone is smaller and takes the sector's.
 */
#define	FLASH_BLOCK_LARGE_BYTES		(1u << 16)
#define	FLASH_BLOCK_LARGE_COMMAND	0xd8

/*
 * The boot ROM's function table: the halfword pointers at its fixed addresses 0x14 (the
 * table) and 0x18 (its lookup function), and a function's code of two letters.
 */
#define	FLASH_BLOCK_ROM_TABLE	((const uint16_t *)0x14)
#define	FLASH_BLOCK_ROM_LOOKUP	((const uint16_t *)0x18)
#define	FLASH_BLOCK_ROM_CODE(a, b)	((uint32_t)(a) | (uint32_t)(b) << 8)

enum { FLASH_BLOCK_STAGE2_WORDS = 64 };

typedef void	(*flash_block_step_t)(void);
typedef void	(*flash_block_erase_t)(uint32_t offset, size_t bytes,
		    uint32_t large, uint8_t command);
typedef void	(*flash_block_program_t)(uint32_t offset, const uint8_t *from,
		    size_t bytes);

typedef struct flash_block {
	flash_block_step_t	connect;
	flash_block_step_t	leave;
	flash_block_erase_t	erase;
	flash_block_program_t	program;
	flash_block_step_t	flush;
	uint32_t		stage2[FLASH_BLOCK_STAGE2_WORDS];
} flash_block_t;

static inline void *
flash_block_routine(uint32_t code)
{
	typedef void *(*lookup_t)(const uint16_t *table, uint32_t code);
	const lookup_t lookup = (lookup_t)(uintptr_t)*FLASH_BLOCK_ROM_LOOKUP;

	return (lookup((const uint16_t *)(uintptr_t)*FLASH_BLOCK_ROM_TABLE,
	    code));
}

/* What a span needs: the boot ROM's routines, and the stage 2 out of the flash. */
static inline void
flash_block_fetch(flash_block_t *block)
{
	const volatile uint32_t *const from =
	    (const volatile uint32_t *)XIP_BASE;

	block->connect = (flash_block_step_t)flash_block_routine(
	    FLASH_BLOCK_ROM_CODE('I', 'F'));
	block->leave = (flash_block_step_t)flash_block_routine(
	    FLASH_BLOCK_ROM_CODE('E', 'X'));
	block->erase = (flash_block_erase_t)flash_block_routine(
	    FLASH_BLOCK_ROM_CODE('R', 'E'));
	block->program = (flash_block_program_t)flash_block_routine(
	    FLASH_BLOCK_ROM_CODE('R', 'P'));
	block->flush = (flash_block_step_t)flash_block_routine(
	    FLASH_BLOCK_ROM_CODE('F', 'C'));
	for (uint32_t i = 0; i < FLASH_BLOCK_STAGE2_WORDS; i++)
		block->stage2[i] = from[i];
}

[[gnu::always_inline]] static inline uint32_t
flash_block_now_us(void)
{
	return (timer_hw->timerawl);
}

/* From here on no read of the flash is answered, until flash_block_enter. */
[[gnu::always_inline]] static inline void
flash_block_leave(const flash_block_t *block)
{
	block->connect();
	block->leave();
}

[[gnu::always_inline]] static inline void
flash_block_erase(const flash_block_t *block, uint32_t offset, uint32_t bytes)
{
	block->erase(offset, bytes, FLASH_BLOCK_LARGE_BYTES,
	    FLASH_BLOCK_LARGE_COMMAND);
}

[[gnu::always_inline]] static inline void
flash_block_write(const flash_block_t *block, uint32_t offset,
    const uint8_t *from, uint32_t bytes)
{
	block->program(offset, from, bytes);
}

/* Empties the cache, which also ends the forced level of the flash's select. */
[[gnu::always_inline]] static inline void
flash_block_flush(const flash_block_t *block)
{
	block->flush();
}

[[gnu::always_inline]] static inline void
flash_block_enter(const flash_block_t *block)
{
	/* The barrier puts the copy into memory before it is run; bit 0 is Thumb's. */
	__asm__ volatile ("dsb\n\tisb" : : : "memory");
	((flash_block_step_t)((uintptr_t)block->stage2 | 1))();
}

/* The flash at an offset, read past the cache at every look. */
static inline const void *
flash_block_uncached(uint32_t offset)
{
	return ((const void *)(XIP_NOCACHE_NOALLOC_BASE + offset));
}

/* Whether memory lies in SRAM, which alone is there to be read while the flash is not. */
static inline bool
flash_block_lasts(const void *memory)
{
	return ((uintptr_t)memory >= SRAM_BASE);
}

/* Whether a channel of the DMA is at work that reads below SRAM, where the flash lies. */
[[gnu::always_inline]] static inline bool
flash_block_is_read_by_dma(void)
{
	for (uint32_t i = 0; i < NUM_DMA_CHANNELS; i++)
		if ((dma_hw->ch[i].ctrl_trig &
		    DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0 &&
		    dma_hw->ch[i].read_addr < SRAM_BASE)
			return (true);
	return (false);
}

#endif /* !SMLM_RP2_FLASH_BLOCK_H */
