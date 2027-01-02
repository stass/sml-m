/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hardware of the rig that cuts a Pico's power, played on a host (test_rig.c): the
 * functions of uart_block.h, flash_block.h, pico_block.h and board_block.h, in whose place
 * this file stands for the firmwares of both boards.
 */

#ifndef SMLM_RP2_CUT_RIG_MODEL_H
#define	SMLM_RP2_CUT_RIG_MODEL_H

#define	SMLM_RP2_UART_BLOCK_H
#define	SMLM_RP2_FLASH_BLOCK_H
#define	SMLM_RP2_CUT_PICO_BLOCK_H
#define	SMLM_RP2_CUT_BOARD_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

/* The serial line. */
#define	UART_BLOCK_CLOCK_HZ	125000000u
#define	UART_BLOCK_OVERRUN	0x800u
void		uart_block_begin(uint32_t uart, uint32_t divider);
void		uart_block_receive(uint32_t uart);
void		uart_block_transmit(uint32_t uart);
void		uart_block_pull_up(uint32_t pad);
void		uart_block_give(uint32_t pad);
void		uart_block_let_go(uint32_t pad);
bool		uart_block_arrived(uint32_t uart);
uint32_t	uart_block_take(uint32_t uart);
bool		uart_block_room(uint32_t uart);
void		uart_block_send(uint32_t uart, uint8_t byte);
bool		uart_block_busy(uint32_t uart);

/*
 * The Pico's flash, smaller than a real one, with the store's range inside.  The rows' lies
 * past it: the rig has no operation on that one.
 */
#define	FLASH_BLOCK_IN_SRAM	gnu::cold
enum {
	FLASH_BLOCK_STORE = 2 * 4096,
	PICO_RANGE = FLASH_BLOCK_STORE,
	PICO_FLASH_BYTES = 0x20000,
	FLASH_BLOCK_ROWS = PICO_FLASH_BYTES,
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
const volatile void	*pico_block_past_cache(uint32_t offset);
bool		pico_block_had_power_on(void);

/* The Pico's supply, in the cutting board's hands. */
enum { BOARD_FULL_MV = 3300 };
void		board_block_begin(void);
void		board_block_cut(void);
void		board_block_let_go(void);
uint32_t	board_block_supply_mv(void);

#endif /* !SMLM_RP2_CUT_RIG_MODEL_H */
