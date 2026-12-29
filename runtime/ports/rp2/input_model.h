/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A model of the GPIO bank for tests on a host: the functions of input_block.h, in
 * whose place it stands.
 */

#ifndef SMLM_RP2_INPUT_BLOCK_H
#define	SMLM_RP2_INPUT_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

enum {
	INPUT_BLOCK_PINS = 8,
	INPUT_BLOCK_BITS = 4,
	INPUT_BLOCK_EVERY = (1 << INPUT_BLOCK_BITS) - 1,
};

#define	INPUT_BLOCK_LOW		1u
#define	INPUT_BLOCK_HIGH	2u
#define	INPUT_BLOCK_FALL	4u
#define	INPUT_BLOCK_RISE	8u

void		input_block_give_pad(uint32_t pin, bool up, bool down);
void		input_block_listen(void);
bool		input_block_level(uint32_t pin);
void		input_block_clear_edges(uint32_t pin);
void		input_block_ask(uint32_t pin, uint32_t events);
void		input_block_withdraw(uint32_t number, uint32_t bits);
uint32_t	input_block_found(uint32_t number);

#endif /* !SMLM_RP2_INPUT_BLOCK_H */
