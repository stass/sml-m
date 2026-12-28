/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the hardware of the port's serial lines for tests on a host: the functions
 * of uart_block.h, in whose place it stands, over two UARTs with their queues and
 * interrupts; and, for the alarm that the drivers share (shared_alarm.c), the timer's
 * alarm and the lines of the core, in place of chip_registers.h and core.h.  Time
 * goes on only as a test has it, and handlers run as it does, neither inside another.
 */

#ifndef SMLM_RP2_UART_BLOCK_H
#define	SMLM_RP2_UART_BLOCK_H

/* In place of the chip's registers and of the core. */
#define	SMLM_CHIP_REGISTERS_H
#define	SMLM_CORE_H

#include <stdbool.h>
#include <stdint.h>

#include "rp2.h"

/* The clock of the RP2040; and the speed of what is on the wire is the divider's. */
#define	UART_BLOCK_CLOCK_HZ	125000000
#define	UART_BLOCK_DEPTH	32u
#define	UART_BLOCK_DAMAGED	0x100u
#define	UART_BLOCK_OVERRUN	0x800u

void		uart_block_begin(uint32_t uart, uint32_t divider);
void		uart_block_receive(uint32_t uart);
void		uart_block_transmit(uint32_t uart);
void		uart_block_pull_up(uint32_t pad);
void		uart_block_give(uint32_t pad);
bool		uart_block_given(uint32_t pad);
void		uart_block_let_go(uint32_t pad);
void		uart_block_listen(uint32_t uart, bool listens);
void		uart_block_ask_on(uint32_t uart, bool more);
bool		uart_block_arrived(uint32_t uart);
uint32_t	uart_block_take(uint32_t uart);
bool		uart_block_overrun(uint32_t uart);
void		uart_block_clear_overrun(uint32_t uart);
bool		uart_block_room(uint32_t uart);
void		uart_block_send(uint32_t uart, uint8_t byte);
bool		uart_block_busy(uint32_t uart);
void		uart_block_line_on(uint32_t uart);
void		uart_block_line_off(uint32_t uart);
uint32_t	save_and_disable_interrupts(void);
void		restore_interrupts(uint32_t before);

/* The timer and the lines, as far as the shared alarm has them. */
#define	SMLM_CHIP_TIMER_LINE	0
typedef struct {
	uint32_t	inte;
} uart_model_timer_t;
extern uart_model_timer_t	uart_model_timer;
#define	SMLM_CHIP_TIMER		(&uart_model_timer)
void		hw_set_bits(uint32_t *word, uint32_t bits);
void		hw_clear_bits(uint32_t *word, uint32_t bits);
void		smlm_core_line_on(uint32_t line);
void		smlm_core_line_off(uint32_t line);

/* What a test reads of a UART. */
typedef struct {
	uint32_t	begun;		/* how often it left its reset */
	uint32_t	divider;
	uint32_t	interrupts;	/* that its handler took */
	uint32_t	waiting;	/* bytes that were received */
	uint32_t	queued;		/* bytes to send, the one on the wire too */
	bool		line;		/* its line is on */
} uart_model_state_t;

/* Both UARTs held in reset, all lines off and the time 0. */
void			uart_model_reset(void);
uart_model_state_t	uart_model_state(uint32_t uart);
/* The pads that are a UART's half, each a bit. */
uint32_t		uart_model_pads(void);
/*
 * The pads whose level is high, but for the bytes that they carry; and those
 * that fell from it since the reset, for however short a time.
 */
uint32_t		uart_model_high(void);
uint32_t		uart_model_fell(void);
/* Whether every line is off and no alarm is set. */
bool			uart_model_quiet(void);

/* The interrupts wait, or come. */
void	uart_model_mask(bool masked);
/*
 * A byte comes over the wire, with these marks, and is not heard where the receiver has
 * a second pad; and the line falls silent behind it.
 */
void	uart_model_arrive(uint32_t uart, uint8_t byte, uint32_t marks);
void	uart_model_fall_silent(uint32_t uart);
/* The byte that is on the wire goes out in its time; false where none is. */
bool	uart_model_leave(uint32_t uart, uint8_t *byte);
/* Time goes on until an alarm is due; false where none is set. */
bool	uart_model_pass(void);

#endif /* !SMLM_RP2_UART_BLOCK_H */
