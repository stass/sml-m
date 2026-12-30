/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the hardware of the port's SPI bus for tests on a host: the functions of
 * spi_block.h, in whose place it stands, over a controller with its two queues, two
 * channels of the DMA and their interrupt; the pins of the selects; and the timer.  It
 * tells the lines (spi_wire.h) what each does, the clock as its registers make it.
 *
 * As in the controller, a byte that arrives while the receiving queue is full is lost,
 * and the receiving channel takes the last byte before the last clock has ended.  Time
 * goes on only as the driver waits and as a test clocks bytes.
 */

#ifndef SMLM_RP2_SPI_BLOCK_H
#define	SMLM_RP2_SPI_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "rp2.h"
#include "spi_wire.h"

/* The clock of the RP2040's controllers. */
#define	SPI_BLOCK_CLOCK_HZ	125000000u

typedef enum spi_block_end {
	SPI_BLOCK_NOT_YET,
	SPI_BLOCK_THROUGH,
	SPI_BLOCK_HALTED
} spi_block_end_t;

typedef struct spi_block {
	bool	is_set_up;
} spi_block_t;

void		spi_block_set_up(spi_block_t *block, uint32_t spi);
bool		spi_block_is_set_up(const spi_block_t *block);
void		spi_block_prepare(uint32_t pad, bool pulled_up);
void		spi_block_claim(uint32_t pad);
uint32_t	spi_block_clock_word(uint32_t even, uint32_t then, uint32_t mode);
void		spi_block_clock(const spi_block_t *block, uint32_t word);
void		spi_block_move(const spi_block_t *block, const volatile uint8_t *from,
		    volatile uint8_t *to, bool receives, uint32_t count);
spi_block_end_t	spi_block_end(void);
bool		spi_block_clocking(const spi_block_t *block);
void		spi_block_pause(void);
void		spi_block_line_on(void);
void		spi_block_line_off(void);
void		spi_block_pend(void);
uint32_t	save_and_disable_interrupts(void);
void		restore_interrupts(uint32_t before);

/*
 * The hardware at rest, its lines on wire, where the pad of select i is selects[i].  The
 * DMA works late_ns behind each time that it did, and at once with 0.
 */
void		spi_model_reset(smlm_spi_wire_t *wire,
		    const uint32_t selects[SPI_PARTS], uint32_t late_ns);

/* The next byte of the exchange is clocked; false where none can come any more. */
bool		spi_model_byte(void);
/* The interrupt that is due comes, which waits until then; false where none is. */
bool		spi_model_interrupt(void);
/* An error of the bus of memory halts the receiving channel. */
void		spi_model_halt(void);
/* So much time passes with nothing on the wire. */
void		spi_model_pass(uint64_t ns);

/* What a test reads. */
typedef struct {
	uint32_t	interrupts;	/* that the handler took */
	uint32_t	lost;		/* bytes that found the queue full */
	uint32_t	pads;		/* the controller's, each a bit */
	uint32_t	pulled_up;	/* of these */
	bool		line;		/* the DMA's line is on */
	/* Where the last moves sent from and took to. */
	const volatile uint8_t *sent_from;
	volatile uint8_t *received_into;
} spi_model_state_t;
spi_model_state_t	spi_model_state(void);

/* Called as the driver rings the doorbell, unless it is null. */
extern void	(*spi_model_rung)(void);

#endif /* !SMLM_RP2_SPI_BLOCK_H */
